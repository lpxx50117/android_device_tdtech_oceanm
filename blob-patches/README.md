# Binary patches applied to proprietary blobs

Originals kept here for reference; live copies are under
`vendor/tdtech/oceanm/proprietary/`.

| Blob | Patch | Why |
|------|-------|-----|
| `libcameracustom.so` (64) | `FillXmlParamToList` early-return + NOP call sites in `GetSensorInitFuncList` | Missing `/odm/etc/camera/camkit/*.xml` → null sensor-list deref SEGV during provider init |
| `libcam.afhal.so` (64) | `RET` at `SetSTL1CalibDate` / `printL1CalibrationData` | Null laser calib → SEGV before provider comes up |

Re-apply after re-extract: see offsets in this directory's notes or re-diff against these originals.

| `libmtkcam_device3.so` (64) | `RET` at `RegisterHidlService` + `StartVirCamHidlService` | Opening physical camera async-registers Huawei vircam HIDL; missing VINTF → libvircam dtor FORTIFY abort (destroyed mutex) kills HAL → Aperture "设置相机会话时出错" |
| `libvircam.so` (64) | `RegisterVirCamStreamChangeService` returns -1 | Belt-and-suspenders if registration path still runs |

| `libmtkcam_pipelinemodel_session.so` (64) | `PipelineModelSessionBasic` ctor: skip null `power@2.0` IPower | `configureStreams` SEGV when MTK power HAL not registered |

| `libmtkcam_pipelinepolicy.so` (64) | `queryMinBufNum`: `property_get_int32` default `-1` → `8` at `0x94bd4` / `0x94cd4` | Missing `persist.vendor.camera3.pipeline.bufnum.min.{low,high}_ram.*` → assert. Proper fix: props in `device/.../vendor.prop` (stock lived only in uninstalled proprietary `build.prop`). Default-8 is belt-and-suspenders for unknown stream names. |
| `libmtk-ril.so` (64) | `checkNrCapability`: NOP `b.ne` at `0x3f4c64`（原 `54fffc61` → `d503201f`）。`handlePsNetworkStateChanged`: `csinc` at `0x40d5e0` 改为 `mov w8,w8`（原 `1a9f1508` → `2a0803e8`），`endc_capability==0` 时不再把 URC `dcnr_restricted` 强行写成 1。原稿 `libmtk-ril.so.pre-nrslot-endc-gate` | 本机 `AT+ECAPABILITY` 不被 modem 支持，slot0 数组保持 0。`nrslot=1` / `nr_sw_slot=1` 即 SIM1。前者导致 `checkNrCapability==-1` 并清掉 EGREG ENDC；后者把移动卡 URC 里实际为 0 的 `dcnr_restricted` 改成 1，框架报 `NR_STATE_RESTRICTED`。双 5G 分支不改；不写 raf / EDSDA。 |
| `librilfusion.so` (64) | `convertRilSignalStrengthToHal_1_4`：`0x8be84`/`0x8bec4` `negs`→`mov`（ss/csi RSRP），`0x8be9c`/`0x8bedc` `negs`→`mov`（ss/csi RSRQ）。原稿 `librilfusion.so.pre-nr-ss-hidl-positive` | HIDL 1.4 NR 要 HAL 正值，AOSP RILJ 再 flip。库存 fusion 先取负，Serving ssRsrp 变正后被框架打成 UNAVAILABLE，SA 卡 1 显示 0 dBm / 99 asu、状态栏空格。LTE 字段本就不取负。详见 `patches/0018-5g-sa-nr-signal-hidl-sign.md`。 |
| `librilfusion.so` (64) | `currentHwSignalStrength_2_1` 入口 `0xd8874` 尾跳 `radio::currentSignalStrengthInd`（`b` `0xa7b24`）。原稿 `librilfusion.so.pre-aosp-signal-unsol`（已含 0018） | `+ECSQ` 实时 unsol 是华为 3106，只进 HwRadio；AOSP 无该客户端，信号停在上次 poll。3106 与 1009 payload 同为 `0x6c`，改走 HIDL `currentSignalStrength_1_4` 后框架随位置刷新。详见 `patches/0019-signal-strength-unsol-aosp.md`。 |
