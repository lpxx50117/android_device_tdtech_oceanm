# device/tdtech/oceanm 详细说明

GitHub 英文入口见 [README.md](README.md)。本文给本机查阅和其他开发者共用：官网规格、依赖、编译刷机、功能状态、子系统红线和补丁入口。

TD Tech M40（代号 **oceanm**，型号 **TDT-MA01**）的 LineageOS 24（Android 17）设备树。官网：[phones.td-tech.com/cn/m40](https://phones.td-tech.com/cn/m40/)。

| 项目 | 值 |
|------|----|
| 代号 / 型号 | **oceanm**（TDT-MA01 · Product `TDTMA-M`） |
| Lunch | `lineage_oceanm-bp4a-userdebug`（当前只验证 userdebug） |
| SoC / GPU | 天玑 1000+ / Mali-G77（设备树 platform `mt6885`） |
| 库存基线 | EMUI 12 / Android 10（API 29）；预置内核 4.14（`kernel/tdtech/oceanm`，无源码） |
| 屏幕 | 6.5" OLED，2376×1080；硬件 SKU 分 90 Hz / 60 Hz |
| 启动模型 | 华为分离镜像：`boot` + `ramdisk` + `recovery_ramdisk` / `recovery_vendor` |

## 官网规格参数

以下按 [TD Tech M40 官网规格页](https://phones.td-tech.com/cn/m40/) 整理。刷机、调试以本树实测为准。

| 项目 | 规格 |
|------|------|
| 传播名 | TD Tech M40 |
| 颜色 | 秘银色、釉白色、亮黑色 |
| 尺寸 / 重量 | 158.6 × 72.5 × 8.8 mm，约 188 g（含电池） |
| 屏幕 | 6.5 英寸 OLED，P3 广色域，240 Hz 触控采样率，FHD+ 2376 × 1080 |
| CPU | 天玑 1000+，八核，4x Cortex-A77 2.6 GHz + 4x Cortex-A55 2.0 GHz |
| GPU | Mali-G77 |
| 存储 | 8 GB RAM + 128/256/512 GB ROM；NM 卡最大 256 GB（非标配） |
| 后置摄像头 | 6400 万超感知广角 f/1.9；1600 万超广角 f/2.2；800 万长焦 f/2.4，OIS |
| 后置变焦 / 防抖 | 3 倍光学、5 倍混合、30 倍数字；OIS/EIS |
| 后置照片 / 视频 | 最大 9216 × 6912；最大 3840 × 2160，720p@240fps 慢动作 |
| 前置摄像头 | 1300 万超感知广角 f/2.4，固定对焦；照片最大 4160 × 3120；视频最大 3840 × 2160 |
| 电池 | 锂离子聚合物，不可拆卸，4200 mAh 典型值（额定 4100 mAh） |
| 充电 | 有线最高 10V/4A；40 W 无线超级快充，支持无线反向充电 |
| 防尘抗水 | IP53 |
| SIM | 双 nano SIM；卡槽 2 可改插 NM 卡 |
| 网络 | 5G 双卡双待；联通/电信 5G/4G/3G/2G，移动 5G/4G/2G |
| WLAN | 2.4 GHz / 5 GHz，802.11 a/b/g/n/ac/ax，2x2 MIMO |
| 蓝牙 | Bluetooth 5.1，BLE，SBC / AAC / LDAC |
| 接口 | USB Type-C USB 2.0；3.5 mm 耳机孔 |
| NFC | 读卡器、卡模拟（钱包 / SIM 卡支付 / HCE） |
| 定位 | GPS L1+L5、AGPS、GLONASS、北斗、伽利略 E1+E5a、QZSS L1+L5 |
| 感应器 | 重力、红外、指纹、陀螺仪、指南针、环境光、接近、Camera 激光对焦、霍尔 |

---

## 依赖与目录

本树没有 `*-common`。编过的前提是 LineageOS 24 源码树，并拉齐下列内容：

```
device/tdtech/oceanm/          # 本树
kernel/tdtech/oceanm/          # 预置 Image.gz + dtb + dtbo
vendor/tdtech/oceanm/          # extract-files.py 从库存 dump 提取
vendor/mediatek/ims/           # IMS，单独仓库随同提供
hardware/mediatek/             # LineageOS/android_hardware_mediatek lineage-24.0
device/tdtech/oceanm/patches/  # 设备专用补丁 0201–0226，随本树发布
```

发布仓库（分支均为 `lineage-24.0`）：

| 路径 | 仓库 |
|------|------|
| `device/tdtech/oceanm` | https://github.com/lpxx50117/android_device_tdtech_oceanm |
| `kernel/tdtech/oceanm` | https://github.com/lpxx50117/android_kernel_tdtech_oceanm |
| `vendor/tdtech/oceanm` | https://github.com/lpxx50117/proprietary_vendor_tdtech_oceanm |
| `vendor/mediatek/ims` | https://github.com/lpxx50117/android_vendor_mediatek_ims |
| `hardware/mediatek` | https://github.com/LineageOS/android_hardware_mediatek |

把 [`local_manifest.xml`](local_manifest.xml) 放到 `.repo/local_manifests/` 后 `repo sync`。`vendor/tdtech/oceanm` 里超过 GitHub 单文件限制的 `radio/md1img.img` 与两份 `libneuron_runtime_dp.so` 走 Git LFS，sync 之后执行 `git -C vendor/tdtech/oceanm lfs pull`。

`lineage.dependencies` 会拉取 `hardware/mediatek`。官方该仓已去掉 engineermode HIDL 接口，本树在 `prebuilt_hidl_interfaces/` 补了 `vendor.mediatek.hardware.engineermode@1.0..1.3::IEmd`。

`0201–0226` 改的是设备树以外的源码仓，必须随本树发布。说明见 [`patches/README.md`](patches/README.md)。`repo sync` 并拉齐 `hardware/mediatek` 后执行：

```bash
bash device/tdtech/oceanm/patches/apply.sh --check
bash device/tdtech/oceanm/patches/apply.sh
```

同目录下的 `00xx-*.md` 是排障说明。相机 / RIL blob 补丁见 `blob-patches/`。

---

## 编译与刷机

```bash
# 提取 blob：解包后的 super 根目录，或已 adb root 的真机
cd device/tdtech/oceanm && ./extract-files.py [super_root]

# 整包编译。用普通用户；不要用 root 写 out/；不要用单模块 mm 代替整包
source build/envsetup.sh
brunch lineage_oceanm
```

- **刷机**：`BOARD_CUSTOM_BOOTIMG` + `mkbootimg.mk` 对齐 [hisi-oss](https://github.com/hisi-oss) 分离 ramdisk。必须同时刷 `boot.img` 和 `ramdisk.img`，以及对应 recovery。
- **逻辑分区**：映射为 AOSP `system` / `system_ext` / `product` / `vendor` / `odm`。与 AOSP 冲突的预置见 `aosp-conflict-prebuilts.txt`，不要加回。
- **remount / overlay**：`adb remount` 写入 `/mnt/scratch/overlay/*/upper`，刷 zip 不会清空。刷机后如曾 remount，执行 `rm -rf /mnt/scratch/overlay/*/upper/* && sync && reboot`。已通过 `DEVICE_MANIFEST_FILE` 声明的 HAL 不要再 push 到 `vendor/etc/vintf/manifest/`。
- **Make 注意**：`PRODUCT_COPY_FILES` 续行内禁止 `#` 注释；`filter-out` 只能含一个 `%`。

### Magisk

官方 Magisk 修补独立 `ramdisk` 分区。first-stage overlay 会盖住 Magisk 对 `/system/bin/init` 的 bind；本机 4.14 上对该文件做 bind `MS_MOVE` 会 `EINVAL`。

设备补丁 0226 的做法：

1. overlay 前把 magiskinit 拷到 `/dev/saved_second_stage_init` 再 exec，避免把 bind 补回 `/system` 后 `overlay_remounter` umount `/system` 时 `EBUSY`。
2. `overlay_remounter` 重挂 overlay 前，把 Magisk 绑在 `/system` 下的 patched `init.rc` 写入 overlay upper，再卸 bind 重挂，避免第二阶段 init 读到未注入的 stock `init.rc`。

刷入含该修正的 `system`。若 ramdisk 重编过，再用 Magisk 修补。卸载 Magisk 后如仍见 Magisk 钩子，清理 `/mnt/scratch/overlay/system/upper`。Magisk 自己写入的 persist rc 不要当成普通 remount 残留清掉。

---

## 功能状态

| 子系统 | 状态 | 说明 |
|--------|------|------|
| 显示 | 可用 | 1080×2376；高刷款 90 Hz；挖孔 / 状态栏已调 |
| 触控 / 按键 | 可用 | THP + gpio-keys |
| USB / adb | 可用 | 默认 adb + `adb root`；MTP 需手动打开；Port HAL 用 Lineage `@1.3` |
| Wi‑Fi | 可用 | 亮屏正常；「待机保持 WLAN」默认开；掉线走 Software PNO |
| Wi‑Fi 热点 | 可用 | 2.4 GHz / 5 GHz 可起 |
| 蜂窝 / 通话 / 短信 | 可用 | 移动 5G SA / 4G 正常。双卡双待目前为单 SA。卡 1 VoNR、双卡移动 VoLTE 正常。澳门卡漫游 VoLTE 暂不可用。联通待测 |
| 媒体外放 / 3.5 mm / 铃声 | 可用 | SmartPA I2S3；耳机优先，插入后不外放 |
| 录音 / FM | 可用 | 内置麦 + FM 软环录音 |
| 蓝牙 | 可用 | 开关 / 配对 / A2DP / HFP |
| GNSS | 可用 | MTK 内置 PVT。GPS Test 注册导航电文监听会 HAL abort |
| 传感器 / 振动 | 可用 | sensorhub；AW8624 |
| 视频硬解 / 云游戏 | 可用 | MTK OMX HEVC；`libui_shim` Fence 泄漏已修 |
| 手电筒 / 闪光灯 | 可用 | 快捷开关与拍照闪光 |
| 相机 | 基本可用 | 主摄 / 前摄预览与拍照可用。录像无 60 fps，4K 不可用 |
| 红外 | 可用 | AIDL `ir-service.example` + `consumerir.mt6885` |
| NFC | 可用 | Tag 路径可用。SE / 感应式支付仍关 |
| 指纹 | 不可用 | 未做 |
| 双 NR / EDSDA | 禁止 | 曾损坏 nvdata / 基带 |

---

## 子系统要点与红线

### 显示与图形

- 高刷是硬件 SKU：DTBO `fps-to-90-cmds`，sysfs `support_fps_list:60,90`。Settings 锁 peak 刷新率；60↔90 是完整 modeset。
- 图形栈：OEM A10 `gralloc` / `hwcomposer.mt6885` + AOSP HIDL composer@2.1 / allocator@2.0 / mapper@2.1，`ro.hardware.egl=mali`。
- 触控：THP + gpio-keys。

### USB

- 默认 `persist.sys.usb.config=adb`。刷机后保持 USB 调试，不自动切 MTP，避免重绑丢设备。MTP 需手动切换。
- 刷机后默认打开 `adb root`（`/data/adbroot/enabled=1`）。userdebug 需要 `ro.debuggable=1`。
- Port HAL 只用 Lineage `@1.3 dual_role_usb`。OEM `usb@1.1` 已禁用，否则 `IUsb/default` 丢失会卡住 `UsbService`。

### Wi‑Fi

- Wi‑Fi 亮屏可用。「待机时保持 WLAN 连接」默认开启：息屏关闭 suspend optimization 与 STA power save。关闭该开关后恢复系统默认省电。
- 固件不支持 HW PNO，掉线重连走 Software PNO（`config_wifiSwPnoEnabled`，以及 `device_config put wifi software_pno_enabled true`）。
- 首扫漏 5 GHz：`ro.boot.wificountrycode=CN`，并缩短扫网间隔。
- 热点可用，含 5 GHz。AOSP AIDL hostapd。4.14 无 `close_range`，需 bionic / `TetherController` 修复。Android 17 用 `config_wifi5ghzSupport` 取代旧 `config_wifi_dual_band_support`，缺省 false 会拒绝 5 GHz 热点。`WifiResOverlayOceanM` 已打开该开关，并给出 CN 非 DFS 信道 `36-48,149-165`。

### 蜂窝与基带

现状：移动主卡作默认数据卡时，5G SA / 4G、卡 1 VoNR、双卡移动 VoLTE 可用。双卡双待目前是单 SA。双卡 SA 双待、视频通话未做。联通及其他运营商待测。澳门漫游见下文。

- 双卡 DSDS。移动 VoLTE 的 EIMSCFG / QoS / 音频见 IMS bridge 与补丁说明 `0012` / `0013`。
- 移动主卡为默认数据卡时可驻留 5G SA：`rilj_nr_opt=3`，数据卡 `E5GOPT=7`，副卡仍 `E5GOPT=5`。`nrslot=1` / `nr_sw_slot=1` 表示 SIM1。
- NSA 指示：`libmtk-ril` 不再因 `ECAPABILITY` 失败清 ENDC（`0016`、`blob-patches/`）。
- 开机若 SIM `LOADED` 时副卡仍 `Unknown`，旧脚本会发 `AT+ERAT=4` 把 SA 打回 LTE。现在任一槽已是 NR 时跳过（`0017`）。
- SA 信号：`librilfusion` 按 HIDL 1.4 上送 NR 正值 RSRP/RSRQ（`0018`）；华为 unsol 3106 转到 AOSP `currentSignalStrength_1_4`（`0019`）。
- SA 上 IMS：HIDL 1.4 空 VoPS 时仍允许 home 拉 IMS PDN（`0020`）。卡 1 VoNR 通话保持 SA；未解钳时起呼会 EPS 回落 VoLTE。
- 卡 1 设置页「移动语音网络类型」：CS 未注册时回退驻留 RAT（`0022`）。
- 卡 2 开机选网由 `OceanmCard2BootSelect` 处理。卡 2 移动网 VoLTE 不依赖 NCFG（`0024`）。
- 电信澳卡（45507，漫游 46011）与 CTM（45501，漫游 46001）可驻留 LTE 且 VoPS 可用，但 IMS PDN `AT+EAPNACT=1,"ims","ims",0` 返回 `CME ERROR: 5874`，漫游 VoLTE 暂不可用（`0023`）。不要臆造 5874 的含义。
- NCFG：`CMCC_CN` 的 `EMCFC` 可成功；`TELECOM_CN` 返回 `3,50,5`，modem 未加载。机上 `CTM_MO.bin` 仍是空壳。按运营商判断，不按 slot 锁死：CMCC/CUCC 跳过，电信才发 NCFG。卡 2 加载失败且曾影响卡 1 通话后，`oceanm_ncfg` 已暂停自动启动（`0021`）。

红线：

- **严禁**在 `md1.ready` 下发 `AT+EDSDA`，或写死双 NR `raf`。会写坏 nvdata / 基带，只能刷回库存恢复。
- 仅在 SIM `LOADED` 且 AT 口就绪后下发 `AT+ERAT=4`（`oceanm_erat.sh`），不要等 `boot_completed`。任一槽已是 NR 时不要发，否则会拆掉 SA。
- `init.oceanm_radio_rescue.rc` 保持 DSDS / `nrslot` / `rilj_nr_opt=3`，不锁副卡 `raf`。
- 双卡 LTE 依赖库存 `persist.vendor.radio.mtk_ps2_rat=N/L/W/G` 与 `ro.hw.vendor=hw` / `ro.hw.country=cn`。缺 `ro.hw.country` 时华为 RIL 会把国家当成 `default`，强制 `AT+ERAT=0,0`，副卡只能搜 GSM。
- 不要在开机阶段随意下发 AT。不要 live 手打 `AT+E5GOPT`。

### MTKLogger / CellularPro

- 库存 `emdlogger1` + MDDB（自 `md1img`）+ DebugLoggerUI 已入树，供 CellularPro / NSG。
- ueventd 对 `/dev/ccci*`、`/dev/ttyC*` 是后匹配覆盖，MD 日志节点 `0666` 必须写在通配之后。
- `emdlogger` 按 `md1_postfix`（常见为 `1_unlwctg_n`）从 `/vendor/etc/firmware/catcher_filter_*.bin` 下发 filter。
- 开机若 `mdlog1_config` 为 autostart，log 会在共享存储就绪后迁到 `/data/debuglogger`。此时 CellularPro 下发 `set_storage_path,/data` 会丢掉当前 `muxz.tmp`，并报 `LOGFILE_NOTEXIST`。
- `oceanm_mdlog_boot.sh` 在 `boot_completed` 后把 logger 停回 idle，应用再自行拉起抓 log。DebugLoggerUI 仍可稍后手动开记录。

### 音频与 scrcpy

- 扬声器 / 听筒走数字 I2S3 → SmartPA（`/dev/smartpakit` → `audio_device`）。HAL 为 `audio.primary.oceanm`，策略必须是 generic primary-only。耳机优先，插入后不外放。
- 麦克风须 `Mic_Type=DCC`（ACC 会静音）。内置麦 `Capture_1` + `AIN0`，耳机麦 `AIN1`。
- FM 听音与录音走软环 `Capture_3@48k`。
- scrcpy 音频：AF 读 `/odm/etc/audio_policy_configuration.xml`，`r_submix_audio_policy_configuration.xml` 等 `xi:include` 文件须一并拷入 `odm/etc`。

### 传感器 / GNSS / 振动 / 手电筒

- 传感器：`sensors@1.0` + `/dev/sensorhub`。
- GNSS：关闭 `MNL_Config.xml` 的华为 `ExtPVT`，改用 MTK 内置 PVT。GPS Test 注册导航电文监听会触发 HAL abort。
- 振动：AW8624。
- 手电筒 / 闪光灯：相机 HAL 起来后，快捷开关与拍照闪光可用。

### 相机

- 枚举 5 路。主摄 / 前摄预览与拍照已通。超广角等辅摄未验证，故标「基本可用」。
- 录像无 60 fps，4K 不可用。
- 库存 `bufnum` 曾只在未安装的 proprietary `build.prop`。缺 prop 时 `queryMinBufNum` 会 assert。现已写入 `vendor.prop`，`libmtkcam_pipelinepolicy.so` 对缺省值做兜底，见 `blob-patches/`。
- 另已绕过：vircam FORTIFY、`power@2.0` 空指针。

### 红外 / NFC

- 红外：AOSP AIDL wrapper + 库存 `consumerir.mt6885`（`/dev/irtx`）。HIDL `ir@1.0` 已关。
- NFC：`sn100x` + `/dev/pn544` + `libnfc-nci.conf`。VINTF 禁用 `ISecureElement`；`com.android.se` 保持 disable。须带 AOSP `android.hardware.nfc@1.0/1.1/1.2` vendor 库。blob 已 patchelf `libbase_basename_compat`，并去掉 `secure_element@1.0` DT_NEEDED。
- NFC RC 去掉 oneshot，lazy `disabled`，由 `com.android.nfc` getService 拉起。sepolicy：`sysfs_nfc` + `ctl_stop_prop`。
- 须安装 `nfc.hce.xml` + `nfc.xml`（`nfc.any`，并拷到 `system_ext`）。`nfc.hce.xml` 必须写在 proprietary `filter-out` **之后**，否则 Catalyst 因缺 `FEATURE_NFC_HCE` 会整页隐藏 NFC。
- 正常路径：APEX `persistentWhenFeatureAvailable=nfc.any` → `FLAG_PERSISTENT` → AMS 开机起 `com.android.nfc` → lazy HAL。脏刷 `package_cache` 可能冻住旧的 non-persistent，因此 `post-fs-data` 一次性清 cache。init 里用内联 `sh -c`，不要用 `$var`。
- SE / HCEF / 感应式支付留到后续阶段。

### 媒体 OMX / 云游戏硬解

- 依赖 `android.hardware.media.omx@1.0-service`、`vintf/manifest_media_omx_oceanm.xml`、`libstagefrighthw.so`、`libstagefright_softomx_plugin.so`。
- HEVC 走 `OMX.MTK.VIDEO.DECODER.HEVC`（`media.codec` 32-bit）。`libui_shim` 须同时进入 `/vendor/lib*`，由 `libui_shim_vendor_pull` 拉入。
- **不要拷贝** `vendor/.../libsync.so`。与 system 重复会破坏 linkerconfig，卡在第一屏。
- VCU `0.2.14`：`vpud` 需要 `vpud_native.te`，否则视频解码器会被丢掉。
- HEVC `-1025`：`OmxInfoBuilder.cpp` 为 `OMX.MTK.VIDEO.DECODER.*` 补 Level 5.1/5.2，见 `patches/0004-OmxInfoBuilder-MTK-HEVC-profile-levels.md` 与设备补丁 0202。
- 云游戏 / 硬解卡死：`libMtkOmxVdecEx::WaitFence` 按旧 8 字节 `Fence` ABI 分配，却解析到新 `libui` 的带 vptr `Fence`，fd 写错偏移，`media.codec` 的 `sync_file` 泄漏。修复是 `hardware/lineage/compat/libui/Fence.cpp`（`libui_shim`，设备补丁 0205）按旧 ABI 实现构造 / `wait` / 析构；`libMtkOmxVdecEx` 已 patchelf，使 `libui_shim` 排在 `libui` 之前。说明见 `patches/0011-libui-shim-mtk-omx-fence-abi.md`。
- 排查时可在硬解播放中观察 `media.codec` 的 `anon_inode:sync_file` 数量是否持续上涨。

---

## 内核 4.14 BPF 变通

预置 4.14 无法加载 Android 17 的 `netbpfload`。没有防护时，断网、卸载 App（`UID_REMOVED`）等操作会触发空指针，随后软重启。

| 位置 | 作用 |
|------|------|
| `init.oceanm_apex_diag.rc` / `system_ext` `netd.rc` | 置位 `bpf.progs_loaded=1`，去掉 netd 重启连带 zygote |
| 设备补丁 0207、0223–0225 | BPF / 4.14 全套：Java null-guard、native path-ctor 软失败、netbpfload 去 reboot |
| `patches/0002-...` | 已并入 0207，仅作对照 |
| `patches/BPF_NULL_GUARD_AUDIT.md` | `BpfDump` / `ClatCoordinator` 等空指针审计 |

无真实 eBPF 流量统计。

---

## 已知限制

1. A10 HIDL vendor 跑在 Android 17 上，持续依赖 VINTF / sepolicy / shim 兼容。
2. AVB 为多 vbmeta，bring-up 常用 `--flags 3`。
3. 无 GKI / KernelSU。当前只支持 `userdebug`。刷机后默认打开 USB 调试和 `adb root`。
4. 待做：卡 2 澳门卡漫游 VoLTE（恢复时按运营商下发 NCFG）；视频通话；指纹；双卡 SA 双待；辅摄与 4K / 60 fps 录像。
5. 参考：[hisi-oss](https://github.com/hisi-oss)、[huawei_quirks](https://github.com/berkeley-dev/huawei_quirks)。
