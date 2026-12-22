#!/system/bin/sh
# A10 libsysenv/libnvram need Basename(string); A17 libbase dropped it.
export LD_PRELOAD=/vendor/lib/libbase_basename_compat.so
exec /vendor/bin/ccci_mdinit "$@"
