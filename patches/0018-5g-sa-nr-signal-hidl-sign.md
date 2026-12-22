# 0018 — 5G SA：卡 1 信号 0 dBm / 99 asu

日期：2026-12-19。数据卡保持移动主卡（slot0），不切电信副卡。

## 现网

- slot0 `NR_SA`，NGRAN 数据通。卡 2 LTE 信号正常。
- 设置页卡 1 信号 `0 dBm 99 asu`，状态栏空格。
- `dumpsys telephony.registry` PHONE0：`primary=CellSignalStrengthNr`，`ssRsrp=UNAVAILABLE`，`level=0`。
- MTK RIL unsol：`handleSignalStrength` slot0 `ssRsrp: 101~105, ssRsrq: 10~12, ssSinr: -4~-6`（HAL 正值，与 LTE rsrp 同一套约定）。
- `GET_CELL_INFO_LIST` 的 NR `ssRsrp` 已是负 dBm，说明 CellInfo 路径有 flip；Serving `SignalStrength` 没有可用的 ssRsrp。
- HIDL `@1.4::NrSignalStrength` 要求 ssRsrp/ssRsrq **乘以 -1 后的正值**。AOSP `RILUtils.convertHalNrSignalStrength` 再 `CellSignalStrengthNr.flip` 成负 dBm；ssRsrp 合法区间 `[-156,-31]`，正值会被打成 UNAVAILABLE，asu 落成 99。

## 根因

`librilfusion.so` `convertRilSignalStrengthToHal_1_4` 把 NR 的 ssRsrp/ssRsrq/csiRsrp/csiRsrq **先取负** 再交给 HIDL。LTE 字段原样上送正值，所以卡 2 / LTE 正常。

链路：RIL `105` → fusion `-105` → RILJ flip `105` → 超出 ssRsrp 区间 → UNAVAILABLE。ssRsrq 合法区间含正值，所以 dumpsys 仍能看到正的 ssRsrq/ssSinr，主信号仍按无效 ssRsrp 显示空格。

`HandleSignalStrengthUnsol signal error return false` 是华为 `libhwcommril` 读全局 NR 缓存做 ENDC 恢复，不转发框架信号，不是这次空格的原因。

## 修复

`vendor/.../librilfusion.so` `convertRilSignalStrengthToHal_1_4`：

| VA | 原指令 | 新指令 | 字段 |
|----|--------|--------|------|
| `0x8be84` | `negs w9,w10` (`e9030a6b`) | `mov w9,w10` (`e9030a2a`) | ssRsrp |
| `0x8be9c` | `negs w8,w9` (`e803096b`) | `mov w8,w9` (`e803092a`) | ssRsrq |
| `0x8bec4` | `negs w9,w10` | `mov w9,w10` | csiRsrp |
| `0x8bedc` | `negs w8,w9` | `mov w8,w9` | csiRsrq |

原稿 `blob-patches/librilfusion.so.pre-nr-ss-hidl-positive`。补丁后 md5 `93a14a861d2b1acfc6512810ec671a9b`。不改 raf / EDSDA / E5GOPT。动 `librilfusion` 后 reboot。

## 热验证（移动主卡仍为数据卡）

- reboot 后 `gsm.network.type=NR_SA,LTE`，PHONE0 `NR_SA`，`ccmni` ping `223.5.5.5` 通。
- PHONE0 Serving：`ssRsrp=-92 ssRsrq=-12 ssSinr=-1 level=4`，`primary=CellSignalStrengthNr`。
- 状态栏双卡信号格非空。Settings 对 UNAVAILABLE 会显示 `0 dBm 99 asu`；有效 ssRsrp 后不再走该分支。
- 卡 2 仍 LTE，`rsrp=-103 level=4`。

## 未做

- VoNR / SA 语音。
- SA 下 `GET_SIGNAL_STRENGTH` 开机首次 poll 仍可能全 UNAVAILABLE；显示依赖随后 unsol。
- 信号不随位置刷新见 0019：实时 `+ECSQ` 走华为 unsol 3106，AOSP 收不到。
- ServiceState `cellIdentity=null` / NR 小区 `mRegistered=NO` 另查。
