# generic-ims after AP IMS PDN probe

OceanM Gen97 never emits `+EIMSPDN:"notify"`. Community MTK ImsService waits for that notify before requesting the IMS PDN, so MMTEL stays unregistered.

A 2026-12-14 phone0 probe requested `NET_CAPABILITY_IMS` without the modem notify. Telephony allowed the request, RIL sent `AT+EAPNACT=1,"ims","ims",0`, and `ccmni0` came up with IPv6 and P-CSCF. The probe then released the request and the IMS PDN was torn down. Default data stayed up.

The device tree inherits `hardware/lineage/generic-ims`. The 2026-12-14 15:32 image installed ImsStack, but two overlay facts kept the live IMS path on MTK:

- Product overlays apply after vendor overlays. `TelephonyOverlayIms` is vendor, priority 500. Product `mtk-ims-telephony`, priority 97, is applied later and live lookup of `config_ims_mmtel_package` still returns `com.mediatek.ims`. `com.android.phone` binds `com.mediatek.ims/.MtkDynamicImsService`.
- `CarrierSettings` declares `required: CarrierSettingsOverlay`, so filtering that overlay out of `PRODUCT_PACKAGES` does not keep it off the image. Live `platform_carrier_config_package` is `com.android.carriersettings`. Mainland CMCC has no matching protobuf. phone0 `carrier_volte_available_bool` and `carrier_volte_provisioned_bool` are false, and the IMS APN has never been set up. phone1 VoLTE available is true and provisioned is false.

`TelephonyResOverlayOceanM` is a product overlay with priority 600. It sets `config_ims_mmtel_package` to `com.android.imsstack` and `platform_carrier_config_package` back to `com.android.carrierconfig`, so `vendor.xml` VoLTE flags can be the live carrier config. CarrierConfig source `versionCode` is 2; the flashed image still reports versionCode 1.

On the 15:32 image, ImsStack still requested IMS+MMTEL for subId 2. The 19:42:02 retry sent `AT+EAPNACT=1,"ims","ims",0` on slot 1. The modem answered `+CME ERROR: 5874`. RIL kept fail cause 5874 and reported setup status 65535, which Telephony records as `ERROR_UNSPECIFIED(0xffff)`. Both phones report `mImsRegistered=false`. IMS is not registered. The next brunch must keep overlay upper empty before flash.

The 23:19 image binds ImsStack for MMTEL. Carrier config on both slots reports VoLTE available and provisioned. After card 2 returns to LTE, ImsStack clears cellular block reasons and marks the registration transaction ready. Both slots still send `AT+EAPNACT=1,"ims","ims",0`, and the modem still answers `+CME ERROR: 5874`. ImsStack logs `HandleDataConnectionFailed`. Default data stays on ccmni1. Phone dumps still report `mImsRegistered=false`. The 07:07 boot repeated that IMS PDN failure through 07:09:16. Do not treat LTE registration as IMS registration. CME 5874 is recorded as the modem reject code only.

## 2026-12-15: ImsStack never emits EIMSCFG

On the current image both SIMs are LTE IN_SERVICE and ImsStack is bound for MMTEL, but radio log shows repeated `AT+EAPNACT=1,"ims","ims",0` → `+CME ERROR: 5874` and **zero** `AT+EIMSCFG`. Community MTK ImsService used to call `setImsCfgFeatureValue`; with `force_imscfg_islast=1` that path produced `AT+EIMSCFG=1,1,0,0,1,1` and modem OK. ImsStack requests the IMS PDN itself but never hits that HIDL API, so the modem never gets EIMSCFG under the generic-ims bind.

`mtkradioex_bridge` now, when `persist.vendor.radio.oceanm.boot_imscfg=1` (default), pushes the same feature values (VoLTE/ViLTE/UT on, VoWiFi/ViWiFi off, last write `isLast=1`) to Huawei `imsSlot`. Scheduling is from `main()` after `imsSlot1/2` registration (and again on `setResponseFunctionsIms` / first connect); `sendBootImscfg` calls `getHwRemote()` itself so it does not depend on an MTK ImsService client. That is still `setImsCfgFeatureValue`, not synthesized `setImscfg` / `setImsEnable`. Keep `mirror_volte_atci` / `mirror_ims_enable` at 0.

## 2026-12-15 flash verify (do not treat as VoLTE OK)

- Cold boot: radio buffer had **zero** `EIMSCFG`; slot1 `EAPNACT` still `5874`.
- After `ctl.restart mtkradioex_bridge`: both slots `AT+EIMSCFG=1,1,0,0,1,1` → modem **OK**; slot1 `EAPNACT` **still** `5874`. So EIMSCFG alone does not clear 5874.
- Slot0 (CMCC): ImsStack `registered` + real IMS PDN (`ccmni0`, P-CSCF, IMS+MMTEL) can come up **without** logged EIMSCFG. Outgoing call still fails: telephony shows `ImsReasonInfo 145 CODE_LOCAL_CALL_RESOURCE_RESERVATION_FAILED`; Telecom `defaultVoiceSubId=-1` / `outgoingPhoneAccountForTelScheme: none`. **SIP registered ≠ can place calls.**
- Do not invent CME 5874 semantics; do not claim VoLTE usable from ImsStack `registered` alone.
