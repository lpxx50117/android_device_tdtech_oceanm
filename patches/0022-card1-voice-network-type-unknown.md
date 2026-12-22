# 0022 — 卡 1「移动语音网络类型」显示未知

日期：2026-12-19。现场仍是 `24.0-20261219` VoNR 固化包。默认数据保持移动主卡。不拨测。

## 现网

- 卡 1 subId=3 / `46002`：`gsm.network.type=NR_SA,LTE`，数据 `getRilDataRadioTechnology=20(NR_SA)`，整体语音 `mVoiceRegState=IN_SERVICE`。
- 设置页「移动语音网络类型」读 `TelephonyManager.getVoiceNetworkType()` → `ServiceState.getVoiceNetworkType()` → **CS WWAN** `accessNetworkTechnology`。
- 卡 1 CS：`NOT_REG_OR_SEARCHING`，`getRilVoiceRadioTechnology=0(Unknown)`。RIL `+EREG` slot0 `stat=0`；20:13:54 曾带 `reject_cause=18`。PS `+EGREG` 仍多为 NR SA。
- 开机 19:31:58 卡 1 CS 曾 `REG_HOME` / `NR_SA`，当时语音类型应为 5G。20:04 起 registry 已是 Unknown。卡 2 CS 仍 `HOME` LTE，该字段显示 4G。

## 根因

显示层按 AOSP 只取 CS RAT。卡 1 在 VoNR 场景下 CS 掉注册后 CS RAT 为 UNKNOWN；IMS 仍把整体语音维持在 `IN_SERVICE`，所以页面不会显示「无服务」，只会把语音网络类型留空，界面呈现「未知」。

CS 掉注册的触发点本 boot 的 radio 缓冲已滚掉，尚未单独恢复 CS。未打危险 AT。

## 修复

用户 2026-12-19 刷 20:51 包后确认卡 1 状态显示正常。

树外：`packages/apps/Settings/.../SimStatusDialogController.java`。当语音 RAT 为 UNKNOWN 且该卡语音 `IN_SERVICE` 时，回退到当前驻留蜂窝 RAT（`TelephonyDisplayInfo` / `getDataNetworkType()`），再走既有 4G/5G 品牌文案。IWLAN 不作为语音类型。

未验证前不要写入 `custom_patches/`。须 brunch 整包，不能热推 Settings。

## 验证（用户 brunch 刷机后）

1. 卡 1 数据仍为 5G/NR SA 时，「移动语音网络类型」显示 5G。
2. 卡 2 仍为 4G。
3. 卡 1 SA / VoNR 保持。拨测由人工做。
