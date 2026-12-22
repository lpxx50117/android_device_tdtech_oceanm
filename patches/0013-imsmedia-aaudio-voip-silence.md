# 0013 — ImsMedia AAudio：VoLTE 下行无声 + Source 栈溢出

## 现象

- 1008611 / 10086 能接通、短信正常，但听筒/免提均无声。
- 挂断时 `com.android.telephony.imsmedia` 因 `stack corruption detected` abort。
- Telecom 免提切换时 HAL `active_outs=0`（无活跃 PCM 写出）。

## 根因（2026-12-15 真机 log）

1. **下行 Player Start 100ms 超时**  
   `ImsMediaAudioPlayer.cpp` 中 `AAUDIO_STATE_TIMEOUT_NANO=100ms`，`Start()` 只等 1×。  
   OceanM SmartPA `pcm_open` + AF 常需数百 ms；Source 用 10× 能 STARTED，Player 在 ~100ms 报 `AAUDIO_ERROR_TIMEOUT` → 不写 PCM → 全程静音。  
   同期：`AUDIO_OUTPUT_FLAG_FAST denied`（EXCLUSIVE+LOW_LATENCY 被拒）。

2. **上行 Source 栈溢出**  
   HAL `PERIOD_SIZE=960`，8 kHz 采集时 AAudio `framesPerBurst=960`，而 `PCM_BUFFER_SIZE=640`。  
   `ImsMediaAudioSource::run` 把 960 帧读进 `int16_t buffer[640]` → stack-protector abort。

3. **视频彩铃（另项）**  
   INVITE 仅有 `m=audio`，无 `m=video`；对端 answer 亦无视频。非本补丁范围，见后续 CRBT 笔记。

## 修改

| 路径 | 改动 |
|------|------|
| `packages/modules/ImsMedia/.../ImsMediaAudioPlayer.cpp` | Start 等待改为 10×；超时后再查是否已 STARTED；失败关闭 stream；SHARED + PERF_NONE |
| `packages/modules/ImsMedia/.../ImsMediaAudioSource.cpp` | SHARED + PERF_NONE；clamp `framesPerBurst`；read 不超过 `PCM_BUFFER_SIZE` |
| `.../ImsMediaAudioDefine.h` | `PCM_BUFFER_SIZE` 640 → 1920 |
| `device/tdtech/oceanm/audio/audio_hw.c` | 输入 period 按采样率缩到约 20ms（8k→160），避免 burst=960 |

## 验证（2026-12-15）

热推后拨 1008611：

- Player：`[Start] start stream state[AAUDIO_STREAM_STATE_STARTED]`（约 200ms 内）
- `decodeAmr` 出 PCM；5s 内下行 RTP ~250 包 / `numVoiceFrames` 正常
- 挂断：`ImsMediaAudioSource` 正常 `terminated`，无 stack-protector abort

注意：`rm -rf overlay/*/upper/*` 后若留下空 `upper/lib64`，可能遮住 lower；热推大 so 宜写 `upper/...` 再确认 md5。当前 `20261219` 镜像已固化，移动 VoLTE 通话已人工确认。
