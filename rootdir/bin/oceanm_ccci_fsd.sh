#!/system/bin/sh
# 32-bit ccci_fsd + libnvram need Basename(string). No TEE anti-preload.
export LD_PRELOAD=/vendor/lib/libbase_basename_compat.so
exec /vendor/bin/ccci_fsd "$@"
