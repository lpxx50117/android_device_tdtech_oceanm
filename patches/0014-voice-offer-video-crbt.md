# 0014 — 视频通话策略（保守）

## 原则（2026-12-15）

- **保留**显式视频通话能力（Dialer 选视频 / VT MO）。
- **不要**在普通语音 INVITE 上强塞 `m=video`（1008611 视频彩铃之类默认不给就算了）。
- **不要**为验证随意拨号测 VT（易牵出媒体/overlay 严重问题）。

## 已落配置（接口级，未拨号热验）

| 项 | 值 | 作用 |
|----|----|------|
| `config_device_vt_available`（overlay） | true | 平台声明支持 VT |
| `carrier_vt_available_bool` | true | 运营商侧 VT 可用 |
| `carrier_vt_provisioned_bool` | true | 视为已开通 |
| `imsvt.video_qos_precondition_supported_bool` | false | 显式 VT 时跳过视频 QoS 预条件 |
| `imsvt.video_on_default_bearer_supported_bool` | true | 显式 VT 可走默认 IMS 承载 |

## 明确不做

- ~~`MtcMediaManager::FormSdp` 对 `CallType::VOIP` 自动升 `AUDIOVIDEO`~~（曾试验，已撤回）
- 不拨 1008611 / 任意号码做 VT 听感或彩铃验证

音频修复仍见 0013；本项只保证「用户主动打视频」时配置与能力位在，待 brunch 后按需再验。
