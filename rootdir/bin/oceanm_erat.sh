#!/vendor/bin/sh
# Force LTE-capable RAT as soon as a SIM is loaded and the AT port exists.
# Regions without GSM never camp 2G. Only AT+ERAT=4 (no EDSDA/raf).
# Do not wait for sys.boot_completed: that flag rises after the lock screen.
# Never tie this AT to md1.status=ready.
# Do not send ERAT=4 while any slot is already NR: that drops 5G SA to LTE
# before the data profile is ready. NR_* also matches the skip case below.
unset LD_PRELOAD
export LD_PRELOAD=

extra=${1:-0}

sim_loaded() {
    case "$(getprop gsm.sim.state)" in
        *LOADED*) return 0 ;;
        *) return 1 ;;
    esac
}

i=0
while ! sim_loaded; do
    i=$((i + 1))
    [ "$i" -gt 90 ] && { log -t oceanm_erat "timeout sim loaded"; exit 1; }
    sleep 1
done

ERAT_DEV=/dev/radio/pttynwcmd
i=0
while [ ! -e "$ERAT_DEV" ]; do
    i=$((i + 1))
    [ "$i" -gt 45 ] && { log -t oceanm_erat "timeout $ERAT_DEV"; exit 1; }
    sleep 1
done

# gsm.network.type is comma-separated per slot (e.g. LTE,EDGE). Only skip when
# *every* active slot is already LTE/NR — otherwise SIM2 stuck on EDGE never
# gets a nudge. Still only AT+ERAT=4 (no EDSDA/raf writes here).
nt=$(getprop gsm.network.type)
need_erat=0
saw_nr=0
OLD_IFS=$IFS
IFS=,
for part in $nt; do
    case "$part" in
        NR*) saw_nr=1 ;;
    esac
    case "$part" in
        ""|LTE*|NR*|IWLAN*) ;;
        *) need_erat=1 ;;
    esac
done
IFS=$OLD_IFS

if [ "$saw_nr" = "1" ]; then
    log -t oceanm_erat "skip: NR already camped ($nt)"
    exit 0
fi

if [ "$need_erat" = "0" ] && [ -n "$nt" ]; then
    log -t oceanm_erat "skip: all slots LTE/NR ($nt)"
    exit 0
fi

[ "$extra" -gt 0 ] 2>/dev/null && sleep "$extra"

printf 'AT+ERAT=4\r' > "$ERAT_DEV" 2>/dev/null
log -t oceanm_erat "AT+ERAT=4 sent (was nt=$nt sim=$(getprop gsm.sim.state))"

# Retry once if any slot still not LTE/NR (modem ignored first AT).
sleep 5
nt2=$(getprop gsm.network.type)
need_erat=0
saw_nr=0
IFS=,
for part in $nt2; do
    case "$part" in
        NR*) saw_nr=1 ;;
    esac
    case "$part" in
        ""|LTE*|NR*|IWLAN*) ;;
        *) need_erat=1 ;;
    esac
done
IFS=$OLD_IFS
[ "$saw_nr" = "1" ] && exit 0
[ "$need_erat" = "0" ] && exit 0
printf 'AT+ERAT=4\r' > "$ERAT_DEV" 2>/dev/null
log -t oceanm_erat "AT+ERAT=4 retry (now nt=$nt2)"
exit 0
