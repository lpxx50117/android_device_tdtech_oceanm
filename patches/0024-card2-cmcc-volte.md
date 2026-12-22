# 0024 — 卡 2 插入移动后 VoLTE 正常

## 状态（2026-12-21）

用户确认卡 2 插入移动后 VoLTE 正常。镜像 `ro.build.date=Sun Dec 20 08:22:10 CST 2026`。NCFG 自动下发仍暂停。

## 实机（07:37 换卡后）

| 项 | 卡 1 | 卡 2 |
|----|------|------|
| SIM | `46002` CMCC，subId=3 | `46002` CMCC，subId=1，`+8613433954629` |
| 驻留 | `46000` NR_SA，CS/PS IN_SERVICE | `46000` 中国移动 LTE，PS IN_SERVICE |
| IMS | `mImsMmTelRegistrationState=2` | 07:38:11 `onImsMmTelConnected` |
| IMS PDN | CONNECTED | `AT+EAPNACT=1,"ims","ims",0` 成功，P-CSCF 已下发 |
| Telecom | PhoneAccount 含 Video | PhoneAccount 含 Video |
| NCFG | `nvcfg_file=CMCC_CN.bin` | `nvcfg_file_1` 空 |

卡 2 驻留 LTE 符合当前双卡单 SA：默认数据卡仍是卡 1。CMCC 在卡 2 上不依赖 Huawei NCFG。

澳门卡漫游 VoLTE 仍见 0023，继续暂缓。
