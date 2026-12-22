# VoLTE MO: skip QoS precondition / allow default bearer

## Symptom

CMCC (slot0) ImsStack can SIP-register and bring up IMS PDN (`ccmni0` + P-CSCF), but MO calls fail after ~8–11s with:

`ImsReasonInfo :: {145 : CODE_LOCAL_CALL_RESOURCE_RESERVATION_FAILED}`

Telecom CallTC shows dialing + brief HD, then disconnect. LTE-only device has no CSFB.

## Cause

ImsStack waits for an audio dedicated bearer (QCI=1) while

- `imsvoice.voice_qos_precondition_supported_bool=true`
- `imsvoice.dedicated_bearer_wait_timer_millis_int=8000`
- `imsvoice.voice_on_default_bearer_supported_bool=false`

On OceanM the modem/path never delivers that dedicated bearer in time. `OutgoingState::QosReserveFailed(RELEASE)` maps to code 145.

Separately, Telecom often had `defaultVoiceSubId=-1` / `outgoingPhoneAccountForTelScheme: none`, so dialer needed account selection (~3–4s). Setting the user-selected outgoing PhoneAccount (CMCC) restores `defaultVoiceSubId=1`. Persist `settings multi_sim_voice_call=1` so the next boot loads it into `SubscriptionManagerService`.

## Fix

`packages/apps/CarrierConfig/res/xml/vendor.xml` (and `versionCode` 3):

- `imsvoice.voice_qos_precondition_supported_bool=false`
- `imsvoice.voice_on_default_bearer_supported_bool=true`
- `imsvoice.dedicated_bearer_wait_timer_millis_int=0`

## Live verify (2026-12-15, before brunch)

Hot `cmd phone cc set-value -p` on both slots, restart `com.android.imsstack`, dial 10086:

- CallTC@3: `SET_DIALING` → `SET_ACTIVE` → local hangup `501 CODE_USER_TERMINATED` (no 145).
- ImsStackN: `IsPreconditionSupported not supported`.

CT slot1 IMS PDN still `EAPNACT` → CME 5874; out of scope for this patch.

Do not invent CME 5874 meaning. Do not treat SIP `registered` alone as call-ready without an ACTIVE call.
