#!/vendor/bin/sh
# Seed peak refresh from panel capability. Lock min==peak so SF never does a
# 60↔90 modeset mid-UI (this panel is not seamless — transition jank).
# Also: MATCH_CONTENT=NONE, raise GED fps caps, migrate device name once.
unset LD_PRELOAD
export LD_PRELOAD=

wait_settings() {
    i=0
    while [ "$i" -lt 30 ]; do
        # cmd returns "null" before provider is up; also fails closed on binder.
        v="$(/system/bin/cmd settings get system peak_refresh_rate 2>/dev/null)"
        case "$v" in
            null|"") ;;
            *) return 0 ;;
        esac
        # Provider up but key unset still returns null — probe a known key.
        boot="$(/system/bin/cmd settings get global boot_count 2>/dev/null)"
        case "$boot" in
            null|"") ;;
            *) return 0 ;;
        esac
        i=$((i + 1))
        sleep 1
    done
    return 1
}

scence="$(cat /sys/class/graphics/fb0/lcd_fps_scence 2>/dev/null)"
model="$(cat /sys/class/graphics/fb0/lcd_model 2>/dev/null)"
log -t oceanm_rr "lcd_model=${model} lcd_fps_scence=${scence}"

peak=60
case "$scence" in
    *support_fps_list:*90*|*,90*|*:90*)
        peak=90
        ;;
esac

if ! wait_settings; then
    log -t oceanm_rr "settings provider not ready; exit"
    exit 1
fi

cur="$(/system/bin/cmd settings get system peak_refresh_rate 2>/dev/null)"
# Binder failures look like "cmd: Failure…" — treat as unset, never as "user picked 60".
case "$cur" in
    null|""|0|0.0|*"Failure"*|*"failed"*|*"Failed"*)
        /system/bin/cmd settings put system peak_refresh_rate "$peak"
        log -t oceanm_rr "seeded peak=${peak} (was '${cur}')"
        ;;
    90|90.0)
        if [ "$peak" -lt 90 ]; then
            /system/bin/cmd settings put system peak_refresh_rate 60
            peak=60
            log -t oceanm_rr "clamped peak 90→60 (panel)"
        else
            peak=90
            log -t oceanm_rr "keep peak_refresh_rate=${cur} (lock_min_to=${peak})"
        fi
        ;;
    60|60.0|60.000004)
        peak=60
        log -t oceanm_rr "keep peak_refresh_rate=${cur} (lock_min_to=${peak})"
        ;;
    *)
        # Unknown value: re-seed to panel peak rather than forcing 60.
        /system/bin/cmd settings put system peak_refresh_rate "$peak"
        log -t oceanm_rr "re-seeded peak=${peak} (was '${cur}')"
        ;;
esac

# Always lock min to the effective peak. Hiding the Settings min switch is not
# enough — leftover min=0 still lets DisplayModeDirector vote physical [0,peak].
min_cur="$(/system/bin/cmd settings get system min_refresh_rate 2>/dev/null)"
case "$min_cur" in
    "$peak"|"${peak}.0")
        log -t oceanm_rr "min_refresh_rate already ${min_cur}"
        ;;
    *)
        /system/bin/cmd settings put system min_refresh_rate "$peak"
        log -t oceanm_rr "lock min_refresh_rate=${peak} (was ${min_cur})"
        ;;
esac

# SWITCHING_TYPE_NONE — no mid-gesture physical modeset (secure setting).
mc="$(/system/bin/cmd settings get secure match_content_frame_rate 2>/dev/null)"
case "$mc" in
    0) log -t oceanm_rr "match_content_frame_rate already 0" ;;
    *)
        /system/bin/cmd settings put secure match_content_frame_rate 0
        log -t oceanm_rr "set match_content_frame_rate=0 (was ${mc})"
        ;;
esac

# GED / FPSGO often boot with fps_upper_bound=60; raise to peak so KPI/HWC
# do not fight SF when locked at 90.
if [ -w /sys/module/ged/parameters/gx_dfps ]; then
    echo "$peak" > /sys/module/ged/parameters/gx_dfps 2>/dev/null
fi
if [ -w /sys/kernel/debug/ged/hal/fps_upper_bound ]; then
    echo "$peak" > /sys/kernel/debug/ged/hal/fps_upper_bound 2>/dev/null
fi
log -t oceanm_rr "ged gx_dfps=$(cat /sys/module/ged/parameters/gx_dfps 2>/dev/null) fps_upper_bound=$(cat /sys/kernel/debug/ged/hal/fps_upper_bound 2>/dev/null)"

# Device name: SettingsProvider overlay sets TDTech M40 on fresh userdata;
# migrate existing installs that still show the MODEL as the name.
if [ "$(getprop persist.vendor.oceanm.devname_v1)" != "1" ]; then
    dname="$(/system/bin/cmd settings get global device_name 2>/dev/null)"
    case "$dname" in
        null|""|TDT-MA01)
            /system/bin/cmd settings put global device_name "TDTech M40"
            log -t oceanm_rr "seeded device_name=TDTech M40 (was ${dname})"
            ;;
        *)
            log -t oceanm_rr "keep device_name=${dname}"
            ;;
    esac
    setprop persist.vendor.oceanm.devname_v1 1
fi

exit 0
