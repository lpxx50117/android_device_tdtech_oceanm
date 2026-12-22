/*
 * SPDX-License-Identifier: Apache-2.0
 */

#include "Vibrator.h"

#include <android-base/logging.h>
#include <fcntl.h>
#include <algorithm>
#include <fstream>
#include <thread>
#include <unistd.h>

namespace aidl {
namespace android {
namespace hardware {
namespace vibrator {

Vibrator::Vibrator() {
    // Boot-safe: sysfs-only. /dev/haptics + ram_update deferred until 2nd-screen
    // hang is ruled out (write path can block binder during SystemUI bringup).
    mHapticsDevOk = false;
    LOG(INFO) << "OceanM vibrator: sysfs-only (haptics/ram_update disabled)";
}

ndk::ScopedAStatus Vibrator::setNode(const char* path, int32_t value) {
    std::ofstream file(path);
    if (!file.is_open()) {
        LOG(ERROR) << "Failed to write " << value << " to " << path;
        return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_SERVICE_SPECIFIC));
    }
    file << value << std::endl;
    return ndk::ScopedAStatus::ok();
}

bool Vibrator::writeHapticsDev(const std::string& cmd) {
    int fd = open(kHapticsDev, O_RDWR | O_CLOEXEC);
    if (fd < 0) return false;
    ssize_t n = write(fd, cmd.c_str(), cmd.size());
    close(fd);
    if (n < 0) {
        LOG(ERROR) << "write /dev/haptics failed for '" << cmd << "'";
        return false;
    }
    return true;
}

int Vibrator::gainForStrength(EffectStrength strength) {
    if (strength == EffectStrength::LIGHT) return 0x20;
    if (strength == EffectStrength::STRONG) return 0x40;
    return 0x2c;
}

ndk::ScopedAStatus Vibrator::playEffect(const char* oemName, int index, int gain) {
    // Prefer OEM char-dev (applies cali / brake / loaded waveforms).
    if (mHapticsDevOk && oemName != nullptr) {
        if (writeHapticsDev(oemName)) {
            return ndk::ScopedAStatus::ok();
        }
        // Some kernels want "start <name>"
        if (writeHapticsDev(std::string("start ") + oemName)) {
            return ndk::ScopedAStatus::ok();
        }
    }

    // Sysfs RAM one-shot fallback (needs haptic.bin loaded into RAM).
    ndk::ScopedAStatus status = setNode(kVibratorActivateMode, kModeRam);
    if (!status.isOk()) return status;
    status = setNode(kVibratorGain, gain);
    if (!status.isOk()) return status;
    status = setNode(kVibratorIndex, index);
    if (!status.isOk()) return status;
    return setNode(kVibratorActivate, 1);
}

void Vibrator::pulseFor(int32_t timeoutMs, const char* oemName, int index, int gain) {
    constexpr int32_t kPulseMs = 45;
    constexpr int32_t kGapMs = 55;
    int32_t left = timeoutMs;
    while (left > 0) {
        uint64_t session = mSession.load();
        playEffect(oemName, index, gain);
        int32_t sleepMs = std::min(kPulseMs, left);
        usleep(sleepMs * 1000);
        left -= sleepMs;
        if (mSession.load() != session) return;
        if (left <= 0) break;
        sleepMs = std::min(kGapMs, left);
        usleep(sleepMs * 1000);
        left -= sleepMs;
        if (mSession.load() != session) return;
    }
}

ndk::ScopedAStatus Vibrator::getCapabilities(int32_t* _aidl_return) {
    *_aidl_return = IVibrator::CAP_ON_CALLBACK | IVibrator::CAP_PERFORM_CALLBACK |
                    IVibrator::CAP_AMPLITUDE_CONTROL;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::off() {
    mSession.fetch_add(1);
    if (mHapticsDevOk) {
        writeHapticsDev("stop");
        writeHapticsDev("haptic.null");
    }
    return setNode(kVibratorActivate, 0);
}

ndk::ScopedAStatus Vibrator::on(int32_t timeoutMs,
                                const std::shared_ptr<IVibratorCallback>& callback) {
    if (timeoutMs < 1) {
        return off();
    }

    mSession.fetch_add(1);
    uint64_t session = mSession.load();

    if (timeoutMs <= 100) {
        ndk::ScopedAStatus status =
                playEffect("haptic.common.click", kIndexClick, 0x2c);
        if (!status.isOk()) return status;
        if (callback != nullptr) {
            std::thread([=] {
                usleep(timeoutMs * 1000);
                if (mSession.load() == session) callback->onComplete();
            }).detach();
        }
        return ndk::ScopedAStatus::ok();
    }

    std::thread([=] {
        pulseFor(timeoutMs, "haptic.common.long_press", kIndexTick, 0x28);
        if (callback != nullptr && mSession.load() == session) {
            callback->onComplete();
        }
    }).detach();
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::perform(Effect effect, EffectStrength strength,
                                     const std::shared_ptr<IVibratorCallback>& callback,
                                     int32_t* _aidl_return) {
    auto it = mEffects.find(effect);
    if (it == mEffects.end()) {
        return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
    }
    if (strength != EffectStrength::LIGHT && strength != EffectStrength::MEDIUM &&
        strength != EffectStrength::STRONG) {
        return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
    }

    mSession.fetch_add(1);
    uint64_t session = mSession.load();
    const EffectSpec& spec = it->second;
    ndk::ScopedAStatus status =
            playEffect(spec.oemName, spec.index, gainForStrength(strength));
    if (!status.isOk()) return status;
    if (callback != nullptr) {
        std::thread([=] {
            usleep(spec.settleMs * 1000);
            if (mSession.load() == session) callback->onComplete();
        }).detach();
    }
    *_aidl_return = spec.settleMs;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getSupportedEffects(std::vector<Effect>* _aidl_return) {
    for (const auto& pair : mEffects) {
        _aidl_return->push_back(pair.first);
    }
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::setAmplitude(float amplitude) {
    if (amplitude <= 0.0f || amplitude > 1.0f) {
        return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_ILLEGAL_ARGUMENT));
    }
    return setNode(kVibratorGain, static_cast<int32_t>(amplitude * 0x40));
}

ndk::ScopedAStatus Vibrator::setExternalControl(bool /*enabled*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::getCompositionDelayMax(int32_t* /*maxDelayMs*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::getCompositionSizeMax(int32_t* /*maxSize*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::getSupportedPrimitives(std::vector<CompositePrimitive>* /*supported*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::getPrimitiveDuration(CompositePrimitive /*primitive*/,
                                                  int32_t* /*durationMs*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::compose(const std::vector<CompositeEffect>& /*composite*/,
                                     const std::shared_ptr<IVibratorCallback>& /*callback*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::getSupportedAlwaysOnEffects(std::vector<Effect>* /*_aidl_return*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::alwaysOnEnable(int32_t /*id*/, Effect /*effect*/,
                                            EffectStrength /*strength*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::alwaysOnDisable(int32_t /*id*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::getResonantFrequency(float* /*resonantFreqHz*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::getQFactor(float* /*qFactor*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::getFrequencyResolution(float* /*freqResolutionHz*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::getFrequencyMinimum(float* /*freqMinimumHz*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::getBandwidthAmplitudeMap(std::vector<float>* /*_aidl_return*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::getPwlePrimitiveDurationMax(int32_t* /*durationMs*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::getPwleCompositionSizeMax(int32_t* /*maxSize*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::getSupportedBraking(std::vector<Braking>* /*supported*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}
ndk::ScopedAStatus Vibrator::composePwle(const std::vector<PrimitivePwle>& /*composite*/,
                                         const std::shared_ptr<IVibratorCallback>& /*callback*/) {
    return ndk::ScopedAStatus(AStatus_fromExceptionCode(EX_UNSUPPORTED_OPERATION));
}

}  // namespace vibrator
}  // namespace hardware
}  // namespace android
}  // namespace aidl
