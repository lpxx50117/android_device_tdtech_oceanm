# WifiRes overlayable: config_wifiStandbyKeepConnectedSupported

## Symptom
WLAN 偏好设置「待机时保持 WLAN 连接」打开后，息屏仍走系统默认 suspend optimization 与 STA power save。`cmd overlay dump` 报：

```
not allowed to overlay resource 'bool/config_wifiStandbyKeepConnectedSupported'
target resource has no overlayable declaration
```

运行时 `config_wifiStandbyKeepConnectedSupported` 保持默认 `false`，`ClientModeImpl.shouldKeepWifiConnectedOnStandby()` 直接返回 false。

## Fix
`packages/modules/Wifi/service/ServiceWifiResources/res/values/overlayable.xml`：把该 bool 列入 `WifiCustomization`。设备 overlay `WifiResOverlayOceanM` 才能把它改成 `true`。

## Verify
刷机后：

```
cmd overlay dump org.lineageos.overlay.tdtech.oceanm.wifi
```

映射里应出现 `bool/config_wifiStandbyKeepConnectedSupported`。息屏日志应走 `setSuspendOptimizationsNative: 4 false`，`iw dev wlan0 get power_save` 为 off。
