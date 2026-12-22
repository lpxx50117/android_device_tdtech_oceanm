# OceanM BPF null-guard audit（4.14 / 无 netbpfload）

背景：内核 4.14 无法加载 A17 `netbpfload`，`init.oceanm_apex_diag.rc` 假置
`bpf.progs_loaded=1`。pin 不存在时：

1. **Java**：`new BpfMap(...)` 失败后返回 **null** → 对 null 的 `forEach` / `updateEntry` 会 NPE。
2. **Native**：`BpfMapRO(path)` / `BpfRingbuf(path)` 路径构造在 fd 无效时会 **`abort()`**，直接崩
   `system_server`（卡第二屏）。这比 NPE 更致命，且 **12 月上游 Connectivity 更硬**。

**卸载 App 不是网络操作，但仍会发 `UID_REMOVED` → NetworkStats 清 BPF tag。**

## 补丁归属（权威：`device/tdtech/oceanm/patches/`）

| 编号 | 覆盖 |
|------|------|
| **0207** | Connectivity 主集：NetBpfLoad / `.35rc` 去 reboot、BpfNetMaps / NetworkStats Java null-guard、LocalNetEventHandler `TryCreate`、Clat、BpfDump 等 |
| **0209** | `system/netd`：Controllers soft-exit、`netd.rc` 去 `reboot_on_failure`、Tether `close_range` |
| **0210** | DnsResolver：`ADnsHelper_init` 软失败 |
| **0213 / 0217** | libmeminfo / GpuMem：`gpuMem` map 改 `init()` |
| **0223** | `BpfNetworkStats.cpp`：stats map 改 `init()`；缺 pin 时返回**空统计成功**（勿返回错误码，否则 `batterystats-handler` 上 `IllegalStateException` 会 FATAL 杀 `system_server`） |
| **0224** | `LoopbackEventHandler.cpp`：ringbuf 改 `Create()`，避免 path-ctor `abort()` |
| **0225** | `netbpfload.rc` stub：去掉 `reboot,netbpfload-missing`（apex 未 override 时兜底） |

设备树侧：`init.oceanm_apex_diag.rc` 假置 `bpf.progs_loaded`；`system_ext` `netd.rc` override `netd1shot`。

> `patches/0001-BpfNetMaps-...` 已并入 **0207**（文件可不存在）。  
> `patches/0002-NetworkStatsService-...` 等价逻辑已在 **0207**。

## 已扫范围

| 区域 | 结论 |
|------|------|
| `BpfNetMaps.java` | 业务 API 已有 `== null` early-return |
| `BpfNetMapsUtils` / `NetworkStackBpfNetMaps` | 读路径 null → allow / false |
| `NetworkStatsService`（Java） | `deleteKernelTagData` / map open 已 null-guard（0207） |
| `BpfNetworkStats.cpp`（native） | **原暗坑**：path-ctor abort → **0223** |
| `LoopbackEventHandler` | **原暗坑 / 较新上游**：path-ctor abort → **0224** |
| `LocalNetEventHandler` | 0207 已 `TryCreate` |
| `BpfDump.dumpMap` | 0207 已护 |
| `ClatCoordinator` | 0207 已护 |
| `DscpPolicyTracker` | ctor 失败抛 ErrnoException，CS 已 catch |
| `BpfCoordinator`（Tethering） | `isUsingBpf()` 要求全 map 非空后才 offload |
| `NetworkTracePoller` / `memevents` | 上游已 `Create`/`Init`，失败不 abort |
| `netbpfload.rc` stub | **0225** 去 reboot |

## 为何「以前没那么多问题」

1. **11/18 的 `los24-custom_patches` 归档没有 OceanM BPF soft-fail**（当时只有 yuechu/common），谈不上从该包漏收。
2. **11 月底树内 bring-up** 主要打的是 Java NPE + bpfloader/netd1shot 重启；收成 **0207** 时偏这一层。
3. **Native path-ctor abort**（`BpfNetworkStats` / `LoopbackEventHandler`）是后补的 **0223/0224**；12 月上游 Connectivity 也让这些路径更容易在开机期踩到。

## 验证建议

brunch 后：

1. 开机动画应能过第二屏；`logcat` 可有 `continuing without BPF` / `ringbuf unavailable`，不应有
   `Fatal signal 6` 于 `libnetworkstats` / `LoopbackEventHandler`。
2. `pm uninstall` 任意第三方 App，确认 **system_server 不重启**。
