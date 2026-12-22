#!/vendor/bin/sh
# Boot autostart leaves emdlogger writing under /data/debuglogger once
# shared storage is ready. CellularPro then sends set_storage_path,/data,
# the current muxz.tmp disappears, and live signaling fails with
# LOGFILE_NOTEXIST. Park the logger idle after boot so CellularPro / NSG
# can start a fresh session. DebugLoggerUI can still start logging later.
unset LD_PRELOAD
export LD_PRELOAD=

log() {
    echo "oceanm_mdlog_boot: $*" > /dev/kmsg
}

# boot_completed can race emdlogger autostart / storage move.
sleep 5

mkdir -p /data/mdlog
# 4-byte little-endian autostart: 0 = do not start logging on logger launch.
printf '\x00\x00\x00\x00' > /data/mdlog/mdlog1_config
chown shell:log /data/mdlog/mdlog1_config
chmod 0660 /data/mdlog/mdlog1_config

setprop ctl.stop emdlogger
i=0
while [ "$i" -lt 10 ]; do
    [ "$(getprop init.svc.emdlogger)" = "stopped" ] && break
    i=$((i + 1))
    sleep 1
done

# Keep autostart cleared in case the old logger wrote it back while stopping.
printf '\x00\x00\x00\x00' > /data/mdlog/mdlog1_config
chown shell:log /data/mdlog/mdlog1_config
chmod 0660 /data/mdlog/mdlog1_config

setprop ctl.start emdlogger
log "parked idle, running=$(getprop vendor.mdlogger.Running) svc=$(getprop init.svc.emdlogger)"
