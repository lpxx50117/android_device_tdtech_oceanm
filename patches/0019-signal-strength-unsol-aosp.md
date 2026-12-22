# 0019 — 信号强度不随位置/时间刷新

日期：2026-12-19。数据卡保持移动主卡（slot0），不切电信副卡。

## 现网

- 0018 之后卡 1 SA 能显示有效 `ssRsrp`，但数值停在某次采样（例如 `-68 dBm`），走动后状态栏/设置页不跟着变。卡 2 LTE 同样冻住。
- MTK RIL 仍周期性处理 `+ECSQ`：`handleSignalStrength` 里 slot0 `ssRsrp`、slot1 `lte_rsrp` 都在变。
- 框架 `dumpsys telephony.registry` 只在 solicited `GET_SIGNAL_STRENGTH` 之后更新。A17 `SignalStrengthController` 平时不 poll，只吃 unsol。
- radio log：`+ECSQ` → `handleSignalStrength` → unsol **3106**（不是 AOSP **1009**）。`HandleSignalStrengthUnsol` 只做华为 ENDC 缓存。fusion 把 3106 交给 `currentHwSignalStrength_2_1`，AOSP 没有 HwRadio indication 客户端，回落到 `mtkRadioEx` 后同样 `mRadioIndication == NULL`。
- 开机或进设置页会 poll，fusion 走 1009 → `currentSignalStrengthInd` → HIDL `currentSignalStrength_1_4`，所以能看到一次有效值，随后不再刷新。

## 根因

华为融合 RIL 把实时信号 unsol 改成 3106，给 EMUI HwRadio 用。LOS 只注册了 AOSP `IRadio` 1.4，3106 到不了框架。1009 仍映射到 `radio::currentSignalStrengthInd`，payload 同为 `0x6c` 字节 `RIL_SignalStrength`。

`HandleSignalStrengthUnsol signal error return false` 仍是 ENDC 旁路，不是这次冻住的原因。0018 的 HIDL 正值补丁继续保留。

## 修复

`vendor/.../librilfusion.so`：`currentHwSignalStrength_2_1` 入口 `0xd8874` 改为尾跳 `radio::currentSignalStrengthInd`（`0xa7b24`）。3106 与 1009 走同一条 AOSP HIDL 1.4 indication。华为 comm RIL 仍先收 3106 做 ENDC。

原稿（已含 0018 正值补丁）`blob-patches/librilfusion.so.pre-aosp-signal-unsol`，md5 `93a14a861d2b1acfc6512810ec671a9b`。本补丁后 md5 `62c9dbac9d1788c5347817c2944f18bd`。不改 raf / EDSDA / E5GOPT。动 `librilfusion` 后 reboot。

## 热验证（移动主卡仍为数据卡）

- overlay 加载 md5 `62c9dbac9d1788c5347817c2944f18bd` 后 reboot。未切副卡、未 live 打 E5GOPT。当前 `20261219` 镜像已固化，卡 1 驻留 `NR_SA`，信号随位置刷新已人工确认。
- `+ECSQ` 仍上报 unsol 3106。`dumpsys telephony.registry` 不再冻住：
  - PHONE0 LTE `rsrp`：`-94` → `-93` → `-92`，与随后 `handleSignalStrength` `lte_rsrp: 92` 对齐。
  - PHONE1 LTE `rsrp`：`-94` → `-96`，与 `lte_rsrp: 96` 对齐。
- 同一 3106 → AOSP indication 路径覆盖 SA NR；0018 正值转换仍在本 so 内。

## 未做

- VoNR / SA 语音。
- SA 下 solicited `GET_SIGNAL_STRENGTH` 仍可能全 UNAVAILABLE；刷新依赖 unsol。
- ServiceState `cellIdentity=null` / NR 小区 `mRegistered=NO` 另查。
