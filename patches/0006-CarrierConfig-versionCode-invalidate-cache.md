# CarrierConfig versionCode 2：让 vendor.xml 覆盖失效旧缓存

`packages/apps/CarrierConfig/AndroidManifest.xml` 的 `versionCode` 从 1 升到 2。

`CarrierConfigLoader` 用 package versionCode 校验 `/data/user_de/0/com.android.phone/files/carrierconfig-*.xml`。OceanM 的 `res/xml/vendor.xml` 已把双卡 `carrier_volte_available/provisioned/vt` 设为 true，并把 VoNR 默认关掉，但 versionCode 一直是 1。userdata 里 Phone0 的 CMCC 缓存停在 2026-12-12，Phone1 缓存停在 2026-12-13，开机只恢复旧缓存，vendor 覆盖进不了生效配置。

刷入 versionCode 2 后，旧缓存因版本不匹配被丢弃，重新读取当前 `vendor.xml`。
