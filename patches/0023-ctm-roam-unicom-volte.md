# 0023 — 卡 2 CTM 漫游联通 VoLTE 仍不可用

## 状态（2026-12-21）

卡 2 已从电信澳卡换成 CTM。当前镜像 `ro.build.date=Sun Dec 20 08:22:10 CST 2026`。NCFG 自动下发保持暂停。用户反馈官方系统下这张 CTM 漫游联通似乎也没有 VoLTE。

## 实机（07:28 换卡后）

| 项 | 卡 1 | 卡 2 |
|----|------|------|
| SIM | `46002` CMCC，subId=3 | `45501` CTM，subId=4，carrierId=1614 |
| 驻留 | `46000` NR_SA，CS/PS IN_SERVICE | `46001` 中国联通 LTE，CS/PS IN_SERVICE |
| VoPS | NR 上报 `mVopsSupport=1`（0020 路径仍注册） | LTE `mVopsSupport=2` |
| IMS | 07:28:24 重新 `onImsMmTelConnected` | `mImsMmTelRegistrationState=0`，MmTel Voice=false |
| CarrierConfig | VoLTE / roaming 开 | VoLTE / roaming 开，APN `ims` / `45501` 已匹配 |
| NCFG | `persist.odm.radio.nvcfg_file=CMCC_CN.bin` | `nvcfg_file_1` 空 |

卡 2 IMS 请求从 07:28:25 起反复建 PDN。07:34:32 抓到：

```
[1] AT> AT+EAPNACT=1,"ims","ims",0
[1] AT< +CME ERROR: 5874
RmcDcCommon: pdp active fail!...endcause is:[65535], m_failCause is: [5874]
```

框架侧仍报 `ERROR_UNSPECIFIED(0xffff)`。RIL APN 表已认出 CTM：`ctmprepaid` / `ctm-mobile` / `ctmmms` / `ims`。不臆造 5874 含义。

机上 `/odm/etc/mcf/mcf_operator/CTM_MO.bin` 仍是 372B 空壳。不要选它做 MultiLoad。

## 处理

- 不恢复 `oceanm_ncfg` 自动启动。
- 不把 CTM 漫游联通强行映射成 `CUCC_CN`。
- 不打 `AT+EDSDA` / 双 NR `raf*` / live `AT+E5GOPT`。
- 卡 2 澳门卡漫游 VoLTE 继续暂缓。
