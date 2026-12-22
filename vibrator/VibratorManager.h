/*
 * SPDX-License-Identifier: Apache-2.0
 * Minimal IVibratorManager wrapping the single AW8624 vibrator.
 */

#pragma once

#include <aidl/android/hardware/vibrator/BnVibratorManager.h>

#include "Vibrator.h"

namespace aidl {
namespace android {
namespace hardware {
namespace vibrator {

class VibratorManager : public BnVibratorManager {
  public:
    explicit VibratorManager(std::shared_ptr<Vibrator> vibrator)
        : mVibrator(std::move(vibrator)) {}

    ndk::ScopedAStatus getCapabilities(int32_t* _aidl_return) override;
    ndk::ScopedAStatus getVibratorIds(std::vector<int32_t>* _aidl_return) override;
    ndk::ScopedAStatus getVibrator(int32_t vibratorId,
                                   std::shared_ptr<IVibrator>* _aidl_return) override;
    ndk::ScopedAStatus prepareSynced(const std::vector<int32_t>& vibratorIds) override;
    ndk::ScopedAStatus triggerSynced(const std::shared_ptr<IVibratorCallback>& callback) override;
    ndk::ScopedAStatus cancelSynced() override;

  private:
    std::shared_ptr<Vibrator> mVibrator;
    static constexpr int32_t kVibratorId = 0;
};

}  // namespace vibrator
}  // namespace hardware
}  // namespace android
}  // namespace aidl
