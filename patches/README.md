# oceanm 设备补丁

本目录随 `device/tdtech/oceanm` 一同发布。收录相对纯净 LineageOS `lineage-24.0` 与官方 `LineageOS/android_hardware_mediatek`（`lineage-24.0`）的 OceanM 专有补丁（`0201–0226`）。这些补丁改的是设备树以外的源码仓，发布设备树时需要一起带上。

同目录下的 `0002` 与 `00xx-*.md` 是历史对照和排障说明，不由 `apply.sh` 应用。相机 / RIL blob 补丁在 [`../blob-patches/`](../blob-patches/)。

依赖：

- `device/tdtech/oceanm`
- `kernel/tdtech/oceanm`
- `vendor/tdtech/oceanm`
- `vendor/mediatek/ims`（无需 patch，单独仓库随同提供）
- `hardware/mediatek`（官方 `LineageOS/android_hardware_mediatek` `lineage-24.0`，由 `lineage.dependencies` 拉取）

本目录不依赖 `custom_patches/common/` 里的个人自用改动。

## 用法

完成 `repo sync` 并拉齐 `hardware/mediatek` 后，在源码树根目录执行：

```bash
# 仅检查
bash device/tdtech/oceanm/patches/apply.sh --check
# 应用全部补丁（0201–0226）
bash device/tdtech/oceanm/patches/apply.sh
```

省略源码根路径时，脚本会从当前目录或本目录向上查找 `build/make`。

## 补丁一览（0201–0226）

| 编号 | 仓库 | 说明 |
|------|------|------|
| 0201 | `frameworks/opt/telephony` | 卡 2 开机选网、华为 manual PLMN/RAN、`OceanmCard2BootSelect.java` |
| 0202 | `frameworks/av` | `OmxInfoBuilder` MTK HEVC/AVC/VP9 profile/level 补全 |
| 0203 | `packages/modules/Wifi` | 息屏保持 Wi‑Fi（standby keep-connected 配置与 `ClientModeImpl`） |
| 0204 | `packages/apps/CarrierConfig` | `res/xml/vendor.xml` + `AndroidManifest.xml` `versionCode` 抬升 |
| 0205 | `hardware/lineage/compat` | `libui/Fence.cpp` ABI shim（MTK OMX） |
| 0206 | `packages/modules/ImsMedia` | AAudio VoIP 静音/播放防护 |
| 0207 | `packages/modules/Connectivity` | 4.14 内核无 BPF pin 全套降级/null-guard（18 个文件，含 `BpfNetMaps`、`NetBpfLoad`、`LocalNetEventHandler`、`NetworkStatsService`、`ClatCoordinator` 等） |
| 0208 | `bionic` | `spawn.cpp` 在 4.14 缺 `close_range(2)`（`ENOSYS`）时回退 |
| 0209 | `system/netd` | 4.14 BPF / `netd.rc` 去 `reboot_on_failure` / `TetherController` 去 `POSIX_SPAWN_CLOEXEC_DEFAULT` |
| 0210 | `packages/modules/DnsResolver` | `DnsProxyListener.cpp` `ADnsHelper_init()` 软失败（4.14 无 DNS BPF map） |
| 0211 | `system/linkerconfig` | Android 10 vendor VNDK/sanitizer 命名空间兼容（6 个文件） |
| 0212 | `system/libhidl` | `HidlLazyUtils.cpp` 懒加载 HAL 客户端计数保护 |
| 0213 | `system/memory/libmeminfo` | `sysmeminfo.cpp` `gpuMem` BPF map 改 `init()` 避免缺失时 `abort` |
| 0214 | `bootable/recovery` | `etc/init.rc` + `recovery_main.cpp` MTK musb-hdrc recovery USB/fastbootd 重绑 |
| 0215 | `frameworks/av` | `CCodec.cpp` 无硬件 InputSurface 时空指针防护 |
| 0216 | `frameworks/base` | HWUI Mali `EGL_NO_SURFACE`/`partial_update` 防护 + `ConsumerIrService`/`HintManagerService` 缺失软失败 + `DisplayModeDirector` 非无缝刷新率防抖（6 个文件） |
| 0217 | `frameworks/native` | `GpuMem.cpp` `gpuMem` BPF map 改 `init()` 避免缺失时 `abort` |
| 0218 | `packages/apps/FMRadio` | OceanM FM 收音机适配（`fmr_core.cpp`、`config.xml`、`AudioRecorder`/`FmRecorder`/`FmService`） |
| 0219 | `packages/apps/SetupWizard` | `FinishActivity`/`SetupWizardActivity`/`SetupWizardUtils` 提前落盘完成标记与防循环退出（含点击/8s 自动提交） |
| 0220 | `packages/apps/Settings` | 硬件信息（SoC/内存/存储）与息屏保持 Wi‑Fi 设置项（5 个资源 XML + 4 个新增 `PreferenceController` Java） |
| 0221 | `build/make` | `core/soong_extra_config.mk` 中 `PRODUCT_NOT_DEBUGGABLE_IN_USERDEBUG` 改用 `$(filter true,...)`（配合 `lineage_oceanm.mk` 设 `false`） |
| 0222 | `hardware/mediatek` | 将 `conninfra_loader` 与 `vendor.mediatek.hardware.{lbs,log,netdagent}@1.0` 隔离到未导出的 `soong_namespace`，避免与 `vendor/tdtech/oceanm` 预置 stock A10 模块冲突 |
| 0223 | `packages/modules/Connectivity` | `libnetworkstats`/`BpfNetworkStats.cpp`：缺 BPF pin 时 `init()` + 返回空统计成功（避免 abort，也避免 `batterystats-handler` 因 `IOException` FATAL） |
| 0224 | `packages/modules/Connectivity` | `LoopbackEventHandler.cpp`：缺 loopback ringbuf pin 时改用 `BpfRingbuf::Create()` 软失败，避免 `ConnectivityService.systemReady` 路径 ctor `abort()` |
| 0225 | `packages/modules/Connectivity` | `netbpfload.rc` stub：去掉 `reboot,netbpfload-missing`（apex 未 override 时兜底） |
| 0226 | `system/core` | first-stage overlay 会盖住 Magisk 对 `/system/bin/init` 的 bind（本机 4.14 上 `MS_MOVE` 对文件 bind 返回 `EINVAL`）。overlay 前把 magiskinit 存到 `/dev/saved_second_stage_init` 并由 first-stage exec；`overlay_remounter` 重挂前把 Magisk 的 patched `init.rc` 写入 overlay upper，再卸 bind |

## 注意事项

- **0220** 提供的字符串与控制器被 `device/tdtech/oceanm/overlay/SettingsResOverlayOceanM/` 引用。
- **0221** 是 `lineage_oceanm.mk` 中 `PRODUCT_NOT_DEBUGGABLE_IN_USERDEBUG := false` 的必需项（`add_json_bool` 会把非空字符串 `"false"` 判为 `true`）。
- **0222** 针对官方 `LineageOS/android_hardware_mediatek`（`lineage-24.0`）；若尚未拉取 `hardware/mediatek`，`apply.sh` 会打印 `SKIP missing tree`，请在拉取后重新执行一次。
- **0226** 改 ramdisk 里的静态 first-stage init，以及 `/system/xbin/overlay_remounter`。设备树 `sepolicy/private/overlay_remounter.te` 允许该域 unmount Magisk 的 tmpfs bind。brunch 后须刷 `system`；若 ramdisk 有变，再刷 `boot` + `ramdisk` 并用 Magisk 重新修补。只把 magiskinit bind 回 `/system/bin/init` 会 `EBUSY` panic；卸掉 Magisk 的 `init.rc` bind 却不写回 upper，则开机正常但 Magisk 显示未安装（`post-fs-data` 钩子丢失）。
- 官方 `LineageOS/android_hardware_mediatek` 移除了 `hidl_vendor_mediatek_hardware_engineermode_interface`，`em_hidl_user.rc` 所需的 `vendor.mediatek.hardware.engineermode@1.0..1.3::IEmd` 已补入 `device/tdtech/oceanm/prebuilt_hidl_interfaces/Android.bp`。
- 若宿主机在 LOS24 `siso`/`nsjail` 下遇到 `rust_bindgen` 报错 `header '0'` / `header 'ls:'`，属通用构建环境问题而非 OceanM 专有改动。
