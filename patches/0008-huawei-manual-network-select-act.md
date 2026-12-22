# Huawei manual network select needs PLMN,AcT

## Symptom

Settings can scan networks on card 2, including China Telecom `46011` with LTE. Selecting that network fails immediately with RIL `GENERIC_FAILURE`. The Huawei handler `RequestSetNetworkSelectionManualHw` returns before any `AT+COPS` / `AT+EOPS` select command.

## Cause

Live `android.hardware.radio` is HIDL `@1.4`. `RadioNetworkProxy.setNetworkSelectionModeManual` therefore calls `IRadio.setNetworkSelectionModeManual(serial, operatorNumeric)` and drops `ran`. AOSP `ril_service` forwards that string unchanged.

Huawei `libmtk-ril` parses the payload with two `at_tok_nextstr` calls. The first token must be a 5–6 digit PLMN. If the second token is missing, the handler logs and returns error 2. A one-digit second token becomes `AT+COPS=1, 2, "<plmn>", <act>`. Any other second token becomes `AT+COPS=1, 2, "<plmn>"`.

The failed select of China Telecom LTE was `operatorNumeric = 46011, ran = 3`. Android `ran = 3` is EUTRAN. The COPS AcT for EUTRAN is `7`, which matches the scan record AcT.

## Fix

This is a framework change in `frameworks/opt/telephony`, outside `device/`.

When the radio HAL is older than 1.5 and `ro.telephony.oceanm.huawei_manual_select=1`, `RadioNetworkProxy` appends the Huawei AcT before the `@1.4` call:

- GERAN → `PLMN,0`
- UTRAN → `PLMN,2`
- EUTRAN → `PLMN,7`
- any other RAT → `PLMN,x`, so the Huawei parser still sees two tokens and omits AcT

OceanM sets the property in `device/tdtech/oceanm/system.prop`. Other devices keep the bare PLMN.

## Verify

After the framework jar and the property are on the device, manual select of `46011` with EUTRAN must log the rewritten payload and `AT+COPS=1, 2, "46011", 7`. Card 2 service is restored only when phone1 reports LTE in service. Do not treat a successful COPS response alone as IMS registration.
