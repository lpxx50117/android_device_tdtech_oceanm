# 0016 — 单卡 NSA：ECAPABILITY 失败导致 ENDC 指示被清

日期：2026-12-19。数据卡保持移动主卡（slot0 / subId 3），不切电信副卡借 5G。

## 现网

- `persist.vendor.radio.nrslot` 为 **1-indexed**。`nrslot=1`、`nr_sw_slot=1` 即 SIM1，不是卡 2。
- 基带 `+E5GOPT: 5`（仅 NSA）。`rilj_nr_opt=1`。SA 仍关。
- 移动 slot0 原始 URC：`+EGREG: 1,...,0,2,1,0,0` → `dcnr_restricted=0`，`endc_sib=2`，`endc_available=1`。
- 解析器在 `endc_capability[slot]==0` 时用 `csinc` 把 `dcnr_restricted` 强行写成 1，所以 dump / 框架看到的是 1。
- 电信 slot1 EGREG：`endc_sib=1`，`endc_available=0`，`dcnr_restricted=0`。
- `AT+ECAPABILITY=0/1/?` 两边失败。`checkNrCapability` 日志里的 `endc_capability` 是静态数组，不是框架 ENDC：slot0=0，slot1=1。
- slot0 因 `nr_sw_slot==slot+1` 且 `endc_capability==0`，`checkNrCapability` 返回 -1。随后 `Clear sib force because nrCap == -1`，RILJ `nrIndicators` 全 false。
- 只解开 wipe 后，RILJ 变为 `isEndcAvailable/isNrAvailable/isDcNrRestricted=true`，`nrState=RESTRICTED`，图标仍 LTE。

## 修复

`vendor/.../libmtk-ril.so`：
1. `checkNrCapability` NR slot 分支在 `e5gopt` 已含 NSA 后，不再因 `endc_capability!=1` 失败。
2. EGREG URC 解析在 `endc_capability==0` 时不再强行 `dcnr_restricted=1`，改信 modem URC。

双 5G 分支未改。禁止 raf / EDSDA / 乱打 AT。热验证需 reboot 让 rild 重新加载 so；验证后清 overlay。当前 `20261219` 镜像已固化，LTE 上 NSA 图标已人工确认。

## 热验证（移动主卡仍为数据卡）

- slot0 dump：`dcnr_restricted=0, endc_sib=2, endc_available=1`，与原始 URC 一致。
- 无 `Clear sib force`。RILJ：`isEndcAvailable=true, isDcNrRestricted=false, isNrAvailable=true`。
- `nrState=NOT_RESTRICTED`，PHONE0 `overrideNetwork=NR_NSA`。副卡仍 LTE。
- `cmnet` / subId 3 可 ping 通。`physicalConfig_has_nr` 仍为 0（NSA 可用，尚未看到 NR SCG）。
- `+E5GOPT: 5`，SA 未开。

## 未做

- 仅数据卡开 SA 见 0017。开机 `oceanm_erat.sh` 的 `AT+ERAT=4` 曾把 SA 打回 LTE。
- VoNR 仍钳位。
