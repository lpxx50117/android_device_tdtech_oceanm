# 0011 — libui_shim：MTK OMX Fence ABI 兼容（云游戏 sync_file 泄漏）

## 现象

云游戏（HEVC / `OMX.MTK.VIDEO.DECODER.HEVC`）播一会画面卡死；切前后台最多刷一帧。
`media.codec` 的 `anon_inode:sync_file` FD 约按帧率上涨（~30/s），逼近 soft limit 32768 后
`native_handle_clone` / gralloc import 失败，ACodec `signalError(-22)`，视频面停住。

临时手段：`stop/start mediacodec` 可清空 FD，但会再涨。

## 根因

`libMtkOmxVdecEx.so` 的 `MtkOmxVdec::WaitFence`：

1. `operator new(8)` 分配旧版 `Fence`（`mCount` + `unique_fd`，无 vptr）
2. 调用 `Fence::Fence(int)` / `Fence::wait(int)`
3. 自管 `LightRefBase` 引用计数，析构时对 **offset+4** 做 inlined `unique_fd` 关闭

现代 `libui::Fence` 布局为 `vptr + mCount + unique_fd`，尺寸 > 8。MTK 仍把
`C1Ei`/`wait` 解析到新 `libui`，FD 写到错误偏移，旧布局析构关不到真正的 fence fd →
每帧泄漏一个 `sync_file`。

`libMtkOmxVdecEx` 的 `DT_NEEDED` 已把 `libui_shim.so` 排在 `libui.so` 之前（patchelf），
但 shim 原先只导出空的 `Fence::~Fence`（no-op），未覆盖构造/wait。

## 修复

`hardware/lineage/compat/libui/Fence.cpp`：在 `libui_shim` 中按 **旧 8 字节 ABI** 实现

- `_ZN7android5FenceC1Ei` / `C2Ei`
- `_ZN7android5Fence4waitEi`
- `_ZN7android5FenceD1Ev` / `D2Ev`（真正 close + fdsan）

仅重绑依赖 shim 的 MTK OMX blob；`libstagefright_omx` 等仍从 `libui` 解析新 ABI。

## 验证

1. 热推 `/vendor/lib/libui_shim.so`，`stop/start mediacodec`
2. 云游戏硬解播放中采样：`ls -l /proc/$(pidof media.codec)/fd | grep -c sync_file`
3. 预期：计数随播放基本稳定，不再按帧率单调上涨
4. 通过后清 overlay。`20261219` 镜像已固化，云游戏 / 硬解已人工确认。

## 涉及路径

- `hardware/lineage/compat/libui/Fence.cpp`
- 设备侧：`/vendor/lib/libui_shim.so`（32-bit OMX）
