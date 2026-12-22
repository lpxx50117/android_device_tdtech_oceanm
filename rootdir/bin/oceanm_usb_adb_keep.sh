#!/vendor/bin/sh
# Keep adbd + UDC alive during bootanim / 2nd-screen without needless rebinds.
# Blind sys.usb.config flips drop the whole gadget from the host (lsusb empty).
# After boot_completed: never flip config / never poke UDC.

export PATH=/system/bin:/system/xbin:/vendor/bin

ctl="$(getprop sys.usb.controller)"
[ -n "$ctl" ] || ctl=musb-hdrc

cfg="$(getprop sys.usb.config)"
adbd="$(getprop init.svc.adbd)"
udc="$(cat /config/usb_gadget/g1/UDC 2>/dev/null)"
booted="$(getprop sys.boot_completed)"

if [ "$booted" = "1" ]; then
    if [ "$adbd" != "running" ]; then
        start adbd
        log -t oceanm_usb "keep: post-boot adbd dead -> start (cfg=$cfg)"
    fi
    exit 0
fi

# Pre-desktop: prefer plain adb. Only setprop when empty or gadget/adbd dead.
need=0
case "$cfg" in
    ""|"none") need=1 ;;
esac
if [ "$adbd" != "running" ]; then
    need=1
fi
if [ -z "$udc" ] || [ "$udc" = "none" ]; then
    need=1
fi
if [ "$need" = "1" ] && [ "$cfg" != "adb" ]; then
    log -t oceanm_usb "keep: pre-desktop cfg=$cfg adbd=$adbd udc=$udc -> adb"
    setprop sys.usb.config adb
    cfg=adb
fi

if [ "$(getprop init.svc.adbd)" != "running" ]; then
    start adbd
fi

udc="$(cat /config/usb_gadget/g1/UDC 2>/dev/null)"
if [ -z "$udc" ] || [ "$udc" = "none" ]; then
    if [ ! -e /config/usb_gadget/g1/configs/b.1/f1 ]; then
        ln -s /config/usb_gadget/g1/functions/ffs.adb \
            /config/usb_gadget/g1/configs/b.1/f1 2>/dev/null
    fi
    echo "$ctl" > /config/usb_gadget/g1/UDC 2>/dev/null
    log -t oceanm_usb "keep: bound UDC=$ctl"
fi

exit 0
