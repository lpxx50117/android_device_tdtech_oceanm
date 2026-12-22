#define LOG_TAG "mtkradioex_bridge"

#include <android-base/logging.h>
#include <android-base/properties.h>
#include <android/hidl/base/1.0/IBase.h>
#include <android/hidl/manager/1.0/IServiceManager.h>
#include <hidl/HidlSupport.h>
#include <hidl/HidlTransportSupport.h>
#include <hwbinder/Binder.h>
#include <hwbinder/IPCThreadState.h>
#include <hwbinder/Parcel.h>
#include <hwbinder/ProcessState.h>
#include <linux/android/binder.h>
#include <log/log.h>

#include <chrono>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "mtkradioex_map.h"

using android::OK;
using android::sp;
using android::status_t;
using android::hardware::BHwBinder;
using android::hardware::hidl_string;
using android::hardware::hidl_vec;
using android::hardware::IBinder;
using android::hardware::Parcel;
using android::hardware::ProcessState;
using android::hardware::configureRpcThreadpool;
using android::hardware::joinRpcThreadpool;
using android::hidl::base::V1_0::IBase;
using android::hidl::manager::V1_0::IServiceManager;

namespace {

constexpr const char* kMtkRadioExDesc = "vendor.mediatek.hardware.mtkradioex@2.0::IMtkRadioEx";
constexpr const char* kHwRadioExDesc  = "vendor.huawei.hardware.mtkradio@1.0::IMtkRadioEx";
constexpr const char* kMtkImsRespDesc = "vendor.mediatek.hardware.mtkradioex@2.0::IImsRadioResponse";
constexpr const char* kHwImsRespDesc  = "vendor.huawei.hardware.mtkradio@1.0::IImsRadioResponse";
constexpr const char* kMtkImsIndDesc  = "vendor.mediatek.hardware.mtkradioex@2.0::IImsRadioIndication";
constexpr const char* kHwImsIndDesc   = "vendor.huawei.hardware.mtkradio@1.0::IImsRadioIndication";
constexpr const char* kIBaseDesc      = "android.hidl.base@1.0::IBase";

constexpr uint32_t kCodeSetResponseFunctionsIms = 3;
constexpr uint32_t kCodeMtkSetImsCfgFeatureVal  = 154;

// MTK MmTel feature ids (ImsConfig / MtkMmTelFeature).
constexpr int32_t kFeatureVoiceOverLte = 0;  // FEATURE_TYPE_VOICE_OVER_LTE
constexpr int32_t kFeatureVideoOverLte = 1;  // FEATURE_TYPE_VIDEO_OVER_LTE
constexpr int32_t kFeatureVoiceOverNr = 6;   // FEATURE_TYPE_VOICE_OVER_NR
constexpr int32_t kFeatureVideoOverNr = 7;   // FEATURE_TYPE_VIDEO_OVER_NR

// VendorSetting (mtkradioex V2_0) — classical path turnOnVolte uses these.
constexpr int32_t kVendorSettingVolteEnable = 0xb;  // VENDOR_SETTING_VOLTE_ENABLE
constexpr int32_t kVendorSettingVilteEnable = 0xc;  // VENDOR_SETTING_VILTE_ENABLE
constexpr uint32_t kHwCodeSetVendorSetting = 171;   // Huawei IMtkRadioEx::setVendorSetting
// Huawei IMtkRadioEx::sendAtciRequest — raw AT via RIL ATCI (request 0x2ee8).
constexpr uint32_t kHwCodeSendAtciRequest = 132;
// Huawei IMtkRadioEx::setImsEnable — AT+EIMS=%d (command table HAS this; SET_VOLTE does not).
constexpr uint32_t kHwCodeSetImsEnable = 13;

// LTE-bringup only: Gen97 packs VoNR into AT+EIMSCFG volte field. Default on.
// Clear when 5G SA / VoNR is ready: setprop persist.vendor.radio.oceanm.clamp_vonr 0
constexpr const char* kPropClampVonr = "persist.vendor.radio.oceanm.clamp_vonr";
// Community ImsService sends isLast=-1; RtcImsConfigController only calls
// triggerImsCfgCommand→AT+EIMSCFG when isLast==1 (or an internal force flag).
// Default on: rewrite isLast to 1 so Huawei RIL actually emits EIMSCFG.
constexpr const char* kPropForceImscfgIslast = "persist.vendor.radio.oceanm.force_imscfg_islast";
// md_auto_setup skips turnOnVolte; ModemProxy AIDL slotN is absent → never
// AT+EIMSVOLTE. Huawei librilfusion setVendorSetting(11) only mtkSetFeature (props);
// RIL_REQUEST_SET_VOLTE_ENABLE (0x2f26) is absent from the command table.
// ATCI EIMSVOLTE/EIMSVILTE → modem ERROR / CME 100 on Gen97; default OFF.
constexpr const char* kPropMirrorVolteAtci = "persist.vendor.radio.oceanm.mirror_volte_atci";
// Optional legacy prop mirror (still no AT). Default off.
constexpr const char* kPropMirrorVolteVs = "persist.vendor.radio.oceanm.mirror_volte_vs";
// setImsEnable → AT+EIMS=1 also ERROR on CMD_R3; keep default off.
constexpr const char* kPropMirrorImsEnable = "persist.vendor.radio.oceanm.mirror_ims_enable";
// ImsStack never calls setImsCfgFeatureValue, so this boot never emitted AT+EIMSCFG
// and every AT+EAPNACT IMS PDN failed CME 5874. Default on: after connecting to
// Huawei imsSlot, push VoLTE feature values with isLast=1 so RIL emits EIMSCFG.
constexpr const char* kPropBootImscfg = "persist.vendor.radio.oceanm.boot_imscfg";
constexpr uint32_t kHwCodeSetImsCfgFeatureVal = 153;

// HIDL system transaction codes (IBase)
constexpr uint32_t kHidlInterfaceChain        = 256067662;
constexpr uint32_t kHidlDebug                 = 256131655;
constexpr uint32_t kHidlInterfaceDescriptor   = 256136003;
constexpr uint32_t kHidlGetHashChain          = 256398152;
constexpr uint32_t kHidlSetHALInstrumentation = 256462420;
constexpr uint32_t kHidlPing                  = 256921159;
constexpr uint32_t kHidlGetDebugInfo          = 257049926;
constexpr uint32_t kHidlNotifySyspropsChanged = 257120595;

// Repack a HwBinder Parcel by replacing its leading interfaceToken while
// preserving all scalar bytes and binder_buffer_object / flat_binder_object items.
status_t repackParcel(const Parcel& src, const char* expectedDesc,
                      const char* newDesc, Parcel* dst) {
    src.setDataPosition(0);
    if (!src.enforceInterface(expectedDesc)) {
        ALOGW("repackParcel: interface mismatch (expected %s)", expectedDesc);
        return android::BAD_TYPE;
    }
    size_t payloadStart = src.dataPosition();
    size_t totalSize = src.dataSize();
    const uint8_t* base = src.data();

    status_t st = dst->writeInterfaceToken(newDesc);
    if (st != OK) return st;

    if (payloadStart >= totalSize) {
        return OK;
    }

    size_t objCount = src.objectsCount();
    if (objCount == 0) {
        return dst->write(base + payloadStart, totalSize - payloadStart);
    }

    // Locate all binder_buffer_object entries in [payloadStart, totalSize).
    // In HwBinder parcels for HIDL structs/strings/vecs, objects are BINDER_TYPE_PTR.
    struct BufEntry {
        size_t offset;
        binder_buffer_object obj;
    };
    std::vector<BufEntry> bufs;
    bufs.reserve(objCount);
    size_t pos = payloadStart;
    while (pos + sizeof(binder_buffer_object) <= totalSize && bufs.size() < objCount) {
        uint32_t type = 0;
        std::memcpy(&type, base + pos, sizeof(type));
        if (type == BINDER_TYPE_PTR) {
            binder_buffer_object bbo{};
            std::memcpy(&bbo, base + pos, sizeof(bbo));
            bool flagsOk = (bbo.flags == 0 || bbo.flags == BINDER_BUFFER_FLAG_HAS_PARENT);
            bool parentOk = (bbo.flags == 0) || (bbo.parent < bufs.size());
            if (flagsOk && parentOk) {
                bufs.push_back({pos, bbo});
                pos += sizeof(binder_buffer_object);
                continue;
            }
        }
        pos += 4;
    }

    if (bufs.size() != objCount) {
        ALOGW("repackParcel(%s): objCount=%zu but found %zu BINDER_TYPE_PTR; fallback raw copy",
              newDesc, objCount, bufs.size());
        return dst->write(base + payloadStart, totalSize - payloadStart);
    }

    std::vector<size_t> newHandles(bufs.size(), 0);
    size_t cursor = payloadStart;
    for (size_t i = 0; i < bufs.size(); ++i) {
        const auto& e = bufs[i];
        if (e.offset > cursor) {
            st = dst->write(base + cursor, e.offset - cursor);
            if (st != OK) return st;
        }
        const void* ptr = reinterpret_cast<const void*>(e.obj.buffer);
        size_t handle = 0;
        if (e.obj.flags & BINDER_BUFFER_FLAG_HAS_PARENT) {
            size_t parentHandle = newHandles[e.obj.parent];
            st = dst->writeEmbeddedBuffer(ptr, static_cast<size_t>(e.obj.length),
                                          &handle, parentHandle,
                                          static_cast<size_t>(e.obj.parent_offset));
        } else {
            st = dst->writeBuffer(ptr, static_cast<size_t>(e.obj.length), &handle);
        }
        if (st != OK) return st;
        newHandles[i] = handle;
        cursor = e.offset + sizeof(binder_buffer_object);
    }
    if (cursor < totalSize) {
        st = dst->write(base + cursor, totalSize - cursor);
        if (st != OK) return st;
    }
    return OK;
}

status_t handleBaseTransaction(const char* descriptor, uint32_t code,
                               const Parcel& /*data*/, Parcel* reply,
                               BHwBinder::TransactCallback callback) {
    if (!reply) return OK;
    switch (code) {
        case kHidlInterfaceChain: {
            reply->writeInt32(0); // Status::ok()
            hidl_vec<hidl_string> chain(2);
            chain[0] = descriptor;
            chain[1] = kIBaseDesc;
            size_t parent = 0;
            reply->writeBuffer(&chain, sizeof(chain), &parent);
            size_t child = 0;
            reply->writeEmbeddedBuffer(chain.data(), chain.size() * sizeof(hidl_string),
                                       &child, parent, 0);
            for (size_t i = 0; i < chain.size(); ++i) {
                size_t strHandle = 0;
                reply->writeEmbeddedBuffer(chain[i].c_str(), chain[i].size() + 1,
                                           &strHandle, child, i * sizeof(hidl_string));
            }
            if (callback) callback(*reply);
            return OK;
        }
        case kHidlInterfaceDescriptor: {
            reply->writeInt32(0);
            hidl_string desc(descriptor);
            size_t parent = 0;
            reply->writeBuffer(&desc, sizeof(desc), &parent);
            size_t child = 0;
            reply->writeEmbeddedBuffer(desc.c_str(), desc.size() + 1, &child, parent, 0);
            if (callback) callback(*reply);
            return OK;
        }
        case kHidlPing:
        case kHidlSetHALInstrumentation:
        case kHidlNotifySyspropsChanged:
        case kHidlDebug: {
            reply->writeInt32(0);
            if (callback) callback(*reply);
            return OK;
        }
        case kHidlGetDebugInfo: {
            reply->writeInt32(0);
            struct DebugInfo {
                int32_t pid;
                uint64_t ptr;
                int32_t arch;
            } info{getpid(), 0, 2 /* IS_64BIT */};
            size_t h = 0;
            reply->writeBuffer(&info, sizeof(info), &h);
            if (callback) callback(*reply);
            return OK;
        }
        case kHidlGetHashChain: {
            reply->writeInt32(0);
            uint8_t hashes[2][32]{};
            hidl_vec<uint8_t[32]> vec;
            (void)vec;
            // Minimal empty hash chain
            hidl_vec<uint8_t> empty;
            size_t parent = 0;
            reply->writeBuffer(&empty, sizeof(empty), &parent);
            (void)hashes;
            if (callback) callback(*reply);
            return OK;
        }
        default:
            return android::UNKNOWN_TRANSACTION;
    }
}

// Reverse bridge: forwards Huawei IImsRadioResponse / IImsRadioIndication callbacks
// to ImsService.apk's MTK@2.0 callback binder.
class CallbackBridge : public BHwBinder {
public:
    CallbackBridge(sp<IBinder> target, const char* hwDesc, const char* mtkDesc,
                   const TxMapEntry* map, size_t mapLen, const char* tag)
        : mTarget(std::move(target)),
          mHwDesc(hwDesc),
          mMtkDesc(mtkDesc),
          mMap(map),
          mMapLen(mapLen),
          mTag(tag) {}

    status_t onTransact(uint32_t code, const Parcel& data, Parcel* reply,
                        uint32_t flags, TransactCallback callback) override {
        if (code >= 0x0f000000u) {
            return handleBaseTransaction(mHwDesc, code, data, reply, callback);
        }
        uint32_t mtkCode = code;
        const char* name = "unknown";
        for (size_t i = 0; i < mMapLen; ++i) {
            if (mMap[i].hwCode == code) {
                mtkCode = mMap[i].mtkCode;
                name = mMap[i].name;
                break;
            }
        }
        if (mtkCode == 0) {
            ALOGW("[%s] drop unmapped hwCode=%u (%s)", mTag, code, name);
            return OK;
        }
        Parcel out;
        status_t st = repackParcel(data, mHwDesc, mMtkDesc, &out);
        if (st != OK) {
            ALOGE("[%s] repack failed for %s (hw=%u): %d", mTag, name, code, st);
            return st;
        }
        Parcel localReply;
        st = mTarget->transact(mtkCode, out, &localReply, flags);
        if (st != OK) {
            ALOGW("[%s] forward %s (hw=%u->mtk=%u) err=%d", mTag, name, code, mtkCode, st);
        } else {
            ALOGD("[%s] %s (code=%u) ok", mTag, name, mtkCode);
        }
        return st;
    }

private:
    sp<IBinder> mTarget;
    const char* mHwDesc;
    const char* mMtkDesc;
    const TxMapEntry* mMap;
    size_t mMapLen;
    const char* mTag;
};

// Forward bridge: registers as vendor.mediatek.hardware.mtkradioex@2.0::IMtkRadioEx
// and forwards calls to Huawei's vendor.huawei.hardware.mtkradio@1.0::IMtkRadioEx.
class MtkRadioExBridge : public BHwBinder {
public:
    explicit MtkRadioExBridge(std::string instance) : mInstance(std::move(instance)) {}

    // ImsStack never transacts setImsCfgFeatureValue; schedule from main after
    // hwservicemanager registration so boot EIMSCFG does not wait on a client.
    void scheduleBootImscfgFromMain() { maybeScheduleBootImscfg(/*delaySec=*/12); }

    status_t onTransact(uint32_t code, const Parcel& data, Parcel* reply,
                        uint32_t flags, TransactCallback callback) override {
        if (code >= 0x0f000000u) {
            return handleBaseTransaction(kMtkRadioExDesc, code, data, reply, callback);
        }

        sp<IBinder> hwRemote = getHwRemote();
        if (hwRemote == nullptr) {
            ALOGE("[%s] Huawei IMtkRadioEx remote not available for code=%u",
                  mInstance.c_str(), code);
            return android::DEAD_OBJECT;
        }

        if (code == kCodeSetResponseFunctionsIms) {
            return handleSetResponseFunctionsIms(hwRemote, data, reply, flags, callback);
        }

        uint32_t hwCode = 0;
        const char* name = "unknown";
        for (const auto& e : kMtkRadioExMap) {
            if (e.mtkCode == code) {
                hwCode = e.hwCode;
                name = e.name;
                break;
            }
        }
        if (hwCode == 0) {
            ALOGW("[%s] unmapped MTK code=%u (%s), ignoring", mInstance.c_str(), code, name);
            if (reply && !(flags & IBinder::FLAG_ONEWAY)) {
                reply->writeInt32(0);
                if (callback) callback(*reply);
            }
            return OK;
        }

        Parcel out;
        status_t st;
        int32_t featId = -1, featVal = -1, featSerial = 0;
        if (code == kCodeMtkSetImsCfgFeatureVal) {
            // Gen97/Huawei RIL packs AT+EIMSCFG as:
            //   volte_field = volte | (vonr << 1)
            //   vilte_field = vilte | (vinr << 1)
            // On LTE bringup, feature 6/7 → EIMSCFG=3 blocks +EIMSPDN:"notify".
            // Gate with persist.vendor.radio.oceanm.clamp_vonr (default 1). SA/VoNR:
            // set to 0 so feature 6/7 pass through. Never synthesize setImscfg/setImsEnable.
            st = repackSetImsCfgFeatureValue(data, &out, &featSerial, &featId, &featVal);
        } else {
            st = repackParcel(data, kMtkRadioExDesc, kHwRadioExDesc, &out);
        }
        if (st != OK) {
            ALOGE("[%s] repack failed for %s (mtk=%u): %d", mInstance.c_str(), name, code, st);
            return st;
        }

        Parcel hwReply;
        st = hwRemote->transact(hwCode, out, &hwReply, flags);
        ALOGI("[%s] %s (mtk=%u -> hw=%u) st=%d", mInstance.c_str(), name, code, hwCode, st);
        if (st != OK) {
            clearHwRemote();
            return st;
        }

        // Classical turnOnVolte → setVendorSetting(VOLTE_ENABLE) → AT+EIMSVOLTE.
        // md_auto_setup skips that; ModemProxy AIDL is empty on OceanM. Mirror here
        // (still not setImsEnable / AT+EIMS).
        if (code == kCodeMtkSetImsCfgFeatureVal && st == OK) {
            maybeMirrorVolteAtci(hwRemote, featSerial, featId, featVal);
            maybeMirrorVolteVendorSetting(hwRemote, featSerial, featId, featVal);
        }

        if (reply && !(flags & IBinder::FLAG_ONEWAY)) {
            if (hwReply.dataSize() > 0) {
                reply->write(hwReply.data(), hwReply.dataSize());
            } else {
                reply->writeInt32(0);
            }
            if (callback) callback(*reply);
        }
        return OK;
    }

private:
    // Rebuild setImsCfgFeatureValue for Huawei; optionally clamp VoNR/ViNR.
    status_t repackSetImsCfgFeatureValue(const Parcel& data, Parcel* dst,
                                         int32_t* outSerial, int32_t* outFeature,
                                         int32_t* outValue) {
        data.setDataPosition(0);
        if (!data.enforceInterface(kMtkRadioExDesc)) {
            return android::BAD_TYPE;
        }
        int32_t serial = 0, featureId = -1, network = -1, value = -1, isLast = 0;
        if (data.readInt32(&serial) != OK ||
            data.readInt32(&featureId) != OK ||
            data.readInt32(&network) != OK ||
            data.readInt32(&value) != OK ||
            data.readInt32(&isLast) != OK) {
            return android::BAD_VALUE;
        }
        const bool clampVonr = android::base::GetBoolProperty(kPropClampVonr, true);
        const bool forceIslast = android::base::GetBoolProperty(kPropForceImscfgIslast, true);
        int32_t sendValue = value;
        int32_t sendIslast = isLast;
        if (forceIslast && isLast != 1) {
            ALOGI("[%s] force isLast %d -> 1 for setImsCfgFeatureValue(feature=%d) (%s)",
                  mInstance.c_str(), isLast, featureId, kPropForceImscfgIslast);
            sendIslast = 1;
        }
        if (clampVonr &&
            (featureId == kFeatureVoiceOverNr || featureId == kFeatureVideoOverNr) &&
            value != 0) {
            ALOGI("[%s] clamp setImsCfgFeatureValue(feature=%d, net=%d, val=%d -> 0, isLast=%d) "
                  "(%s=1; clear for SA/VoNR)",
                  mInstance.c_str(), featureId, network, value, sendIslast, kPropClampVonr);
            sendValue = 0;
        } else {
            ALOGI("[%s] setImsCfgFeatureValue(feature=%d, net=%d, val=%d, isLast=%d)",
                  mInstance.c_str(), featureId, network, value, sendIslast);
        }
        if (outSerial) *outSerial = serial;
        if (outFeature) *outFeature = featureId;
        if (outValue) *outValue = sendValue;
        status_t st = dst->writeInterfaceToken(kHwRadioExDesc);
        if (st != OK) return st;
        if ((st = dst->writeInt32(serial)) != OK) return st;
        if ((st = dst->writeInt32(featureId)) != OK) return st;
        if ((st = dst->writeInt32(network)) != OK) return st;
        if ((st = dst->writeInt32(sendValue)) != OK) return st;
        return dst->writeInt32(sendIslast);
    }

    // Huawei has no RIL_REQUEST_SET_VOLTE_ENABLE in the command table; setVendorSetting(11)
    // only flips mtkSetFeature props. Inject classical AT via sendAtciRequest instead.
    void maybeMirrorVolteAtci(const sp<IBinder>& hwRemote, int32_t serial, int32_t featureId,
                              int32_t value) {
        if (!android::base::GetBoolProperty(kPropMirrorVolteAtci, false)) return;
        const char* atCmd = nullptr;
        if (featureId == kFeatureVoiceOverLte) {
            atCmd = (value != 0) ? "AT+EIMSVOLTE=1" : "AT+EIMSVOLTE=0";
        } else if (featureId == kFeatureVideoOverLte) {
            atCmd = (value != 0) ? "AT+EIMSVILTE=1" : "AT+EIMSVILTE=0";
        } else {
            return;
        }
        const size_t atLen = strlen(atCmd);  // send without trailing NUL; RIL strips CR
        std::vector<uint8_t> bytes(atCmd, atCmd + atLen);
        // Match HIDL: often expects CR-terminated; include '\r'.
        bytes.push_back(static_cast<uint8_t>('\r'));
        hidl_vec<uint8_t> vec;
        vec.setToExternal(bytes.data(), bytes.size());

        Parcel req, unused;
        status_t st = req.writeInterfaceToken(kHwRadioExDesc);
        if (st != OK) return;
        if ((st = req.writeInt32(serial)) != OK) return;
        size_t parent = 0;
        if ((st = req.writeBuffer(&vec, sizeof(vec), &parent)) != OK) {
            ALOGW("[%s] mirror ATCI writeBuffer failed: %d", mInstance.c_str(), st);
            return;
        }
        size_t child = 0;
        if ((st = req.writeEmbeddedBuffer(vec.data(), vec.size(), &child, parent,
                                          hidl_vec<uint8_t>::kOffsetOfBuffer)) != OK) {
            ALOGW("[%s] mirror ATCI writeEmbeddedBuffer failed: %d", mInstance.c_str(), st);
            return;
        }
        st = hwRemote->transact(kHwCodeSendAtciRequest, req, &unused, IBinder::FLAG_ONEWAY);
        ALOGI("[%s] mirror sendAtciRequest(%s) st=%d (%s)", mInstance.c_str(), atCmd, st,
              kPropMirrorVolteAtci);

        // Classical stack: EIMSVOLTE/EIMSWFC true → AT+EIMS=1.
        if (featureId == kFeatureVoiceOverLte &&
            android::base::GetBoolProperty(kPropMirrorImsEnable, false)) {
            Parcel req2, unused2;
            if (req2.writeInterfaceToken(kHwRadioExDesc) != OK) return;
            if (req2.writeInt32(serial + 1) != OK) return;
            if (req2.writeInt32(value != 0 ? 1 : 0) != OK) return;  // bool as int32
            status_t st2 =
                    hwRemote->transact(kHwCodeSetImsEnable, req2, &unused2, IBinder::FLAG_ONEWAY);
            ALOGI("[%s] mirror setImsEnable(%d) st=%d (%s)", mInstance.c_str(), value != 0, st2,
                  kPropMirrorImsEnable);
        }
    }

    // Optional: still call setVendorSetting for CT/prop side-effects (no AT on Huawei).
    void maybeMirrorVolteVendorSetting(const sp<IBinder>& hwRemote, int32_t serial,
                                       int32_t featureId, int32_t value) {
        if (!android::base::GetBoolProperty(kPropMirrorVolteVs, false)) return;
        int32_t setting = -1;
        if (featureId == kFeatureVoiceOverLte) {
            setting = kVendorSettingVolteEnable;
        } else if (featureId == kFeatureVideoOverLte) {
            setting = kVendorSettingVilteEnable;
        } else {
            return;
        }
        const char* valStr = (value != 0) ? "1" : "0";
        Parcel req, unused;
        status_t st = req.writeInterfaceToken(kHwRadioExDesc);
        if (st != OK) return;
        if ((st = req.writeInt32(serial)) != OK) return;
        if ((st = req.writeInt32(setting)) != OK) return;
        hidl_string hs(valStr);
        size_t parent = 0;
        if ((st = req.writeBuffer(&hs, sizeof(hs), &parent)) != OK) {
            ALOGW("[%s] mirror setVendorSetting writeBuffer failed: %d", mInstance.c_str(), st);
            return;
        }
        size_t child = 0;
        if ((st = req.writeEmbeddedBuffer(hs.c_str(), hs.size() + 1, &child, parent,
                                          hidl_string::kOffsetOfBuffer)) != OK) {
            ALOGW("[%s] mirror setVendorSetting writeEmbeddedBuffer failed: %d",
                  mInstance.c_str(), st);
            return;
        }
        st = hwRemote->transact(kHwCodeSetVendorSetting, req, &unused, IBinder::FLAG_ONEWAY);
        ALOGI("[%s] mirror setVendorSetting(setting=%d, val=%s) st=%d (%s)", mInstance.c_str(),
              setting, valStr, st, kPropMirrorVolteVs);
    }
    status_t handleSetResponseFunctionsIms(const sp<IBinder>& hwRemote,
                                           const Parcel& data, Parcel* reply,
                                           uint32_t flags, TransactCallback callback) {
        data.setDataPosition(0);
        if (!data.enforceInterface(kMtkRadioExDesc)) {
            return android::BAD_TYPE;
        }
        sp<IBinder> respBinder = data.readStrongBinder();
        sp<IBinder> indBinder = data.readStrongBinder();

        sp<IBinder> respBridge;
        sp<IBinder> indBridge;
        if (respBinder != nullptr) {
            respBridge = new CallbackBridge(
                respBinder, kHwImsRespDesc, kMtkImsRespDesc,
                kImsRespMap, sizeof(kImsRespMap) / sizeof(kImsRespMap[0]), "ImsResp");
        }
        if (indBinder != nullptr) {
            indBridge = new CallbackBridge(
                indBinder, kHwImsIndDesc, kMtkImsIndDesc,
                kImsIndMap, sizeof(kImsIndMap) / sizeof(kImsIndMap[0]), "ImsInd");
        }

        {
            std::lock_guard<std::mutex> lk(mLock);
            mRespBridge = respBridge;
            mIndBridge = indBridge;
        }

        Parcel out;
        out.writeInterfaceToken(kHwRadioExDesc);
        out.writeStrongBinder(respBridge);
        out.writeStrongBinder(indBridge);

        Parcel hwReply;
        status_t st = hwRemote->transact(kCodeSetResponseFunctionsIms, out, &hwReply, flags);
        ALOGI("[%s] setResponseFunctionsIms(resp=%p, ind=%p) -> st=%d",
              mInstance.c_str(), respBinder.get(), indBinder.get(), st);
        if (st == OK && android::base::GetBoolProperty(kPropBootImscfg, true)) {
            // Ims client just bound; prefer a short delay over the early-connect
            // 12s fallback so EIMSCFG lands before the first IMS PDN wave.
            std::string instance = mInstance;
            std::thread([this, instance]() {
                std::this_thread::sleep_for(std::chrono::seconds(3));
                if (sendBootImscfg()) {
                    std::lock_guard<std::mutex> lk(mLock);
                    mBootImscfgScheduled = true;
                } else {
                    ALOGW("[%s] boot imscfg after setResponseFunctionsIms failed",
                          instance.c_str());
                }
            }).detach();
        }
        if (st == OK && reply && !(flags & IBinder::FLAG_ONEWAY)) {
            if (hwReply.dataSize() > 0) {
                reply->write(hwReply.data(), hwReply.dataSize());
            } else {
                reply->writeInt32(0);
            }
            if (callback) callback(*reply);
        }
        return st;
    }

    sp<IBinder> getHwRemote() {
        bool justConnected = false;
        {
            std::lock_guard<std::mutex> lk(mLock);
            if (mHwRemote != nullptr) {
                return mHwRemote;
            }
            mHwRemote = nullptr;
            sp<IServiceManager> sm = android::hardware::defaultServiceManager();
            if (sm == nullptr) return nullptr;
            auto ret = sm->get(kHwRadioExDesc, mInstance);
            if (!ret.isOk()) return nullptr;
            sp<IBase> base = ret;
            if (base == nullptr) return nullptr;
            mHwRemote = android::hardware::toBinder(base);
            if (mHwRemote != nullptr) {
                ALOGI("[%s] connected to %s/%s", mInstance.c_str(), kHwRadioExDesc,
                      mInstance.c_str());
                justConnected = true;
            }
        }
        if (justConnected) {
            // Early connect (before Ims client): longer settle for modem AT.
            maybeScheduleBootImscfg(/*delaySec=*/12);
        }
        std::lock_guard<std::mutex> lk(mLock);
        return mHwRemote;
    }

    void clearHwRemote() {
        std::lock_guard<std::mutex> lk(mLock);
        mHwRemote = nullptr;
        // Do not clear mBootImscfgScheduled: a dead binder mid-boot must not
        // spawn another ensure thread while the first is still retrying.
    }

    // Push VoLTE/ViLTE feature values so Huawei RIL emits AT+EIMSCFG=1,1,0,0,1,1.
    // ImsStack alone never hits setImsCfgFeatureValue; without EIMSCFG, EAPNACT IMS fails.
    void maybeScheduleBootImscfg(int delaySec) {
        if (!android::base::GetBoolProperty(kPropBootImscfg, true)) {
            return;
        }
        {
            std::lock_guard<std::mutex> lk(mLock);
            if (mBootImscfgScheduled) {
                return;
            }
            mBootImscfgScheduled = true;
        }
        std::string instance = mInstance;
        std::thread([this, instance, delaySec]() {
            std::this_thread::sleep_for(std::chrono::seconds(delaySec));
            for (int attempt = 0; attempt < 6; ++attempt) {
                if (sendBootImscfg()) {
                    return;
                }
                std::this_thread::sleep_for(std::chrono::seconds(5));
            }
            ALOGW("[%s] boot imscfg: gave up after retries (%s)", instance.c_str(),
                  kPropBootImscfg);
        }).detach();
    }

    bool sendBootImscfg() {
        // Must connect to Huawei imsSlot ourselves; ImsStack may never cause
        // getHwRemote() via setImsCfgFeatureValue.
        sp<IBinder> hwRemote = getHwRemote();
        if (hwRemote == nullptr) {
            ALOGW("[%s] boot imscfg: no Huawei remote", mInstance.c_str());
            return false;
        }
        // Verified live EIMSCFG was 1,1,0,0,1,1 (volte,vilte,vowifi,viwifi,ut_lte,ut_wifi).
        // When clamp_vonr=0, also push VoNR so Gen97 packs volte|(vonr<<1)=3.
        static constexpr int32_t kFeaturesLte[][2] = {
                {kFeatureVoiceOverLte, 1},
                {kFeatureVideoOverLte, 1},
                {2, 0},  // VOICE_OVER_WIFI
                {3, 0},  // VIDEO_OVER_WIFI
                {4, 1},  // UT_OVER_LTE
                {5, 1},  // UT_OVER_WIFI
        };
        static constexpr int32_t kFeaturesVonr[][2] = {
                {kFeatureVoiceOverLte, 1},
                {kFeatureVideoOverLte, 1},
                {2, 0},
                {3, 0},
                {4, 1},
                {5, 1},
                {kFeatureVoiceOverNr, 1},
                {kFeatureVideoOverNr, 0},
        };
        const bool clampVonr = android::base::GetBoolProperty(kPropClampVonr, true);
        const int32_t (*kFeatures)[2] = clampVonr ? kFeaturesLte : kFeaturesVonr;
        const size_t nFeatures = clampVonr
                ? (sizeof(kFeaturesLte) / sizeof(kFeaturesLte[0]))
                : (sizeof(kFeaturesVonr) / sizeof(kFeaturesVonr[0]));
        const int32_t network = 0;
        int32_t serial = 9000;
        for (size_t i = 0; i < nFeatures; ++i) {
            const bool last = (i + 1 == nFeatures);
            Parcel req, unused;
            if (req.writeInterfaceToken(kHwRadioExDesc) != OK) return false;
            if (req.writeInt32(serial++) != OK) return false;
            if (req.writeInt32(kFeatures[i][0]) != OK) return false;
            if (req.writeInt32(network) != OK) return false;
            if (req.writeInt32(kFeatures[i][1]) != OK) return false;
            if (req.writeInt32(last ? 1 : 0) != OK) return false;
            status_t st = hwRemote->transact(kHwCodeSetImsCfgFeatureVal, req, &unused,
                                             IBinder::FLAG_ONEWAY);
            if (st != OK) {
                ALOGW("[%s] boot imscfg feature=%d st=%d", mInstance.c_str(), kFeatures[i][0],
                      st);
                clearHwRemote();
                return false;
            }
            ALOGI("[%s] boot imscfg setImsCfgFeatureValue(feature=%d,val=%d,isLast=%d) (%s)",
                  mInstance.c_str(), kFeatures[i][0], kFeatures[i][1], last ? 1 : 0,
                  kPropBootImscfg);
        }
        return true;
    }

    sp<IBinder> getHwRemoteLocked() {
        std::lock_guard<std::mutex> lk(mLock);
        return mHwRemote;
    }

    std::string mInstance;
    std::mutex mLock;
    sp<IBinder> mHwRemote;
    sp<IBinder> mRespBridge;
    sp<IBinder> mIndBridge;
    bool mBootImscfgScheduled = false;
};

// Register a raw BHwBinder with hwservicemanager via IServiceManager::add (tx code 2).
bool registerWithHwServiceManager(const char* instance, const sp<IBinder>& service) {
    sp<IBinder> smBinder = ProcessState::self()->getContextObject(nullptr);
    if (smBinder == nullptr) {
        ALOGE("Failed to get hwservicemanager context object");
        return false;
    }
    Parcel data, reply;
    data.writeInterfaceToken("android.hidl.manager@1.0::IServiceManager");
    hidl_string name(instance);
    size_t parent = 0;
    data.writeBuffer(&name, sizeof(name), &parent);
    size_t child = 0;
    data.writeEmbeddedBuffer(name.c_str(), name.size() + 1, &child, parent, 0);
    data.writeStrongBinder(service);

    // IServiceManager::add is transaction code 2
    status_t st = smBinder->transact(2, data, &reply, 0);
    if (st != OK) {
        ALOGE("IServiceManager::add(%s) transact failed: %d", instance, st);
        return false;
    }
    int32_t status = -1;
    bool added = false;
    reply.readInt32(&status);
    reply.readBool(&added);
    ALOGI("IServiceManager::add(%s/%s) status=%d added=%d",
          kMtkRadioExDesc, instance, status, added ? 1 : 0);
    return status == 0 && added;
}

} // namespace

int main() {
    ALOGI("mtkradioex_bridge starting...");
    configureRpcThreadpool(4, true);

    sp<MtkRadioExBridge> slot1 = new MtkRadioExBridge("imsSlot1");
    sp<MtkRadioExBridge> slot2 = new MtkRadioExBridge("imsSlot2");

    // Retry registration briefly in case hwservicemanager is still initializing
    bool registered = false;
    for (int attempt = 0; attempt < 5; ++attempt) {
        bool ok1 = registerWithHwServiceManager("imsSlot1", slot1);
        bool ok2 = registerWithHwServiceManager("imsSlot2", slot2);
        if (ok1 && ok2) {
            registered = true;
            break;
        }
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    // Do not wait for an MTK ImsService client: ImsStack never calls
    // setImsCfgFeatureValue, so getHwRemote() would otherwise never run.
    if (registered) {
        slot1->scheduleBootImscfgFromMain();
        slot2->scheduleBootImscfgFromMain();
    }

    ALOGI("mtkradioex_bridge ready, joining threadpool");
    joinRpcThreadpool();
    return 0;
}
