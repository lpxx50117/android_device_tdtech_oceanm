# 0021 — 卡 2 澳电漫游 VoLTE：补 Huawei IRadio 并下发 NCFG

日期：2026-12-19。默认数据卡保持移动主卡（slot0 / subId=3），不切副卡。不拨测。

## 现网

- 卡 1：`46002` / `NR_SA`，`clamp_vonr=0`，VoNR 已 brunch 固化。
- 卡 2：SIM `45507`，漫游 `46011` LTE，`mVopsSupport=2`，CS/PS `IN_SERVICE`。
- 卡 2 仍拉 IMS PDN：`AT+EAPNACT=1,"ims","ims",0` → `+CME ERROR: 5874`（本 boot 19:43:29 仍在重试）。ImsStack Slot1 未注册。
- 默认数据 `multi_sim_data_call=3`。

## 根因

1. `mtkfusionrild` 注册 `vendor.huawei.hardware.radio@2.2::IRadio/slot1|slot2`。assembled `/vendor/etc/vintf/manifest.xml` 未声明该 HAL（库存 proprietary mega-manifest 写的是 `@2.1`，且本树不用那份 mega-manifest）。hwservicemanager 拒绝注册。`lshal` 无此服务。
2. AOSP 框架不会调 Huawei `IRadio::sendSimMatchedOperatorInfo`。RIL 虽注册 `RFX_MSG_REQUEST_HW_SEND_NCFG_OPER_INFO(63028)`，开机全程无 `RequestNcfg` / `AT+EMCFC`。`persist.odm.radio.nvcfg_file[_1]` 为空。
3. 0015 的 `force_nvcfg_file_1=TELECOM_CN` 只在 NCFG 请求路径里读取。当时请求从未发出，所以不能据此否定 `TELECOM_CN`。
4. `/odm/etc/mcf/mcf_operator/` 存在时走 `RequestNcfgMultiLoad`。`GetRequestNcfgOperName` 取 RIL payload+0（HIDL 第二个字符串）为 operName；空或 `"NULL"` 会被 `handleNcfgRequest` 丢掉。`TELECOM_CN.bin` 21200B；`CTM_MO.bin` 是 372B 空壳，不要选。

卡 1 移动 IMS 在 `AT+EIMSCFG` 之后可以起来，不依赖这次 NCFG。卡 2 在双槽 `EIMSCFG=3` OK 之后仍 5874。不臆造 5874 语义。

## 刷机后（2026-12-19 20:51 包）

- `lshal` 已有 `vendor.huawei.hardware.radio@2.2::IRadio/slot1|slot2`。
- 卡 1 CS/数据均为 `NR_SA`。卡 2 仍 `AT+EAPNACT=1,"ims","ims",0` → `+CME ERROR: 5874`。
- 重跑 `oceanm_ncfg`：已连上 `@2.2::IRadio/slot1|slot2`，并 `sendSimMatchedOperatorInfo` `CMCC_CN` / `TELECOM_CN`，oneway `st=0`。
- RIL：`hw-Parcel: enforceInterface() expected 'vendor.huawei.hardware.radio@2.0::IRadio' but read '...@2.2::IRadio'`。`sendSimMatchedOperatorInfo` 在 `@2.0` Bn 上处理，token 必须是 `@2.0`。请求未进 `RequestNcfg`。
- 源码已改：连接仍可走 `@2.2`，parcel token 固定 `@2.0`。事务码 27、`FLAG_ONEWAY` 与 Bp 一致。

## 刷机后（2026-12-19 22:19 包）

- 卡 1：`NR_SA`，用户人工确认 VoNR / 5G SA 正常。默认数据 `multi_sim_data_call=3`。
- 卡 2：仍 `AT+EAPNACT=1,"ims","ims",0` → `+CME ERROR: 5874`（22:38:13 仍失败，下次重试 22:42:13）。`persist.odm.radio.nvcfg_file[_1]` 仍空。
- 重跑 `oceanm_ncfg` 22:35:31：SIM `LOADED,LOADED` / `46002,45507`；连上 `@2.2`；写出 token `@2.0::IRadio`；`CMCC_CN` / `TELECOM_CN` `st=0`。本次无 `enforceInterface` 错误。
- 同时刻 RIL：`hw-Parcel: Buffer length 8 does not match expected size 1`（`CMCC_CN`）与 `Buffer length 11 does not match expected size 1`（`TELECOM_CN`）。Bn 已读到 `@2.0` token，但 `hidl_string.mSize` 为 0、内嵌缓冲长度却是真实串长。HIDL `Parcel::writeBuffer` 只记下指针，真正拷贝发生在 `transact()`；旧实现把临时 `hidl_string` 放在 `writeHidlString` 栈上，函数返回后析构，Bn 看到空串。请求仍未进 `RequestNcfg`。
- 源码已改：三个 `hidl_string` 活到 `transact()` 返回，并用 `writeEmbeddedToParcel` 按 Bp 写法打包。

## 刷机后（2026-12-19 23:10 包，2026-12-20 08:10 开机）

- 卡 1 仍 `NR_SA`。用户报卡 2 仍未注册 VoLTE，且卡 1 拨号声音卡顿。
- 08:12:33 卡 1 VoNR 通话：`getVoiceRatWithVoNRFix` 保持 RAT 20；ACTIVE 后前 5s 下行 RTP 239、丢包 0；随后下行 `numRtpPacketsNotReceived` 升到 150，`AudioFlinger` 多次 `BUFFER TIMEOUT` underrun。通话期间卡 2 仍 `AT+EAPNACT=1,"ims","ims",0` → `+CME ERROR: 5874`。
- 该次通话前 `persist.odm.radio.nvcfg_file[_1]` 仍空。本 boot 在人工重跑前没有 `RequestNcfg` / `AT+EMCFC` 日志。
- 08:14:40 重跑 `oceanm_ncfg`：parcel 已通。slot0 `RequestNcfgMultiLoad` `CMCC_CN.bin`，`AT+EMCFC=3,1,0` → `+EMCFC: 3,20,0`，RIL 认成功，`persist.odm.radio.nvcfg_file=CMCC_CN.bin`。slot1 `TELECOM_CN.bin` → `+EMCFC: 3,50,5`，`Load mcf_operator failed`。RIL 成功条件是第二字段为 0 或 20、第三字段为 0。不臆造 50/5 语义。卡 2 随后仍 5874。卡 1 IMS PDN 仍 CONNECTED，RAT 仍 `NR_SA`。
- 卡 1 移动 IMS 本来不依赖 NCFG。用户要求不能锁死 slot，应按运营商判断；卡 2 `TELECOM_CN` 加载失败且卡 1 通话受影响，先回退自动下发，暂缓折腾。
- 源码不再按 slot 跳过：CMCC/CUCC 无论在哪一槽都跳过 NCFG；仅电信/澳电映射需要时才发 `TELECOM_CN`。`oceanm_ncfg` 改为 `disabled`，开机不自动跑。

## 修复（待 brunch）

- `vintf/manifest_radio_oceanm.xml` 声明 `vendor.huawei.hardware.radio` `@2.2` `IRadio/slot1|slot2`（并列出 2.0/2.1 fqname）。禁止热推已进 `DEVICE_MANIFEST_FILE` 的 fragment。
- `framework_compatibility_matrix.xml` 同步声明 optional `vendor.huawei.hardware.radio` `2.0-2` `IRadio/slot1|slot2`。只改 device manifest、不改 FCM 时，`checkvintf` 报 `INCOMPATIBLE`（实例在 device manifest 但不在 framework compatibility matrix）。
- vendor `oceanm_ncfg`：按 SIM numeric 映射 MCF key，不按 slot 写死。CMCC/CUCC 跳过；电信/澳电才发 `TELECOM_CN`。HIDL code 27，`FLAG_ONEWAY`，两字符串都填 MCF basename。查找可用 `@2.2`，token 必须 `@2.0::IRadio`，`hidl_string` 活过 `transact()`。当前 rc `disabled`，开机不自动下发。
- sepolicy：`huawei_radio_hwservice`、`rild` add、`oceanm_ncfg` find/call。

不合成 `setImscfg` / `setImsEnable`。不打 `AT+EDSDA` / 双 NR `raf*` / live `AT+E5GOPT`。

## 验证（用户 brunch 刷机后）

1. `lshal` 出现 `vendor.huawei.hardware.radio@2.2::IRadio/slot1` 与 `slot2`。
2. `logcat -b radio` 出现 `oceanm_ncfg`、`RequestNcfgMultiLoad`、`TELECOM_CN`。
3. 卡 2 IMS PDN 是否还 5874；卡 1 是否仍 `NR_SA` / VoNR。MCF apply 可能短暂掉网，盯卡 1。
4. 拨测由人工做。

未验证前不要写入 `custom_patches/`。
