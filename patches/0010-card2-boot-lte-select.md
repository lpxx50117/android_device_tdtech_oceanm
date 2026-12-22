# Restore card 2 LTE after boot when automatic selection stops

## Symptom

After the evening packages, card 2 stays out of service on boot. The modem still sees China Telecom `46011` and reports automatic selection, but it is no longer searching. Resending automatic selection sends `AT+EOPS=0` and the modem returns OK, yet card 2 stays emergency-only. A later Huawei manual select of `46011` with EUTRAN can register card 2 on LTE when the modem accepts `AT+COPS=1, 2, "46011", 7`. That select is a recovery step. It is not evidence that boot automatic selection is working.

## Cause

`Phone.setNetworkSelectionModeAutomatic` does not resend when the modem already reports automatic mode. On this device that skip leaves card 2 in the stopped-search state. Forcing the resend was tested on device and did not camp card 2. A phone 1 radio cycle alone also returned card 2 to the same out-of-service state. After that radio cycle, the Huawei manual select succeeded and card 2 registered roaming on LTE.

## Fix

`ServiceStateTracker.pollStateDone` calls `OceanmCard2BootSelect` on phone 1 when `ro.telephony.oceanm.card2_boot_select` is true. The first out-of-service poll schedules recovery after `SETTLE_MS` (now 5s; was 20s). Phone 1 can stop polling after the modem leaves the searching state, so recovery does not wait for another poll. If card 2 is still out of service, the tracker cycles phone 1 radio power (`RADIO_OFF_MS` 2s), waits `AFTER_RADIO_MS` (3s; was 15s), and selects the operator numeric currently reported for that phone with EUTRAN. First select target is ~10s after the initial out-of-service poll. The selection is not persisted.

These telephony changes are in `frameworks/opt/telephony`, outside `device/`.

## Verify

After the framework jar and `ro.telephony.oceanm.card2_boot_select=1` are on the device, reboot once. Card 2 should return to China Telecom LTE without opening network selection. The first live recovery camped card 2 on LTE channel 100 about five minutes after boot, because phone 1 stopped polling after 23:00:28 and the next poll was 23:05:28. Recovery is now scheduled from the first out-of-service poll.

The timer jar was pushed and the phone rebooted at 23:11. Recovery cycled phone 1 radio at 23:12:08 and selected `46011` with EUTRAN at 23:12:26. At 23:12:30 the modem returned `SET_NETWORK_SELECTION_MANUAL` for phone 1. At 23:13:27 both cards were in service on LTE: card 1 China Mobile channel 1300, card 2 China Telecom channel 100. Selection stayed automatic and `network_selection_key2` was null. Do not treat that LTE registration as IMS registration.

The 23:19 brunch includes that recovery. On that image card 2 can camp briefly and then drop. The first recovery still brought card 2 back when the modem accepted the select, but the helper stopped after one select. A failed select, a radio that was still off, an empty PLMN, or a later drop in the same boot was not retried.

The helper now keeps recovering card 2. A failed or skipped select is retried. After several failed selects it cycles phone 1 radio again, up to a bounded cycle count, then keeps selecting while card 2 stays out of service. A later drop rearms recovery. The 07:07 hot-push reboot logged the first recovery cycle at 07:07:22, selected `46011` with EUTRAN at 07:07:40, and recorded card 2 back in service at 07:07:52. At 07:09 card 1 was China Mobile LTE channel 1300 and card 2 was China Telecom LTE in service. That boot accepted the first select, so the retry path was not entered. IMS stayed unregistered.
