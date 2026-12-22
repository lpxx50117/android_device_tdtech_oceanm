/*
 * TDTech OceanM health HAL — real power_supply + MTK UI_SOC.
 *
 * Kernel exposes present/status/voltage/current/temp, but capacity often stays
 * -1 and UI_SOC=65535 until fuelgauged is running. Prefer UI_SOC when valid;
 * otherwise estimate SoC from voltage so BatteryService never sees level=0.
 */

#define LOG_TAG "android.hardware.health-service.oceanm"

#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/strings.h>
#include <android/binder_interface_utils.h>
#include <cutils/klog.h>
#include <health-impl/Health.h>
#include <health/utils.h>
#include <utils/String8.h>

#include <cstdlib>
#include <optional>
#include <string>


using aidl::android::hardware::health::HalHealthLoop;
using aidl::android::hardware::health::Health;

namespace aidl::android::hardware::health {
namespace {

constexpr const char* kUiSocPath = "/sys/devices/platform/battery/UI_SOC";

std::optional<int> ReadIntFile(const char* path) {
    std::string s;
    if (!::android::base::ReadFileToString(path, &s)) {
        return std::nullopt;
    }
    s = ::android::base::Trim(s);
    if (s.empty()) return std::nullopt;
    char* end = nullptr;
    const long v = strtol(s.c_str(), &end, 10);
    if (end == s.c_str()) return std::nullopt;
    return static_cast<int>(v);
}

// Rough Li-ion OCV map for ~4.40 V max cells used on this device.
int EstimateSocFromVoltageMv(int voltage_mv) {
    if (voltage_mv <= 0) return 1;
    struct Point {
        int mv;
        int pct;
    };
    static constexpr Point kTable[] = {
            {3400, 0},  {3500, 5},  {3600, 12}, {3700, 22}, {3750, 30},
            {3800, 40}, {3850, 48}, {3900, 55}, {3950, 62}, {4000, 70},
            {4050, 76}, {4100, 82}, {4150, 87}, {4200, 91}, {4250, 95},
            {4300, 98}, {4360, 100},
    };
    if (voltage_mv <= kTable[0].mv) return 1;
    const size_t n = sizeof(kTable) / sizeof(kTable[0]);
    if (voltage_mv >= kTable[n - 1].mv) return 100;
    for (size_t i = 1; i < n; ++i) {
        if (voltage_mv <= kTable[i].mv) {
            const int mv0 = kTable[i - 1].mv;
            const int pct0 = kTable[i - 1].pct;
            const int mv1 = kTable[i].mv;
            const int pct1 = kTable[i].pct;
            return pct0 + (pct1 - pct0) * (voltage_mv - mv0) / (mv1 - mv0);
        }
    }
    return 50;
}

}  // namespace

class HealthImpl : public Health {
  public:
    HealthImpl(std::string_view instance_name, std::unique_ptr<struct healthd_config>&& config)
        : Health(instance_name, std::move(config)) {}

  protected:
    void UpdateHealthInfo(HealthInfo* health_info) override {
        // Real fields come from BatteryMonitor (sysfs). Only fix SoC when FG is
        // not ready (capacity=-1 / 0 / >100).
        if (auto ui = ReadIntFile(kUiSocPath); ui && *ui >= 0 && *ui <= 100) {
            health_info->batteryLevel = *ui;
        } else if (health_info->batteryLevel <= 0 || health_info->batteryLevel > 100) {
            health_info->batteryLevel =
                    EstimateSocFromVoltageMv(health_info->batteryVoltageMillivolts);
        }

        if (health_info->batteryVoltageMillivolts > 2500) {
            health_info->batteryPresent = true;
        }
        if (health_info->batteryTechnology.empty()) {
            health_info->batteryTechnology = "Li-ion";
        }
    }
};

}  // namespace aidl::android::hardware::health

int main() {
#ifdef __ANDROID_RECOVERY__
    android::base::InitLogging(NULL, android::base::KernelLogger);
#endif
    auto config = std::make_unique<healthd_config>();
    ::android::hardware::health::InitHealthdConfig(config.get());
    // Prefer lowercase "battery" (type=Battery); Huawei "Battery" is type=Unknown.
    config->batteryStatusPath =
            android::String8("/sys/class/power_supply/battery/status");
    config->batteryHealthPath =
            android::String8("/sys/class/power_supply/battery/health");
    config->batteryPresentPath =
            android::String8("/sys/class/power_supply/battery/present");
    config->batteryCapacityPath =
            android::String8("/sys/class/power_supply/battery/capacity");
    config->batteryVoltagePath =
            android::String8("/sys/class/power_supply/battery/voltage_now");
    config->batteryCurrentNowPath =
            android::String8("/sys/class/power_supply/battery/current_now");
    config->batteryCurrentAvgPath =
            android::String8("/sys/class/power_supply/battery/current_avg");
    config->batteryChargeCounterPath =
            android::String8("/sys/class/power_supply/battery/charge_counter");
    config->batteryFullChargePath =
            android::String8("/sys/class/power_supply/battery/charge_full");
    config->batteryTemperaturePath =
            android::String8("/sys/class/power_supply/battery/temp");
    config->batteryTechnologyPath =
            android::String8("/sys/class/power_supply/battery/technology");
    config->batteryCycleCountPath =
            android::String8("/sys/class/power_supply/battery/cycle_count");

    auto binder = ndk::SharedRefBase::make<aidl::android::hardware::health::HealthImpl>(
            "default", std::move(config));

    KLOG_INFO(LOG_TAG, "Starting OceanM health HAL (sysfs + UI_SOC/voltage SoC).");
    auto hal_health_loop = std::make_shared<HalHealthLoop>(binder, binder);
    return hal_health_loop->StartLoop();
}
