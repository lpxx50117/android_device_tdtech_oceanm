#!/system/bin/sh
# A10 libnvram needs Basename(string); A17 libbase dropped it.
# init setenv LD_PRELOAD is flaky (proprietary rc often wins) — wrap instead.
export LD_PRELOAD=/vendor/lib/libbase_basename_compat.so
exec /vendor/bin/fuelgauged_nvram "$@"
