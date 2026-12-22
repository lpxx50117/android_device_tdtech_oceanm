#define LOG_TAG "oceanm_ncfg"

#include <android-base/properties.h>
#include <android/hidl/manager/1.0/IServiceManager.h>
#include <hidl/HidlBinderSupport.h>
#include <hidl/HidlSupport.h>
#include <hidl/HidlTransportSupport.h>
#include <hidl/ServiceManagement.h>
#include <hwbinder/IBinder.h>
#include <hwbinder/Parcel.h>
#include <log/log.h>

#include <chrono>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using android::OK;
using android::sp;
using android::status_t;
using android::hardware::hidl_string;
using android::hardware::IBinder;
using android::hardware::Parcel;
using android::hardware::defaultServiceManager;
using android::hidl::base::V1_0::IBase;
using android::hidl::manager::V1_0::IServiceManager;

namespace {

constexpr const char* kHwRadioDesc22 = "vendor.huawei.hardware.radio@2.2::IRadio";
constexpr const char* kHwRadioDesc21 = "vendor.huawei.hardware.radio@2.1::IRadio";
constexpr const char* kHwRadioDesc20 = "vendor.huawei.hardware.radio@2.0::IRadio";
// HIDL IRadio::sendSimMatchedOperatorInfo, from vendor.huawei.hardware.radio@2.0 Bp.
// Bp uses FLAG_ONEWAY; a wrong interface token can still look like transact OK.
constexpr uint32_t kCodeSendSimMatchedOperatorInfo = 27;
// Android TelephonyManager.SIM_STATE_READY. RIL copies this through as NCFG state.
constexpr int32_t kSimStateReady = 5;

// HIDL Parcel stores binder_buffer_object pointers and copies them at
// transact(). The hidl_string and its bytes must stay alive until then.
status_t writeHidlString(Parcel* p, const hidl_string& hs) {
    size_t parent = 0;
    status_t st = p->writeBuffer(&hs, sizeof(hs), &parent);
    if (st != OK) return st;
    return writeEmbeddedToParcel(hs, p, parent, 0);
}

std::vector<std::string> splitComma(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == ',') {
            out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    out.push_back(cur);
    return out;
}

// MCF operator bins are named CMCC_CN / CUCC_CN / TELECOM_CN.
// 45507 is China Telecom Macao roaming; stock maps it to TELECOM_CN.
// CTM_MO.bin on this image is a 372-byte stub, so do not select it.
const char* mcfKeyForSim(const std::string& numeric) {
    if (numeric == "46000" || numeric == "46002" || numeric == "46007" ||
        numeric == "46008") {
        return "CMCC_CN";
    }
    if (numeric == "46001" || numeric == "46006" || numeric == "46009") {
        return "CUCC_CN";
    }
    if (numeric == "46003" || numeric == "46005" || numeric == "46011" ||
        numeric == "46012" || numeric == "45502" || numeric == "45507" ||
        numeric == "45431") {
        return "TELECOM_CN";
    }
    return nullptr;
}

// Home CMCC/CUCC IMS already comes up without Huawei NCFG. MCF MultiLoad can
// disturb the active voice path, so skip those operators on whichever slot
// they sit in. Telecom / Macao roaming still maps to TELECOM_CN.
bool ncfgNeededForKey(const char* key) {
    if (key == nullptr) return false;
    return std::string(key) == "TELECOM_CN";
}

std::pair<sp<IBinder>, const char*> getHwRadio(const char* instance) {
    sp<IServiceManager> sm = defaultServiceManager();
    if (sm == nullptr) return {nullptr, nullptr};
    const char* descs[] = {kHwRadioDesc22, kHwRadioDesc21, kHwRadioDesc20};
    for (const char* desc : descs) {
        auto ret = sm->get(desc, instance);
        if (!ret.isOk()) continue;
        sp<IBase> base = ret;
        if (base == nullptr) continue;
        sp<IBinder> binder = android::hardware::toBinder(base);
        if (binder != nullptr) {
            ALOGI("connected %s/%s", desc, instance);
            return {binder, desc};
        }
    }
    return {nullptr, nullptr};
}

bool sendNcfg(const sp<IBinder>& remote, int serial, const char* mcfKey) {
    Parcel req, reply;
    // sendSimMatchedOperatorInfo lives on @2.0. BnHwRadio::enforceInterface
    // expects vendor.huawei.hardware.radio@2.0::IRadio even when the live
    // instance was looked up as @2.2. A @2.2 token is dropped; oneway still
    // returns OK and RIL never sees RequestNcfg.
    if (req.writeInterfaceToken(kHwRadioDesc20) != OK) return false;
    if (req.writeInt32(serial) != OK) return false;
    // librilfusion packs the second HIDL string into RIL payload+0.
    // GetRequestNcfgOperName reads that as operName unless
    // persist.odm.radio.force_nvcfg_file[_1] is set. handleNcfgRequest
    // drops empty / "NULL". Put the MCF key in both HIDL strings so a
    // swapped operName/operKey order still resolves TELECOM_CN.bin.
    hidl_string operKey(mcfKey);
    hidl_string operName(mcfKey);
    hidl_string extra("");
    if (writeHidlString(&req, operKey) != OK) return false;
    if (writeHidlString(&req, operName) != OK) return false;
    if (req.writeInt32(kSimStateReady) != OK) return false;
    if (writeHidlString(&req, extra) != OK) return false;
    status_t st = remote->transact(kCodeSendSimMatchedOperatorInfo, req, &reply,
                                   IBinder::FLAG_ONEWAY);
    ALOGI("sendSimMatchedOperatorInfo serial=%d key=%s token=%s st=%d", serial,
          mcfKey, kHwRadioDesc20, st);
    return st == OK;
}

void waitForBootCompleted() {
    for (int i = 0; i < 120; ++i) {
        if (android::base::GetProperty("sys.boot_completed", "") == "1") {
            ALOGI("boot_completed");
            return;
        }
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    ALOGW("timeout waiting boot_completed");
}

bool waitForSims(std::vector<std::string>* numerics) {
    for (int i = 0; i < 90; ++i) {
        std::string state = android::base::GetProperty("gsm.sim.state", "");
        std::string numeric =
                android::base::GetProperty("gsm.sim.operator.numeric", "");
        auto states = splitComma(state);
        auto nums = splitComma(numeric);
        bool anyLoaded = false;
        bool pending = false;
        for (const auto& st : states) {
            if (st == "LOADED" || st == "READY") anyLoaded = true;
            if (st == "NOT_READY" || st == "UNKNOWN" || st.empty()) pending = true;
        }
        if (anyLoaded && !pending && nums.size() >= states.size()) {
            *numerics = nums;
            ALOGI("SIM ready state=%s numeric=%s", state.c_str(), numeric.c_str());
            return true;
        }
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    ALOGW("timeout waiting SIM; state=%s numeric=%s",
          android::base::GetProperty("gsm.sim.state", "").c_str(),
          android::base::GetProperty("gsm.sim.operator.numeric", "").c_str());
    *numerics = splitComma(
            android::base::GetProperty("gsm.sim.operator.numeric", ""));
    return !numerics->empty();
}

}  // namespace

int main() {
    ALOGI("oceanm_ncfg starting");
    android::hardware::configureRpcThreadpool(1, false);

    waitForBootCompleted();

    std::vector<std::string> numerics;
    waitForSims(&numerics);
    // Give RIL a beat after SIM LOADED before MCF MultiLoad.
    std::this_thread::sleep_for(std::chrono::seconds(2));

    const char* instances[] = {"slot1", "slot2"};
    int serial = 2700;
    for (int slot = 0; slot < 2; ++slot) {
        std::string numeric =
                (slot < static_cast<int>(numerics.size())) ? numerics[slot] : "";
        const char* key = mcfKeyForSim(numeric);
        if (key == nullptr) {
            ALOGI("slot%d numeric=%s skip (no MCF map)", slot, numeric.c_str());
            continue;
        }
        if (!ncfgNeededForKey(key)) {
            ALOGI("slot%d numeric=%s key=%s skip (operator IMS already up)",
                  slot, numeric.c_str(), key);
            continue;
        }

        sp<IBinder> remote;
        const char* desc = nullptr;
        for (int attempt = 0; attempt < 30 && remote == nullptr; ++attempt) {
            auto got = getHwRadio(instances[slot]);
            remote = got.first;
            desc = got.second;
            if (remote == nullptr) {
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        }
        if (remote == nullptr || desc == nullptr) {
            ALOGE("slot%d Huawei IRadio/%s missing; VINTF must declare @2.2",
                  slot, instances[slot]);
            continue;
        }

        bool ok = sendNcfg(remote, serial++, key);
        ALOGI("slot%d numeric=%s key=%s sent=%d desc=%s", slot, numeric.c_str(),
              key, ok ? 1 : 0, desc);
        // MultiLoad talks to the modem; give slot0 a beat before slot1.
        std::this_thread::sleep_for(std::chrono::seconds(2));
    }

    ALOGI("oceanm_ncfg done");
    return 0;
}
