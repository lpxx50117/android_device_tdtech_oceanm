# Restore manual-select RAN and send ERAT before the lock screen

## Symptom

The 21:26 image can manually select China Telecom `46011` on card 2. After the next reboot, card 2 stays out of service until that network is selected again. The boot RAT nudge also happens only after the lock screen is already showing.

## Cause

Settings persists the selected PLMN with `persistSelection=true`. On the next boot, `Phone.restoreSavedNetworkSelection()` rebuilds `OperatorInfo` from the PLMN and name only. `OperatorInfo.getRan()` is then `UNKNOWN`.

`RadioNetworkProxy` maps `UNKNOWN` to the Huawei second token `x`. The Huawei parser accepts that token and sends `AT+COPS=1, 2, "46011"` without an AcT. The successful manual select used EUTRAN, which becomes `AT+COPS=1, 2, "46011", 7`.

`oceanm_erat.sh` waited for `sys.boot_completed`. On this boot the lock screen was already up at 21:39:11, `BOOT_COMPLETED` was broadcast at 21:39:18, and the script wrote the AT port at 21:39:19.

## Fix

`Phone` now saves and restores the selected RAN. An older saved selection with no RAN still restores as `UNKNOWN`.

On OceanM, `RadioNetworkProxy` maps that `UNKNOWN` RAN to Huawei AcT `7`, so the restored LTE selection sends COPS with AcT.

`oceanm_erat.sh` now waits for a loaded SIM and `/dev/radio/pttynwcmd`. It still sends only `AT+ERAT=4`, and it still does not key off `md1.status=ready`. If any slot is already NR, skip ERAT=4 so 5G SA is not dropped (see 0017).

These telephony changes are in `frameworks/opt/telephony`, outside `device/`.

## Verify

After the framework jar and the erat script are on the device, reboot once. Card 2 should return to China Telecom LTE without opening network selection. The erat AT-port write should happen before `BOOT_COMPLETED`. Do not treat cellular registration as IMS registration.
