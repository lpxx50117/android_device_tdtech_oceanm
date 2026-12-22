#
# Copyright (C) 2025 The LineageOS Project
#
# SPDX-License-Identifier: Apache-2.0
#

DEVICE_PATH := device/tdtech/oceanm

# UFFD GC disabled in lineage_oceanm.mk (must be top product makefile; see
# PRODUCT_ENABLE_UFFD_GC single-value inherit rules). Keep CC/read-barrier.
PRODUCT_ART_USE_READ_BARRIER := true

# Virtual A/B is NOT used; EMUI dynamic partitions without seamless
AB_OTA_UPDATER := false

# Enable updating of APEXes
$(call inherit-product, $(SRC_TARGET_DIR)/product/updatable_apex.mk)

# Project ID Quota
$(call inherit-product, $(SRC_TARGET_DIR)/product/emulated_storage.mk)

# Setup dalvik vm configs
$(call inherit-product, frameworks/native/build/phone-xhdpi-6144-dalvik-heap.mk)

# Boot animation
TARGET_SCREEN_HEIGHT := 2376
TARGET_SCREEN_WIDTH := 1080

# Shipping API
PRODUCT_SHIPPING_API_LEVEL := 29

# Prebuilt EMUI 4.14.141 kernel cannot satisfy A17 FCM kernel configs (expects 4.14.336+)
PRODUCT_OTA_ENFORCE_VINTF_KERNEL_REQUIREMENTS := false

# Dynamic partitions
PRODUCT_USE_DYNAMIC_PARTITIONS := true
PRODUCT_BUILD_SUPER_PARTITION := false

# Soong namespaces
PRODUCT_SOONG_NAMESPACES += \
    $(DEVICE_PATH) \
    hardware/mediatek

# Overlays
PRODUCT_ENFORCE_RRO_TARGETS := *
PRODUCT_PACKAGES += \
    FrameworksResOverlayOceanM \
    SettingsResOverlayOceanM \
    SettingsProviderOverlayOceanM \
    TelephonyResOverlayOceanM \
    WifiResOverlayOceanM

# MTK MD logger (CellularPro / NSG / DebugLoggerUI)
PRODUCT_PACKAGES += \
    emdlogger \
    libccci_util_sys \
    libmdloggerrecycle \
    DebugLoggerUI


# Fstab / init
# Device fstab must win over proprietary stock fstab (no logical entries).
PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/rootdir/etc/fstab.mt6885:$(TARGET_COPY_OUT_RAMDISK)/fstab.mt6885 \
    $(DEVICE_PATH)/rootdir/etc/fstab.mt6889:$(TARGET_COPY_OUT_RAMDISK)/fstab.mt6889 \
    $(DEVICE_PATH)/rootdir/etc/fstab.mt6885:$(TARGET_COPY_OUT_VENDOR)/etc/fstab.mt6885 \
    $(DEVICE_PATH)/rootdir/etc/fstab.mt6889:$(TARGET_COPY_OUT_VENDOR)/etc/fstab.mt6889 \
    $(DEVICE_PATH)/rootdir/etc/init.oceanm.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.oceanm.rc \
    $(DEVICE_PATH)/rootdir/etc/init.oceanm_usb.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.oceanm_usb.rc \
    $(DEVICE_PATH)/rootdir/bin/oceanm_usb_adb_keep.sh:$(TARGET_COPY_OUT_VENDOR)/bin/oceanm_usb_adb_keep.sh \
    $(DEVICE_PATH)/rootdir/bin/oceanm_usb_desktop.sh:$(TARGET_COPY_OUT_VENDOR)/bin/oceanm_usb_desktop.sh \
    $(DEVICE_PATH)/rootdir/etc/init.manufacture.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.manufacture.rc \
    $(DEVICE_PATH)/rootdir/etc/init.tee.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.tee.rc \
    $(DEVICE_PATH)/rootdir/etc/android.hardware.keymaster@3.0-service.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/android.hardware.keymaster@3.0-service.rc \
    $(DEVICE_PATH)/rootdir/etc/ueventd.oceanm.rc:$(TARGET_COPY_OUT_VENDOR)/etc/ueventd.rc \
    $(DEVICE_PATH)/rootdir/etc/keystore2.rc:$(TARGET_COPY_OUT_SYSTEM_EXT)/etc/init/keystore2.rc \
    $(DEVICE_PATH)/rootdir/etc/init.keystore_bringup.rc:$(TARGET_COPY_OUT_SYSTEM_EXT)/etc/init/init.keystore_bringup.rc \
    $(DEVICE_PATH)/rootdir/etc/init.oceanm_apex_diag.rc:$(TARGET_COPY_OUT_SYSTEM_EXT)/etc/init/init.oceanm_apex_diag.rc \
    $(DEVICE_PATH)/rootdir/etc/oceanm_odsign_stub.sh:$(TARGET_COPY_OUT_SYSTEM_EXT)/etc/oceanm_odsign_stub.sh \
    $(DEVICE_PATH)/rootdir/etc/oceanm_usb_nudge.sh:$(TARGET_COPY_OUT_SYSTEM_EXT)/etc/oceanm_usb_nudge.sh \
    $(DEVICE_PATH)/rootdir/etc/oceanm_adb_root_default.sh:$(TARGET_COPY_OUT_SYSTEM_EXT)/etc/oceanm_adb_root_default.sh \
    $(DEVICE_PATH)/rootdir/etc/oceanm_ld.config.txt:$(TARGET_COPY_OUT_SYSTEM_EXT)/etc/oceanm_ld.config.txt \
    $(DEVICE_PATH)/rootdir/etc/odsign.rc:$(TARGET_COPY_OUT_SYSTEM_EXT)/etc/init/odsign.rc \
    $(DEVICE_PATH)/rootdir/etc/netd.rc:$(TARGET_COPY_OUT_SYSTEM_EXT)/etc/init/netd.rc

# Permissions (baseline)
PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/android.hardware.audio.low_latency.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.audio.low_latency.xml \
    frameworks/native/data/etc/android.hardware.bluetooth.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.bluetooth.xml \
    frameworks/native/data/etc/android.hardware.bluetooth_le.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.bluetooth_le.xml \
    frameworks/native/data/etc/android.hardware.camera.flash-autofocus.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.flash-autofocus.xml \
    frameworks/native/data/etc/android.hardware.camera.front.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.front.xml \
    frameworks/native/data/etc/android.hardware.camera.full.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.full.xml \
    frameworks/native/data/etc/android.hardware.camera.raw.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.raw.xml \
    frameworks/native/data/etc/android.hardware.consumerir.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.consumerir.xml \
    frameworks/native/data/etc/android.hardware.fingerprint.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.fingerprint.xml \
    frameworks/native/data/etc/android.hardware.location.gps.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.location.gps.xml \
    frameworks/native/data/etc/android.hardware.opengles.aep.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.opengles.aep.xml \
    frameworks/native/data/etc/android.hardware.sensor.accelerometer.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.accelerometer.xml \
    frameworks/native/data/etc/android.hardware.sensor.compass.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.compass.xml \
    frameworks/native/data/etc/android.hardware.sensor.gyroscope.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.gyroscope.xml \
    frameworks/native/data/etc/android.hardware.sensor.light.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.light.xml \
    frameworks/native/data/etc/android.hardware.sensor.proximity.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.proximity.xml \
    frameworks/native/data/etc/android.hardware.sensor.stepcounter.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.stepcounter.xml \
    frameworks/native/data/etc/android.hardware.sensor.stepdetector.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.stepdetector.xml \
    frameworks/native/data/etc/android.hardware.telephony.cdma.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.telephony.cdma.xml \
    frameworks/native/data/etc/android.hardware.telephony.gsm.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.telephony.gsm.xml \
    frameworks/native/data/etc/android.hardware.telephony.ims.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.telephony.ims.xml \
    frameworks/native/data/etc/android.hardware.touchscreen.multitouch.jazzhand.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.touchscreen.multitouch.jazzhand.xml \
    frameworks/native/data/etc/android.hardware.usb.accessory.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.usb.accessory.xml \
    frameworks/native/data/etc/android.hardware.usb.host.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.usb.host.xml \
    frameworks/native/data/etc/android.hardware.vulkan.compute-0.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.vulkan.compute-0.xml \
    frameworks/native/data/etc/android.hardware.vulkan.level-1.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.vulkan.level-1.xml \
    frameworks/native/data/etc/android.hardware.vulkan.version-1_1.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.vulkan.version-1_1.xml \
    frameworks/native/data/etc/android.hardware.wifi.direct.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.direct.xml \
    frameworks/native/data/etc/android.hardware.wifi.passpoint.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.passpoint.xml \
    frameworks/native/data/etc/android.hardware.wifi.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.xml \
    frameworks/native/data/etc/android.software.device_admin.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.device_admin.xml \
    frameworks/native/data/etc/android.software.ipsec_tunnels.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.ipsec_tunnels.xml \
    frameworks/native/data/etc/android.software.managed_users.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.managed_users.xml \
    frameworks/native/data/etc/android.software.midi.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.midi.xml \
    frameworks/native/data/etc/android.software.opengles.deqp.level-2020-03-01.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.opengles.deqp.level-2020-03-01.xml \
    frameworks/native/data/etc/android.software.verified_boot.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.verified_boot.xml \
    frameworks/native/data/etc/android.software.vulkan.deqp.level-2020-03-01.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.vulkan.deqp.level-2020-03-01.xml \
    frameworks/native/data/etc/handheld_core_hardware.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/handheld_core_hardware.xml \
    frameworks/native/data/etc/android.hardware.nfc.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.nfc.xml \
    frameworks/native/data/etc/android.hardware.nfc.xml:$(TARGET_COPY_OUT_SYSTEM_EXT)/etc/permissions/android.hardware.nfc.xml
# nfc.hce.xml is re-added AFTER the proprietary filter-out (stock hce.xml is
# stripped there). Copying it here would be dropped by that same filter.
# Settings Catalyst hides the NFC page unless FEATURE_NFC_HCE is present.
# Also ship nfc.xml on system_ext so apex parse can see nfc.any early enough
# for FLAG_PERSISTENT (vendor-only features are often too late).
# HCEF/mifare + SE services stay filtered for first-enable (tag read only).

# Health: real sysfs + UI_SOC/voltage SoC; needs fuelgauged labeled to start.
PRODUCT_PACKAGES += \
    android.hardware.health-service.oceanm \
    android.hardware.health-service.oceanm_recovery

# OEM media.omx was conflict-skipped; without IOmx::createInputSurface, scrcpy's
# MediaCodec surface-input path NPEs in CCodec::createInputSurface. Ship AOSP OMX
# service so CreateOmxInputSurface() works (software C2 encoder can still encode).
# VINTF: vintf/manifest_media_omx_oceanm.xml. Plugin: stock libstagefrighthw
# (loads libMtkOmxCore → OMX.MTK.*); without it MediaCodecList is soft-C2 only.
PRODUCT_PACKAGES += \
    android.hardware.media.omx@1.0-service \
    libui_shim \
    libui_shim_vendor_pull

# Stock libMtkOmxVdecEx needs A10 GraphicBufferMapper::lock symbol → libui_shim.
# Blobs are patchelf'd to DT_NEEDED libui_shim.so (see tools/patch_omx_ui_shim.sh).
# libui_shim alone installs system_ext only; libui_shim_vendor_pull forces /vendor/lib*.
# Do NOT ship vendor libsync.so — duplicates system libsync and crashes linkerconfig
# (provides 'libsync.so'), which then loops audio.service and sticks at first screen.
# VdecEx NEEDED libsync is satisfied via system lib through linker namespace.

PRODUCT_COPY_FILES += \
    vendor/tdtech/oceanm/proprietary/vendor/lib/libstagefrighthw.so:$(TARGET_COPY_OUT_VENDOR)/lib/libstagefrighthw.so \
    vendor/tdtech/oceanm/proprietary/vendor/lib64/libstagefrighthw.so:$(TARGET_COPY_OUT_VENDOR)/lib64/libstagefrighthw.so \
    vendor/tdtech/oceanm/proprietary/vendor/lib/libstagefright_softomx_plugin.so:$(TARGET_COPY_OUT_VENDOR)/lib/libstagefright_softomx_plugin.so

# Display: OEM composer/allocator were conflict-skipped; ship AOSP HIDL stack.
# allocator@2.0-service is defaultPassthrough — needs @2.0-impl or it aborts.
# mapper@2.0-impl-2.1 + VINTF passthrough entry required for GraphicBufferMapper.
PRODUCT_PACKAGES += \
    android.hardware.graphics.composer@2.1-service \
    android.hardware.graphics.allocator@2.0-service \
    android.hardware.graphics.allocator@2.0-impl \
    android.hardware.graphics.mapper@2.0-impl-2.1 \
    libhwc2on1adapter \
    libhwc2onfbadapter

# OEM memtrack@1.0-impl Scudo-aborts on A17; use AOSP AIDL stub instead.
# RC override is applied AFTER oceanm-vendor.mk inherit (see bottom).
PRODUCT_PACKAGES += \
    android.hardware.memtrack-service.example

# Keystore / FBE — stock keymaster@3.0 binary missing; use AOSP C++ software
# KeyMint (file_contexts already labels this path as hal_keymint_default_exec).
PRODUCT_PACKAGES += \
    android.hardware.security.keymint-service

# HintManagerService needs AIDL IPower/default (getSupportInfo). OEM only has
# Huawei/MTK HIDL power; without this, system_server NPEs in HintManagerService.
PRODUCT_PACKAGES += \
    android.hardware.power-service.example

# Lights: AOSP example HAL does not touch /sys/class/leds/lcd-backlight —
# after power-key blank the panel never re-lights (PM awake, backlight=0).
# Lineage AIDL lights writes lcd-backlight sysfs (MTK path).
# Sensors: AOSP @1.0 wrapper over stock libhardware sensors.default.so (/dev/sensorhub).
PRODUCT_PACKAGES += \
    android.hardware.light-service.lineage \
    android.hardware.sensors@1.0-service \
    android.hardware.sensors@1.0-impl \
    android.hardware.power.stats-service.example

# USB Port HAL: status-bar USB prefs need DATA_ROLE_DEVICE from IUsb.
# OEM mediatek@1.1 binary is unlabeled/unstarted (usb_hal_version=-2); ship
# Lineage dual_role_usb over /sys/class/dual_role_usb (TCPC present on M40).
PRODUCT_PACKAGES += \
    android.hardware.usb@1.3-service.dual_role_usb

# NFC first-enable: sn100x INfc only. SE stays filtered + VINTF-disabled
# (manifest_nfc_oceanm.xml + patched odm vintf) to avoid hwservicemanager storm.
# Huawei nfc@1.0-service stays filtered — sn100x already registers IHWNfc/INxpNfc.

# Audio: AOSP audio@7.1 + tinyalsa oceanm primary (OEM mt6885 A10 HAL ABI-breaks
# on A17: TypeConverter/power HIDL — do NOT load audio.primary.mt6885).
PRODUCT_PACKAGES += \
    android.hardware.audio.service \
    android.hardware.audio@7.1-impl \
    android.hardware.audio.effect@7.0-impl \
    audio.primary.oceanm \
    audio.bluetooth.default \
    audio.r_submix.default \
    audio.usb.default \
    android.hardware.bluetooth.audio-impl \
    tinymix \
    tinyplay \
    FMRadio

# AW8624 LED sysfs HAL (IVibrator + IVibratorManager). Boot-safe: no sync
# ram_update, sysfs-only (no /dev/haptics) until click quality verified.
PRODUCT_PACKAGES += \
    android.hardware.vibrator-service.oceanm

# Kernel request_firmware("aw8624_haptic.bin") looks under */firmware, NOT
# odm/etc/firmware. Without this, RAM waveforms are empty → audible hiss.
PRODUCT_COPY_FILES += \
    vendor/tdtech/oceanm/proprietary/odm/etc/firmware/aw8624_haptic.bin:$(TARGET_COPY_OUT_VENDOR)/firmware/aw8624_haptic.bin \
    vendor/tdtech/oceanm/proprietary/odm/etc/firmware/aw8624_haptic.bin:$(TARGET_COPY_OUT_ODM)/firmware/aw8624_haptic.bin \
    vendor/tdtech/oceanm/proprietary/odm/etc/firmware/aw8624_rtp.bin:$(TARGET_COPY_OUT_VENDOR)/firmware/aw8624_rtp.bin \
    vendor/tdtech/oceanm/proprietary/odm/etc/firmware/aw8624_osc_rtp_24K_5s.bin:$(TARGET_COPY_OUT_VENDOR)/firmware/aw8624_osc_rtp_24K_5s.bin

PRODUCT_COPY_FILES += \
    frameworks/av/services/audiopolicy/config/audio_policy_configuration_generic.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_policy_configuration.xml \
    frameworks/av/services/audiopolicy/config/a2dp_audio_policy_configuration_7_0.xml:$(TARGET_COPY_OUT_VENDOR)/etc/a2dp_audio_policy_configuration.xml \
    frameworks/av/services/audiopolicy/config/audio_policy_volumes.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_policy_volumes.xml \
    frameworks/av/services/audiopolicy/config/bluetooth_audio_policy_configuration_7_0.xml:$(TARGET_COPY_OUT_VENDOR)/etc/bluetooth_audio_policy_configuration.xml \
    frameworks/av/services/audiopolicy/config/default_volume_tables.xml:$(TARGET_COPY_OUT_VENDOR)/etc/default_volume_tables.xml \
    frameworks/av/services/audiopolicy/config/r_submix_audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/r_submix_audio_policy_configuration.xml \
    frameworks/av/services/audiopolicy/config/usb_audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/usb_audio_policy_configuration.xml

# Keylayout (POWER WAKE — physical keys must wake after auto-off; scrcpy bypasses)
PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/configs/keylayout/gpio-keys.kl:$(TARGET_COPY_OUT_VENDOR)/usr/keylayout/gpio-keys.kl \
    $(DEVICE_PATH)/configs/keylayout/mtk-kpd.kl:$(TARGET_COPY_OUT_VENDOR)/usr/keylayout/mtk-kpd.kl \
    $(DEVICE_PATH)/configs/keylayout/input_mt_wrapper.kl:$(TARGET_COPY_OUT_VENDOR)/usr/keylayout/input_mt_wrapper.kl

# AOSP wpa (OEM blob was conflict-skipped; init.connectivity.rc expects vendor path)
# oceanm_wifi_hidl_deps pulls vendor copies of wifi@1.0–1.3 (system/apex alone is
# not visible to the OEM wifi_ext vendor binary).
PRODUCT_PACKAGES += \
    wpa_supplicant \
    wpa_cli \
    hostapd \
    wlan_assistant \
    oceanm_wifi_hidl_deps \
    oceanm_bt_gnss_hidl_deps \
    oceanm_mnld_hidl_deps \
    oceanm_camera_hidl_deps \
    libbase_basename_compat \
    libxcollie \
    libhiview

# Stock Camera provider impl — listed in proprietary-files but never emitted
# into vendor Android.bp / PRODUCT_PACKAGES (setup-makefiles gap). Without it
# camerahalserver cannot get a passthrough ICameraProvider/internal/0.
PRODUCT_COPY_FILES += \
    vendor/tdtech/oceanm/proprietary/vendor/lib64/hw/android.hardware.camera.provider@2.4-impl-mediatek.so:$(TARGET_COPY_OUT_VENDOR)/lib64/hw/android.hardware.camera.provider@2.4-impl-mediatek.so

# Camkit module list (stock XMLs never extracted). Empty stub stops
# CamKitXml FILE_NOT_FOUND; sensor init still comes from product SO.
PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/configs/camera/camkit/CameraModuleList.xml:$(TARGET_COPY_OUT_ODM)/etc/camera/camkit/CameraModuleList.xml

# System-built Camera HIDL 3.3–3.5 + libexif into vendor ns (stock HAL DT_NEED).
# Also listed in oceanm_camera_hidl_deps shared_libs; COPY_FILES is belt-and-suspenders.
PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/prebuilts/camera-vendor-libs/libexif.so:$(TARGET_COPY_OUT_VENDOR)/lib64/libexif.so \
    $(DEVICE_PATH)/prebuilts/camera-vendor-libs/android.hardware.camera.device@3.3.so:$(TARGET_COPY_OUT_VENDOR)/lib64/android.hardware.camera.device@3.3.so \
    $(DEVICE_PATH)/prebuilts/camera-vendor-libs/android.hardware.camera.device@3.4.so:$(TARGET_COPY_OUT_VENDOR)/lib64/android.hardware.camera.device@3.4.so \
    $(DEVICE_PATH)/prebuilts/camera-vendor-libs/android.hardware.camera.device@3.5.so:$(TARGET_COPY_OUT_VENDOR)/lib64/android.hardware.camera.device@3.5.so

# OEM libwifi-hal (Huawei HwWifi* symbols). aosp-conflict skipped the prebuilt so
# Soong installed a tiny AOSP stub — wifi@1.2-service cannot resolve HwWifi*.
# Service is 64-bit only; no proprietary vendor/lib/libwifi-hal.so.
PRODUCT_COPY_FILES += \
    vendor/tdtech/oceanm/proprietary/vendor/lib64/libwifi-hal.so:$(TARGET_COPY_OUT_VENDOR)/lib64/libwifi-hal.so

# MTK GPS "libmnl" (AGPS/EPO/BEE) — name collision with AOSP netlink libmnl
# (external/libmnl, vendor_available). aosp-conflict drops the Soong module;
# force-install the stock 32-bit blob for mnld (DT_NEEDED libmnl.so).
# Compat: API28 ident, only NEEDED libc++/libc/libm/libdl, LIBC+LIBC_N — OK on A17.
PRODUCT_COPY_FILES += \
    vendor/tdtech/oceanm/proprietary/vendor/lib/libmnl.so:$(TARGET_COPY_OUT_VENDOR)/lib/libmnl.so

# Stock libcurl (7.64.1, API29) for 32-bit mnld. Not in proprietary-files /
# vendor Android.bp (would collide with external/curl). Vendor BoringSSL on
# device exports the OpenSSL 1.0-style symbols this blob imports.
PRODUCT_COPY_FILES += \
    vendor/tdtech/oceanm/proprietary/vendor/lib/libcurl.so:$(TARGET_COPY_OUT_VENDOR)/lib/libcurl.so

# Do NOT COPY_FILES stock android.frameworks.sensorservice@1.0.so (API29): it
# still DT_NEEDs libhidltransport/libhwbinder. Prefer A17 stubs via
# oceanm_mnld_hidl_deps (sensorservice@1.0 + sensors@1.0, vendor 32-bit).

# Mali GLES DT_NEEDED libion_mtk.so — Soong stub in hardware/mediatek never
# landed in the vendor image; force-install the OEM blob for OceanM.
PRODUCT_COPY_FILES += \
    vendor/tdtech/oceanm/proprietary/vendor/lib64/libion_mtk.so:$(TARGET_COPY_OUT_VENDOR)/lib64/libion_mtk.so \
    vendor/tdtech/oceanm/proprietary/vendor/lib/libion_mtk.so:$(TARGET_COPY_OUT_VENDOR)/lib/libion_mtk.so

# configstore@1.1-service DT_NEEDED these, but the prebuilt binary's Android.bp
# omits them from shared_libs so they never install.
PRODUCT_COPY_FILES += \
    vendor/tdtech/oceanm/proprietary/vendor/lib64/android.hardware.configstore@1.0.so:$(TARGET_COPY_OUT_VENDOR)/lib64/android.hardware.configstore@1.0.so \
    vendor/tdtech/oceanm/proprietary/vendor/lib/android.hardware.configstore@1.0.so:$(TARGET_COPY_OUT_VENDOR)/lib/android.hardware.configstore@1.0.so \
    vendor/tdtech/oceanm/proprietary/vendor/lib64/android.hardware.configstore@1.1.so:$(TARGET_COPY_OUT_VENDOR)/lib64/android.hardware.configstore@1.1.so \
    vendor/tdtech/oceanm/proprietary/vendor/lib/android.hardware.configstore@1.1.so:$(TARGET_COPY_OUT_VENDOR)/lib/android.hardware.configstore@1.1.so

# audio.primary.mt6885 DT_NEEDED; interface lib skipped via aosp-conflict list.
PRODUCT_COPY_FILES += \
    vendor/tdtech/oceanm/proprietary/vendor/lib64/vendor.mediatek.hardware.mtkpower@1.0.so:$(TARGET_COPY_OUT_VENDOR)/lib64/vendor.mediatek.hardware.mtkpower@1.0.so \
    vendor/tdtech/oceanm/proprietary/vendor/lib/vendor.mediatek.hardware.mtkpower@1.0.so:$(TARGET_COPY_OUT_VENDOR)/lib/vendor.mediatek.hardware.mtkpower@1.0.so

# Inherit proprietary
$(call inherit-product, vendor/tdtech/oceanm/oceanm-vendor.mk)

# OEM memtrack@1.0 Scudo-aborts on A17. Drop packages + rc entirely; AOSP AIDL
# stub is already in PRODUCT_PACKAGES above. (COPY_FILES-only override lost to
# incremental out/ stale install — remove the modules so nothing starts them.)
PRODUCT_PACKAGES := $(filter-out \
    android.hardware.memtrack@1.0-service \
    android.hardware.memtrack@1.0-impl \
    memtrack.mt6885 \
    android.hardware.audio@5.0-service-mediatek \
    android.hardware.audio@5.0-impl-mediatek \
    audio.primary.mt6885 \
    android.hardware.vibrator-service.mediatek \
    vendor.huawei.hardware.hwvibrator@1.1-service \
    vendor.huawei.hardware.hwvibrator@1.1-impl \
    vendor.huawei.hardware.nfc@1.0-service \
    vendor.huawei.hardware.nfc@1.0-impl \
    android.hardware.secure_element@1.0-service-mediatek \
    NfcNci \
    NQNfcNci \
    Tag \
    com.android.nfc_extras \
    SecureElement \
    android.hardware.usb@1.1-service-mediatek \
    ,$(PRODUCT_PACKAGES))
# Explicit: SN100 NFC HAL only (SE deferred).
# aosp-conflict dropped OEM android.hardware.nfc@1.x interface .so — ship AOSP
# vendor HIDL stubs or sn100x fails: CANNOT LINK ... nfc@1.0.so not found.
PRODUCT_PACKAGES += \
    android.hardware.nfc@1.2-service.sn100x \
    android.hardware.nfc@1.0 \
    android.hardware.nfc@1.1 \
    android.hardware.nfc@1.2
# GNU make filter-out: only the FIRST % is a wildcard. Patterns like
# "%foo.rc:%" never match (second % is literal) — stock cccimdinit kept winning.
PRODUCT_COPY_FILES := $(filter-out \
    %/etc/init/android.hardware.memtrack@1.0-service.rc \
    %/etc/init/android.hardware.audio@5.0-service-mediatek.rc \
    %/etc/init/android.hardware.bluetooth@1.0-service-mediatek.rc \
    %/etc/init/android.hardware.gnss@2.0-service-mediatek.rc \
    %/etc/init/android.hardware.usb@1.1-service-mediatek.rc \
    %/bin/hw/android.hardware.usb@1.1-service-mediatek \
    %/bin/hw/android.hardware.usb@1.1-service-mediatek: \
    %android.hardware.usb@1.1-service-mediatek \
    %android.hardware.usb@1.1-service-mediatek.rc \
    %/etc/init/android.hardware.ir@1.0-service.rc \
    %/etc/init/init.odm.rc \
    %/etc/init/android.hardware.configstore@1.1-service.rc \
    %/etc/init/fuelgauged_nvram_init.rc \
    %/etc/init/nvram_daemon.rc \
    %/etc/init/init.cccimdinit.rc \
    %/etc/init/init.cccifsd.rc \
    %/etc/init/mtkrild.rc \
    %/etc/init/wlan_assistant.rc \
    %/etc/init/vendor.huawei.hardware.wifi@1.2-service.rc \
    %/etc/init/vendor.huawei.hardware.hwvibrator@1.1-service.rc \
    %/etc/init/vendor.huawei.hardware.nfc@1.0-service.rc \
    %/etc/init/android.hardware.secure_element@1.0-service-mediatek.rc \
    %/etc/permissions/android.hardware.nfc.hce.xml \
    %/etc/permissions/android.hardware.nfc.hcef.xml \
    %/etc/permissions/com.nxp.mifare.xml \
    %/etc/audio_policy_configuration.xml \
    %/etc/audio/audio_policy_configuration.xml \
    %/etc/audio_effects.xml \
    %/etc/MNL_Config.xml \
    ,$(PRODUCT_COPY_FILES))
# After vendor mk: overrides that must win over proprietary COPY_FILES.
# NVRAM: use a *new* RC filename + init "override" — same-path COPY_FILES
# uniquify kept stock nvram_daemon.rc and ignored our earlier replacement.
PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/configs/MNL_Config.xml:$(TARGET_COPY_OUT_VENDOR)/etc/MNL_Config.xml \
    $(DEVICE_PATH)/rootdir/etc/fuelgauged_nvram_init.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/fuelgauged_nvram_init.rc \
    $(DEVICE_PATH)/rootdir/bin/oceanm_fuelgauged_nvram.sh:$(TARGET_COPY_OUT_VENDOR)/bin/oceanm_fuelgauged_nvram.sh \
    $(DEVICE_PATH)/rootdir/etc/init.oceanm_nvram_daemon.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.oceanm_nvram_daemon.rc \
    $(DEVICE_PATH)/rootdir/bin/oceanm_nvram_daemon.sh:$(TARGET_COPY_OUT_VENDOR)/bin/oceanm_nvram_daemon.sh \
    $(DEVICE_PATH)/rootdir/etc/init.oceanm_cccimdinit.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.oceanm_cccimdinit.rc \
    $(DEVICE_PATH)/rootdir/etc/init.oceanm_cccimdinit.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.cccimdinit.rc \
    $(DEVICE_PATH)/rootdir/bin/oceanm_ccci_mdinit.sh:$(TARGET_COPY_OUT_VENDOR)/bin/oceanm_ccci_mdinit.sh \
    $(DEVICE_PATH)/rootdir/etc/init.oceanm_cccifsd.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.oceanm_cccifsd.rc \
    $(DEVICE_PATH)/rootdir/bin/oceanm_ccci_fsd.sh:$(TARGET_COPY_OUT_VENDOR)/bin/oceanm_ccci_fsd.sh \
    $(DEVICE_PATH)/rootdir/etc/init.oceanm_mtkrild.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.oceanm_mtkrild.rc \
    $(DEVICE_PATH)/rootdir/etc/init.oceanm_mtkrild.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/mtkrild.rc \
    $(DEVICE_PATH)/rootdir/bin/oceanm_mtkfusionrild.sh:$(TARGET_COPY_OUT_VENDOR)/bin/oceanm_mtkfusionrild.sh \
    $(DEVICE_PATH)/rootdir/etc/init.oceanm_radio_rescue.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.oceanm_radio_rescue.rc \
    $(DEVICE_PATH)/rootdir/etc/init.oceanm_data_sub_rescue.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.oceanm_data_sub_rescue.rc \
    $(DEVICE_PATH)/rootdir/bin/oceanm_data_sub_rescue.sh:$(TARGET_COPY_OUT_VENDOR)/bin/oceanm_data_sub_rescue.sh \
    $(DEVICE_PATH)/rootdir/etc/init.oceanm_erat.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/init.oceanm_erat.rc \
    $(DEVICE_PATH)/rootdir/bin/oceanm_erat.sh:$(TARGET_COPY_OUT_VENDOR)/bin/oceanm_erat.sh \
    $(DEVICE_PATH)/rootdir/bin/oceanm_refresh_rate.sh:$(TARGET_COPY_OUT_VENDOR)/bin/oceanm_refresh_rate.sh \
    $(DEVICE_PATH)/rootdir/bin/oceanm_mdlog_boot.sh:$(TARGET_COPY_OUT_VENDOR)/bin/oceanm_mdlog_boot.sh \
    $(DEVICE_PATH)/prebuilts/lib64/libmtkutils.so:$(TARGET_COPY_OUT_VENDOR)/lib64/oceanm_ril/libmtkutils.so \
    $(DEVICE_PATH)/prebuilts/lib64/libsysenv.so:$(TARGET_COPY_OUT_VENDOR)/lib64/oceanm_ril/libsysenv.so \
    $(DEVICE_PATH)/rootdir/etc/oceanm_wifi_nvram_inject.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/oceanm_wifi_nvram_inject.rc \
    $(DEVICE_PATH)/rootdir/bin/oceanm_wifi_nvram_inject.sh:$(TARGET_COPY_OUT_VENDOR)/bin/oceanm_wifi_nvram_inject.sh \
    $(DEVICE_PATH)/rootdir/etc/vendor.huawei.hardware.wifi@1.2-service.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/vendor.huawei.hardware.wifi@1.2-service.rc \
    external/wpa_supplicant_8/wpa_supplicant/aidl/android.hardware.wifi.supplicant-service.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/android.hardware.wifi.supplicant-service.rc \
    frameworks/native/data/etc/android.hardware.nfc.hce.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.nfc.hce.xml

# radio@1.x for vendor: declared on librilfusion shared_libs (vendor/tdtech/oceanm
# Android.bp) so Soong installs AOSP HIDL vendor variants — no prebuilt/COPY.
# ConsumerIr: A17 framework needs AIDL IConsumerIr. Keep OEM consumerir.mt6885
# (opens /dev/irtx) and wrap it with AOSP android.hardware.ir-service.example.
# Drop HIDL ir@1.0 service/impl so odm cannot start the crash-loop path.
PRODUCT_PACKAGES := $(filter-out \
    android.hardware.ir@1.0-service \
    android.hardware.ir@1.0-impl \
    ,$(PRODUCT_PACKAGES))
PRODUCT_PACKAGES += \
    android.hardware.ir-service.example
# Same-path COPY_FILES after vendor inherit: last dest wins (filter-out alone does
# not drop extract-utils ProductCopyFiles / ProductPackages in this tree).
PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/rootdir/etc/init.odm.rc:$(TARGET_COPY_OUT_ODM)/etc/init/init.odm.rc \
    vendor/tdtech/oceanm/proprietary/odm/etc/libnfc-nci-sn110.conf:$(TARGET_COPY_OUT_ODM)/etc/libnfc-nci.conf \
    $(DEVICE_PATH)/rootdir/etc/android.hardware.memtrack@1.0-service.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/android.hardware.memtrack@1.0-service.rc \
    $(DEVICE_PATH)/rootdir/etc/android.hardware.audio@5.0-service-mediatek.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/android.hardware.audio@5.0-service-mediatek.rc \
    $(DEVICE_PATH)/rootdir/etc/vendor.huawei.hardware.hwvibrator@1.1-service.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/vendor.huawei.hardware.hwvibrator@1.1-service.rc \
    $(DEVICE_PATH)/rootdir/etc/android.hardware.bluetooth@1.0-service-mediatek.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/android.hardware.bluetooth@1.0-service-mediatek.rc \
    $(DEVICE_PATH)/rootdir/etc/android.hardware.gnss@2.0-service-mediatek.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/android.hardware.gnss@2.0-service-mediatek.rc \
    $(DEVICE_PATH)/rootdir/etc/android.hardware.ir@1.0-service.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/android.hardware.ir@1.0-service.rc \
    $(DEVICE_PATH)/rootdir/etc/android.hardware.configstore@1.1-service.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/android.hardware.configstore@1.1-service.rc \
    frameworks/av/services/audiopolicy/config/audio_policy_configuration_generic.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_policy_configuration.xml \
    $(DEVICE_PATH)/audio/primary_audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/primary_audio_policy_configuration.xml \
    frameworks/av/services/audiopolicy/config/surround_sound_configuration_5_0.xml:$(TARGET_COPY_OUT_VENDOR)/etc/surround_sound_configuration_5_0.xml \
    frameworks/av/media/libeffects/data/audio_effects.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_effects.xml \
    frameworks/av/media/libeffects/data/audio_effects.xml:$(TARGET_COPY_OUT_ODM)/etc/audio_effects.xml \
    frameworks/av/services/audiopolicy/config/audio_policy_configuration_generic.xml:$(TARGET_COPY_OUT_ODM)/etc/audio_policy_configuration.xml \
    $(DEVICE_PATH)/audio/primary_audio_policy_configuration.xml:$(TARGET_COPY_OUT_ODM)/etc/primary_audio_policy_configuration.xml \
    frameworks/av/services/audiopolicy/config/audio_policy_configuration_generic.xml:$(TARGET_COPY_OUT_ODM)/etc/audio/audio_policy_configuration.xml \
    $(DEVICE_PATH)/audio/primary_audio_policy_configuration.xml:$(TARGET_COPY_OUT_ODM)/etc/audio/primary_audio_policy_configuration.xml \
    frameworks/av/services/audiopolicy/config/r_submix_audio_policy_configuration.xml:$(TARGET_COPY_OUT_ODM)/etc/r_submix_audio_policy_configuration.xml \
    frameworks/av/services/audiopolicy/config/usb_audio_policy_configuration.xml:$(TARGET_COPY_OUT_ODM)/etc/usb_audio_policy_configuration.xml \
    frameworks/av/services/audiopolicy/config/bluetooth_audio_policy_configuration_7_0.xml:$(TARGET_COPY_OUT_ODM)/etc/bluetooth_audio_policy_configuration.xml \
    frameworks/av/services/audiopolicy/config/a2dp_audio_policy_configuration_7_0.xml:$(TARGET_COPY_OUT_ODM)/etc/a2dp_audio_policy_configuration.xml \
    frameworks/av/services/audiopolicy/config/audio_policy_volumes.xml:$(TARGET_COPY_OUT_ODM)/etc/audio_policy_volumes.xml \
    frameworks/av/services/audiopolicy/config/default_volume_tables.xml:$(TARGET_COPY_OUT_ODM)/etc/default_volume_tables.xml \
    frameworks/av/services/audiopolicy/config/surround_sound_configuration_5_0.xml:$(TARGET_COPY_OUT_ODM)/etc/surround_sound_configuration_5_0.xml
# AF searches /odm/etc then /vendor/etc (NOT odm/etc/audio/). OEM multi-out was
# still winning because oceanm-vendor.mk kept shipping the blob after
# proprietary-files.txt commented it — that COPY line is removed there too.
# odm audio_policy_configuration.xml xi:include's are relative to /odm/etc — without
# r_submix xml there, Hardware modules stays primary-only → scrcpy AudioRecord -22.

# IMS / VoLTE: community MTK ImsService + Huawei mtkradio@1.0 -> mtkradioex@2.0 bridge.
# Gen97 never emits +EIMSPDN:"notify", so MTK ImsService stays in Inactive and
# never requests the IMS PDN. 2026-12-14 phone0 probe raised APN ims without that
# notify (ccmni0, P-CSCF present). Switch MMTEL to Lineage generic IMS, which
# requests the IMS PDN itself. Keep the MTK package installed for rollback.
$(call inherit-product, vendor/mediatek/ims/ims.mk)
$(call inherit-product, hardware/lineage/generic-ims/ims.mk)
# CarrierSettings required-depends on CarrierSettingsOverlay, so filter-out does
# not keep it off the image. Product overlays also apply after vendor overlays,
# so vendor TelephonyOverlayIms loses config_ims_mmtel_package to mtk-ims-telephony.
# TelephonyResOverlayOceanM (priority 600) restores carrierconfig and ImsStack.
PRODUCT_PACKAGES += \
    mtkradioex_bridge \
    oceanm_ncfg

# volte.enable=1 matches stock; mims still OR's per-slot bits at runtime.
# SA IMS is up (0020). VoNR: clamp_vonr=0 and mtk.vonr.enable=1.
# vinr stays 0 until video calling is verified. If LTE IMS notify dies
# after EIMSCFG=3, set clamp_vonr=1 again.
# force_imscfg_islast: ImsService sends isLast=-1; RIL only emits AT+EIMSCFG
# when isLast==1. boot_imscfg: ImsStack never calls setImsCfgFeatureValue, so
# bridge pushes VoLTE feature values (isLast=1) after imsSlot connect.
# mirror_volte_atci/ims_enable: Gen97 modem ERROR on AT+EIMSVOLTE/AT+EIMS
# (default off). mirror_volte_vs: prop-only, default off.
PRODUCT_VENDOR_PROPERTIES += \
    ro.vendor.md_auto_setup_ims=1 \
    persist.vendor.mtk_dynamic_ims_switch=1 \
    persist.vendor.mims_support=2 \
    persist.vendor.mtk.volte.enable=1 \
    persist.vendor.mtk.vonr.enable=1 \
    persist.vendor.mtk.vinr.enable=0 \
    persist.vendor.radio.oceanm.clamp_vonr=0 \
    persist.vendor.radio.oceanm.force_imscfg_islast=1 \
    persist.vendor.radio.oceanm.boot_imscfg=1 \
    persist.vendor.radio.oceanm.mirror_volte_atci=0 \
    persist.vendor.radio.oceanm.mirror_volte_vs=0 \
    persist.vendor.radio.oceanm.mirror_ims_enable=0 \
    persist.vendor.mtk_ct_volte_support=2 \
    persist.vendor.radio.ims.default_apn=1

# MDDB / catcher filters from md1img → /vendor/etc/mddb (NSG / CellularPro)
PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/mddb/MDDB.META_MT6885_S00_MOLY_NR15_R3_TC38_SP_V1_P68.EDB:$(TARGET_COPY_OUT_VENDOR)/etc/mddb/MDDB.META_MT6885_S00_MOLY_NR15_R3_TC38_SP_V1_P68.EDB \
    $(DEVICE_PATH)/mddb/MDDB.META.ODB_MT6885_S00_MOLY_NR15_R3_TC38_SP_V1_P68.XML.GZ:$(TARGET_COPY_OUT_VENDOR)/etc/mddb/MDDB.META.ODB_MT6885_S00_MOLY_NR15_R3_TC38_SP_V1_P68.XML.GZ \
    $(DEVICE_PATH)/mddb/MDDB_InfoCustomAppSrcP_MT6885_S00_MOLY_NR15_R3_TC38_SP_V1_P68.EDB:$(TARGET_COPY_OUT_VENDOR)/etc/mddb/MDDB_InfoCustomAppSrcP_MT6885_S00_MOLY_NR15_R3_TC38_SP_V1_P68.EDB \
    $(DEVICE_PATH)/mddb/DbgInfo_NR15.R3.TC38.SP_TDTECH_Q0MP10_K6889V1_64_OCEAN_MOLY_NR15_R3_TC38_SP_V1_P68_2022_09_28_11_48.xz:$(TARGET_COPY_OUT_VENDOR)/etc/mddb/DbgInfo_NR15.R3.TC38.SP_TDTECH_Q0MP10_K6889V1_64_OCEAN_MOLY_NR15_R3_TC38_SP_V1_P68_2022_09_28_11_48.xz \
    $(DEVICE_PATH)/mddb/DbgInfo_DSP_MT6885_MOLY_NR15_R3_TC38_SP_V1_P68_2022_09_26_16_20.xz:$(TARGET_COPY_OUT_VENDOR)/etc/mddb/DbgInfo_DSP_MT6885_MOLY_NR15_R3_TC38_SP_V1_P68_2022_09_26_16_20.xz \
    $(DEVICE_PATH)/mddb/catcher_filter.bin:$(TARGET_COPY_OUT_VENDOR)/etc/mddb/catcher_filter.bin \
    $(DEVICE_PATH)/mddb/catcher_filter_1_Moderate.bin:$(TARGET_COPY_OUT_VENDOR)/etc/mddb/catcher_filter_1_Moderate.bin \
    $(DEVICE_PATH)/mddb/catcher_filter_2_Standard.bin:$(TARGET_COPY_OUT_VENDOR)/etc/mddb/catcher_filter_2_Standard.bin \
    $(DEVICE_PATH)/mddb/catcher_filter_3_Slim.bin:$(TARGET_COPY_OUT_VENDOR)/etc/mddb/catcher_filter_3_Slim.bin \
    $(DEVICE_PATH)/mddb/catcher_filter_4_UltraSlim.bin:$(TARGET_COPY_OUT_VENDOR)/etc/mddb/catcher_filter_4_UltraSlim.bin \
    $(DEVICE_PATH)/mddb/catcher_filter_PLS_PS_ONLY.bin:$(TARGET_COPY_OUT_VENDOR)/etc/mddb/catcher_filter_PLS_PS_ONLY.bin \
    $(DEVICE_PATH)/mddb/catcher_filter_LowPowerMonitor.bin:$(TARGET_COPY_OUT_VENDOR)/etc/mddb/catcher_filter_LowPowerMonitor.bin \
    $(DEVICE_PATH)/mddb/catcher_filter_ALL_PROTOCOL.bin:$(TARGET_COPY_OUT_VENDOR)/etc/mddb/catcher_filter_ALL_PROTOCOL.bin \
    $(DEVICE_PATH)/mddb/catcher_filter_VOICE_PROTOCOL.bin:$(TARGET_COPY_OUT_VENDOR)/etc/mddb/catcher_filter_VOICE_PROTOCOL.bin \
    $(DEVICE_PATH)/mddb/em_filter.bin:$(TARGET_COPY_OUT_VENDOR)/etc/mddb/em_filter.bin

# emdlogger looks up catcher filters under /vendor/etc/firmware using
# md1_postfix (1_unlwctg_n). Missing files yield FAIL_SENDFILTER and
# CellularPro / NSG cannot decode MTK signaling.
PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/mddb/catcher_filter.bin:$(TARGET_COPY_OUT_VENDOR)/etc/firmware/catcher_filter.bin \
    $(DEVICE_PATH)/mddb/catcher_filter.bin:$(TARGET_COPY_OUT_VENDOR)/etc/firmware/catcher_filter_1_unlwctg_n.bin \
    $(DEVICE_PATH)/mddb/catcher_filter_PLS_PS_ONLY.bin:$(TARGET_COPY_OUT_VENDOR)/etc/firmware/catcher_filter_PLS_PS_ONLY.bin \
    $(DEVICE_PATH)/mddb/catcher_filter_PLS_PS_ONLY.bin:$(TARGET_COPY_OUT_VENDOR)/etc/firmware/catcher_filter_1_unlwctg_n_PLS_PS_ONLY.bin

