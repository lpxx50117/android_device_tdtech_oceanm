#!/vendor/bin/sh
# After boot_completed: keep plain adb alive — never flip to mtp,adb / never
# write UDC "none". Framework + OEM usb@1.1 used to leave the gadget unbound
# (host: device gone until unplug/replug). Re-bind only if UDC is empty.

export PATH=/system/bin:/system/xbin:/vendor/bin

ctl="$(getprop sys.usb.controller)"
[ -n "$ctl" ] || ctl=musb-hdrc

cfg="$(getprop sys.usb.config)"
adbd="$(getprop init.svc.adbd)"
udc="$(cat /config/usb_gadget/g1/UDC 2>/dev/null)"
ffs="$(getprop sys.usb.ffs.ready)"
state="$(getprop sys.usb.state)"

# Prefer persist/sys plain adb; do not invent mtp here.
case "$cfg" in
    ""|"none"|"hid")
        log -t oceanm_usb "desktop: cfg=$cfg -> adb"
        setprop sys.usb.config adb
        cfg=adb
        ;;
esac

if [ "$adbd" != "running" ]; then
    start adbd 2>/dev/null
    log -t oceanm_usb "desktop: revived dead adbd"
    # ffs.ready may clear while adbd restarts; give it a moment then re-read.
    sleep 1
    ffs="$(getprop sys.usb.ffs.ready)"
    udc="$(cat /config/usb_gadget/g1/UDC 2>/dev/null)"
fi

# Gadget unbound after desktop transition — host sees nothing until cable cycle.
# Bind without tearing down (no UDC=none).
if [ -z "$udc" ] || [ "$udc" = "none" ]; then
    if [ ! -e /config/usb_gadget/g1/configs/b.1/f1 ]; then
        ln -s /config/usb_gadget/g1/functions/ffs.adb \
            /config/usb_gadget/g1/configs/b.1/f1 2>/dev/null
    fi
    echo "$ctl" > /config/usb_gadget/g1/UDC 2>/dev/null
    log -t oceanm_usb "desktop: rebound UDC=$ctl (was empty) ffs=$ffs state=$state"
else
    log -t oceanm_usb "desktop: ok cfg=$cfg adbd=$(getprop init.svc.adbd) udc=$udc ffs=$ffs state=$state"
fi

exit 0
