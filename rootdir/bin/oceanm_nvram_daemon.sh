#!/system/bin/sh
# A10 libnvram needs Basename/Trim(string); A17 libbase dropped those ABIs.
# init setenv LD_PRELOAD is flaky — wrap like oceanm_fuelgauged_nvram.sh.
export LD_PRELOAD=/vendor/lib/libbase_basename_compat.so
exec /vendor/bin/nvram_daemon "$@"
