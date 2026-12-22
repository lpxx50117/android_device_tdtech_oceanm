#!/vendor/bin/sh
# Temporary stand-in until wlan_assistant is in the image: push WIFI NVRAM
# into /dev/wmtWifi so g_NvramFsm reaches READY (CoAnt / scan).
WIFI_NVRAM=/mnt/vendor/nvdata/APCFG/APRDEB/WIFI
PAYLOAD=/data/vendor/wifi/oceanm_nvram_payload
WMT=/dev/wmtWifi

i=0
while [ ! -c "$WMT" ]; do
  i=$((i + 1))
  [ "$i" -gt 100 ] && exit 1
  sleep 0.1
done

i=0
while [ ! -r "$WIFI_NVRAM" ]; do
  i=$((i + 1))
  [ "$i" -gt 100 ] && exit 1
  sleep 0.2
done

# Build atomic payload: WR-BUF:NVRAM + first 6144 bytes
{
  printf 'WR-BUF:NVRAM'
  dd if="$WIFI_NVRAM" bs=6144 count=1 status=none
} > "$PAYLOAD" 2>/dev/null

# Prefer one-shot dd (avoids pipe split); fall back to cat
dd if="$PAYLOAD" of="$WMT" bs=65536 count=1 status=none 2>/dev/null \
  || cat "$PAYLOAD" > "$WMT"

setprop vendor.mtk.nvram.ready 1
exit 0
