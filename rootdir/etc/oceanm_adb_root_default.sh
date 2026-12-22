#!/system/bin/sh
# Clean flash: seed rooted debugging on. A later user toggle writes 0/1 and
# this script leaves that choice alone on the next boot.
if [ "$1" = "adb" ]; then
    v=$(settings get global adb_enabled 2>/dev/null)
    if [ "$v" = "null" ] || [ -z "$v" ]; then
        settings put global adb_enabled 1
    fi
    exit 0
fi

if [ ! -e /data/adbroot/enabled ]; then
    echo -n 1 > /data/adbroot/enabled
fi
if [ "$(cat /data/adbroot/enabled 2>/dev/null)" = "1" ]; then
    setprop service.adb.root 1
    setprop ctl.restart adbd
fi
