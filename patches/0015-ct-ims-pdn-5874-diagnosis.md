# 电信 IMS PDN CME 5874（诊断归档；实验改动已撤）

## 状态（2026-12-16）

**无内地电信卡无法闭环验证。** 下列实验性改动已全部撤回，库存行为恢复：

| 项 | 曾试 | 现状 |
|----|------|------|
| `libmtk-ril.so` ONS `45507/45502→CHN-CT` | 热推+reboot | **已还原**（备份曾为 `.pre-ct-ons45507`，现即库存 ONS） |
| `CTM_MO.bin` ← `TELECOM_CN` 内容 | 仍 `5874` | **已还原 372B 空壳**；`CTM_MO.bin.stub372` 可对照 |
| `CHN-CT.bin` 别名 | 仍 `5874` | **已删除** |
| `persist.odm.radio.force_nvcfg_file_1=TELECOM_CN` | 仍 `5874` | **已从 `device.mk` 去掉**。该属性只在 NCFG 请求路径读取；当时 Huawei IRadio 未注册，请求从未发出，不能据此否定 `TELECOM_CN`。见 0021。 |
| CarrierConfig `mcc=455/07`、`454/31` | — | **已去掉**；通用 VoLTE/QoS 保留（移动） |

热验结论（撤回前）：双槽 `EIMSCFG=1,1,0,0,1,1` 可发；slot1 仍 `AT+EAPNACT=1,"ims","ims",0` → `+CME ERROR: 5874`。  
**仅「当 46011 调 TELECOM_CN 文件」不够。** 有内地电信卡后再对照官方 `RequestNcfgMultiLoad` / UICC numeric。

## 官方线索（保留备查）

用户确认：官方对 **45507 / 45431** 直接调用 **46011 / `TELECOM_CN`** 做 VoLTE。  
RIL ONS 库存：`45507→China Telecom (Macao)`，`46011/46003→CHN-CT`。不臆造 5874 语义。

## 禁止

合成 `setImscfg` / `setImsEnable`；`mirror_*` 保持 0。
