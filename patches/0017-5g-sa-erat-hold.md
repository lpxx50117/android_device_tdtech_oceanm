# 0017 — 单卡 5G SA：开机 ERAT=4 把 SA 打回 LTE

日期：2026-12-19。数据卡保持移动主卡（slot0 / subId 3），不切电信副卡借 5G。

## 现网

- NSA 指示已由 0016 固化：`libmtk-ril.so` md5 `f323849dedcacbdd1ed3d0fa95f9bb75`。
- `persist.vendor.radio.rilj_nr_opt=3` 时，`ForceUpdateNrOptFromProp` 对 dataSlot 0 发 `AT+E5GOPT=7`，slot1 仍 `E5GOPT=5`。未双 NR、未 EDSDA、未改 raf。
- 开机 slot0 能驻留 `+EGREG` AcT 32768，框架 `NR_SA`。SIM `LOADED` 时副卡常仍是 `Unknown`，`oceanm_erat.sh` 把非 LTE/NR 当成需要 nudge，向 `/dev/radio/pttynwcmd` 写 `AT+ERAT=4`。约 80ms 后 SA 掉网，随后 LTE + NSA，`EAPNACT cmnet` 才成功。先前看到的 `CME 5874` 发生在 EGREG 已 searching 之后，不能单独当 SA PDN 语义。
- 飞行模式再开直接 LTE+NSA，不会重新驻留 SA。

## 修复

- `oceanm_erat.sh`：任一槽已是 `NR*` 则跳过 `AT+ERAT=4`。仍只允许 `ERAT=4`，仍等 SIM `LOADED` 与 AT 口，不绑 `md1.status=ready`。
- `init.oceanm_radio_rescue.rc` / `vendor.prop`：写入 `persist.vendor.radio.rilj_nr_opt=3`，让数据卡开 SA+NSA。

## 热验证（移动主卡仍为数据卡）

- 跳过 ERAT=4 后：`gsm.network.type=NR_SA,LTE`，PHONE0 `NR_SA`，`SETUP_DATA_CALL` NGRAN `cmnet` 成功，`ccmni0` ping 通。
- 副卡自行驻留 LTE，无需本轮 ERAT=4。
- VoNR 仍钳：`clamp_vonr=1`，`mtk.vonr.enable=0`。SA 上 IMS/`CIREG` 另查。

## 未做

- VoNR / SA 语音。
- 双 NR / EDSDA（禁止）。
- SA 卡 1 信号 0 dBm / 99 asu 见 0018。
