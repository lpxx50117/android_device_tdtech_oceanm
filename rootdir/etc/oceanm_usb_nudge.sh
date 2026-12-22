#!/system/bin/sh
# Gentle USB nudge for bring-up. Never writes UDC "none" (that kills the
# gadget and forced the old "stub" dead-USB failure mode).
# Usage (adb root): sh /system_ext/etc/oceanm_usb_nudge.sh

ctl="$(getprop sys.usb.controller)"
[ -n "$ctl" ] || ctl=musb-hdrc
setprop sys.usb.controller "$ctl"

udc="$(cat /config/usb_gadget/g1/UDC 2>/dev/null)"
state="$(cat /sys/class/android_usb/android0/state 2>/dev/null)"

# Only bind if currently unbound — do not tear down a working gadget.
if [ -z "$udc" ] || [ "$udc" = "none" ]; then
    # Ensure adb function link exists before bind.
    if [ ! -e /config/usb_gadget/g1/configs/b.1/f1 ]; then
        ln -s /config/usb_gadget/g1/functions/ffs.adb \
            /config/usb_gadget/g1/configs/b.1/f1 2>/dev/null
    fi
    echo "$ctl" > /config/usb_gadget/g1/UDC 2>/dev/null
    echo "nudge: bound UDC=$ctl (was empty)"
else
    echo "nudge: leave UDC alone (udc=$udc state=$state)"
fi

# Restart adbd only if ffs reports not ready / adbd dead.
if [ "$(getprop init.svc.adbd)" != "running" ]; then
    start adbd
    echo "nudge: started adbd"
fi

getprop sys.usb.state
cat /config/usb_gadget/g1/UDC 2>/dev/null
cat /sys/class/android_usb/android0/state 2>/dev/null
exit 0
