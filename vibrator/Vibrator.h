/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * OceanM AW8624: prefer /dev/haptics (OEM) + ensure haptic.bin is loaded into RAM.
 * Empty RAM waveforms play as an audible hiss on this LRA.
 */

#pragma once

#include <aidl/android/hardware/vibrator/BnVibrator.h>
#include <atomic>
#include <map>
#include <mutex>
#include <string>

namespace aidl {
namespace android {
namespace hardware {
namespace vibrator {

static constexpr int kModeRam = 0;

static constexpr int kIndexClick = 11;
static constexpr int kIndexTick = 31;

static constexpr char kVibratorActivate[] = "/sys/class/leds/vibrator/activate";
static constexpr char kVibratorGain[] = "/sys/class/leds/vibrator/gain";
static constexpr char kVibratorIndex[] = "/sys/class/leds/vibrator/index";
static constexpr char kVibratorActivateMode[] = "/sys/class/leds/vibrator/activate_mode";
static constexpr char kVibratorRamUpdate[] = "/sys/class/leds/vibrator/ram_update";
static constexpr char kHapticsDev[] = "/dev/haptics";

class Vibrator : public BnVibrator {
  public:
    Vibrator();

    ndk::ScopedAStatus getCapabilities(int32_t* _aidl_return) override;
    ndk::ScopedAStatus off() override;
    ndk::ScopedAStatus on(int32_t timeoutMs,
                          const std::shared_ptr<IVibratorCallback>& callback) override;
    ndk::ScopedAStatus perform(Effect effect, EffectStrength strength,
                               const std::shared_ptr<IVibratorCallback>& callback,
                               int32_t* _aidl_return) override;
    ndk::ScopedAStatus getSupportedEffects(std::vector<Effect>* _aidl_return) override;
    ndk::ScopedAStatus setAmplitude(float amplitude) override;
    ndk::ScopedAStatus setExternalControl(bool enabled) override;
    ndk::ScopedAStatus getCompositionDelayMax(int32_t* maxDelayMs) override;
    ndk::ScopedAStatus getCompositionSizeMax(int32_t* maxSize) override;
    ndk::ScopedAStatus getSupportedPrimitives(std::vector<CompositePrimitive>* supported) override;
    ndk::ScopedAStatus getPrimitiveDuration(CompositePrimitive primitive,
                                            int32_t* durationMs) override;
    ndk::ScopedAStatus compose(const std::vector<CompositeEffect>& composite,
                               const std::shared_ptr<IVibratorCallback>& callback) override;
    ndk::ScopedAStatus getSupportedAlwaysOnEffects(std::vector<Effect>* _aidl_return) override;
    ndk::ScopedAStatus alwaysOnEnable(int32_t id, Effect effect, EffectStrength strength) override;
    ndk::ScopedAStatus alwaysOnDisable(int32_t id) override;
    ndk::ScopedAStatus getResonantFrequency(float* resonantFreqHz) override;
    ndk::ScopedAStatus getQFactor(float* qFactor) override;
    ndk::ScopedAStatus getFrequencyResolution(float* freqResolutionHz) override;
    ndk::ScopedAStatus getFrequencyMinimum(float* freqMinimumHz) override;
    ndk::ScopedAStatus getBandwidthAmplitudeMap(std::vector<float>* _aidl_return) override;
    ndk::ScopedAStatus getPwlePrimitiveDurationMax(int32_t* durationMs) override;
    ndk::ScopedAStatus getPwleCompositionSizeMax(int32_t* maxSize) override;
    ndk::ScopedAStatus getSupportedBraking(std::vector<Braking>* supported) override;
    ndk::ScopedAStatus composePwle(const std::vector<PrimitivePwle>& composite,
                                   const std::shared_ptr<IVibratorCallback>& callback) override;

  private:
    static ndk::ScopedAStatus setNode(const char* path, int32_t value);
    static bool writeHapticsDev(const std::string& cmd);
    static int gainForStrength(EffectStrength strength);
    ndk::ScopedAStatus playEffect(const char* oemName, int index, int gain);
    void pulseFor(int32_t timeoutMs, const char* oemName, int index, int gain);

    std::mutex mLock;
    std::atomic<uint64_t> mSession{0};
    bool mHapticsDevOk = false;

    struct EffectSpec {
        const char* oemName;
        int index;
        int32_t settleMs;
    };
    std::map<Effect, EffectSpec> mEffects = {
            {Effect::CLICK, {"haptic.common.click", kIndexClick, 40}},
            {Effect::HEAVY_CLICK, {"haptic.common.click", kIndexClick, 50}},
            {Effect::TICK, {"haptic.common.tick", kIndexTick, 35}},
            {Effect::TEXTURE_TICK, {"haptic.common.tick", kIndexTick, 30}},
    };
};

}  // namespace vibrator
}  // namespace hardware
}  // namespace android
}  // namespace aidl
