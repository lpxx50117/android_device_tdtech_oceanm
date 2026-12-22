#!/vendor/bin/sh
# Retarget default data sub if it points at a removed SIM (no slot).
# Bringup bug: user_preferred_data_sub stuck on absent subId → no LTE data.

export PATH=/system/bin:/system/xbin:/vendor/bin

isub_int() {
  # $1 = txn, optional $2 = i32 arg → print signed decimal (ffffffff → -1)
  if [ -n "$2" ]; then
    out=$(service call isub "$1" i32 "$2" 2>/dev/null)
  else
    out=$(service call isub "$1" 2>/dev/null)
  fi
  # Second 32-bit word of Parcel payload
  w=$(printf '%s\n' "$out" | tr -d '\r' | tr '\n' ' ' | \
      sed -n 's/.*Parcel([ ]*\([0-9a-fA-F][0-9a-fA-F]*\)[ ]*\([0-9a-fA-F][0-9a-fA-F]*\).*/\2/p')
  case "$w" in
    "" ) echo -1 ;;
    ffffffff|FFFFFFFF) echo -1 ;;
    *) printf '%d\n' "0x$w" 2>/dev/null || echo -1 ;;
  esac
}

# Wait for telephony binder
i=0
while [ "$i" -lt 30 ]; do
  cur=$(isub_int 30)
  if [ "$cur" != "-1" ] || service list 2>/dev/null | grep -q '^isub'; then
    break
  fi
  sleep 2
  i=$((i + 1))
done

cur=$(isub_int 30)
s0=$(isub_int 26 0)
[ "$s0" -ge 1 ] 2>/dev/null || exit 0

need=0
if [ "$cur" -lt 1 ] 2>/dev/null; then
  need=1
else
  cslot=$(isub_int 25 "$cur")
  if [ "$cslot" -lt 0 ] 2>/dev/null; then
    need=1
  fi
fi

if [ "$need" = 1 ]; then
  log -t oceanm_data_sub "default data $cur (inactive) -> slot0 sub $s0"
  service call isub 31 i32 "$s0" >/dev/null 2>&1
  settings put global multi_sim_data_call "$s0" 2>/dev/null
  settings put global user_preferred_data_sub "$s0" 2>/dev/null
fi

exit 0
