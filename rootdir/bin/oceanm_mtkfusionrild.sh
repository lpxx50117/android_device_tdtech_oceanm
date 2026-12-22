#!/system/bin/sh
# Do NOT set LD_PRELOAD: libteec_vendor aborts on "so library override".
# Private ABI shims only (String16/SharedBuffer localized + Basename DT_NEEDED).
# Never replace global /vendor/lib64/libmtkutils.so — that hangs at logo.
if [ -d /vendor/lib64/oceanm_ril ]; then
    export LD_LIBRARY_PATH=/vendor/lib64/oceanm_ril:${LD_LIBRARY_PATH}
fi
exec /vendor/bin/hw/mtkfusionrild "$@"
