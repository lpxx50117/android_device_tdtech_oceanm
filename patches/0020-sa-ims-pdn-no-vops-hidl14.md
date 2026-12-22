# 0020 — 5G SA 上 IMS PDN 被 VOPS_NOT_SUPPORTED 拆掉

日期：2026-12-19。数据卡保持移动主卡（slot0 / subId=3），不切副卡。

## 现网

- `gsm.network.type=NR_SA,LTE`，卡 1 驻留 NR_SA，数据 `ccmni0` 通。
- `clamp_vonr=1`，`vonr_enabled_bool=false`。LTE 窗口里 IMS PDN 能连上并注册；一切到 NR_SA，IMS PDN `LOST_CONNECTION`，随后长时间不再拉起。
- `dumpsys telephony.registry` PHONE0 PS：`LteVopsSupportInfo : mVopsSupport = 1`（`LTE_STATUS_NOT_AVAILABLE`）。`isVopsSupported()` 只在值为 2 时为真。
- `DNC-0`：IMS MMTEL 请求 `Data disallowed reasons: VOPS_NOT_SUPPORTED`，`network type=NR`。
- RILJ：`DATA_REGISTRATION_STATE { .rat = 20, .vopsInfo = {.noinit = {}} }`。
- 同时间 `RILC: sendVopsIndication - vops = 1`。ImsStack 因 `ignore_vops_for_volte_enable` 默认 true，仍会要 IMS，但承载被框架拦住。

## 根因

本机 `android.hardware.radio@1.4::IRadio`。HIDL 1.4 `DataRegStateResult.vopsInfo` 只有 LTE 字段，没有 NR VoPS。`CellularNetworkService` 在 RAT 不是 EUTRAN 时把 VoPS 写成 `LTE_STATUS_NOT_AVAILABLE`。`DataNetworkController` 把「不可用」当成不支持 VoPS，拒绝并拆除 IMS PDN。

所以卡 1 在 SA 上的语音能力会掉：IMS 只能在短暂回落 LTE 时注册。

## 修复

`packages/apps/CarrierConfig/res/xml/vendor.xml`，`versionCode` 10：

- `ims.ims_pdn_enabled_in_no_vops_support_int_array` = `[0]`（HOME）
- `ims.keep_pdn_up_in_no_vops_bool` = true
- SMS / 紧急 IMS RAT 补上 NGRAN（6）

设备补丁：`patches/0204-carrierconfig-vendor-xml-versioncode.patch`。

热验证（未 brunch）：`cmd phone cc set-value -s 0 ims.ims_pdn_enabled_in_no_vops_support_int_array 0` 后，卡 1 仍 NR_SA，`ccmni1` IMS 连上，ImsStack Slot0 `registered, network=NR`，超过 25s 未掉。

拨测（clamp 仍为 1）：1008611 接通。18:27:23 在 NR 上发 INVITE 并收到 100 Trying，18:27:25 RAT `NR→LTE`，ImsStack 记 `OnRatChanged EPS-FB`。挂断后回到 SA。HIDL 1.4 的 `triggerEpsFallback` 要求 HAL 2.0，这次是网络/modem 侧回落，通话走 VoLTE。自动回退 VoLTE 已可用。

## VoNR

源码解钳：`clamp_vonr=0`、`mtk.vonr.enable=1`、CarrierConfig `vonr_* = true`、`boot_imscfg` 在未钳时下发 feature 6。历史上 `EIMSCFG=3` 会挡 LTE `+EIMSPDN:"notify"`，解钳后须盯 IMS。

热验证：live `clamp_vonr=0` + VoNR 开关后重启。18:33:19 在 NR 上 INVITE 1008611，18:33:20 媒体 ACTIVE，通话期间卡 1 一直 `NR_SA`，无 `OnRatChanged` / EPS-FB。用户确认通话中状态栏保持 5G/SA。挂断后仍 NR_SA，IMS 仍注册在 NR。

brunch 固化：`24.0-20261219-UNOFFICIAL-oceanm`（`ro.build.date=Sat Dec 19 18:40:03 CST 2026`）。开机后 `gsm.network.type=NR_SA,LTE`，`clamp_vonr=0`，卡 1 ImsStack `registered, network=NR`，`ccmni0` 数据 + `ccmni2` IMS。用户人工拨测确认 VoNR 可用。

机上 `CarrierConfig.apk` 仍报 `versionCode=8`，APK 内 `vendor.xml` 已含 vonr / no-vops / keep_pdn 键。卡 1 的 vonr 与 no-vops 仍有 18:31 persist override；源码 `versionCode` 已到 10，下次 brunch 后应变为 10 并丢掉旧缓存。

## 未做

- HIDL 升到 1.5+ 才能从注册状态带上真正的 NR VoPS；本次不升 HAL。
- 视频通话待做。
