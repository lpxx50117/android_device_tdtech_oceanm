#
# Copyright (C) 2025 The LineageOS Project
#
# SPDX-License-Identifier: Apache-2.0
#
# TDTech OceanM (TDT-MA01) — Dimensity 1000+ (MT6889 / platform mt6885)
# Stock: EMUI 12 / Android 10, Huawei-style separated boot + ramdisk.
#

DEVICE_PATH := device/tdtech/oceanm

# Architecture
TARGET_ARCH := arm64
TARGET_ARCH_VARIANT := armv8-2a
TARGET_CPU_ABI := arm64-v8a
TARGET_CPU_ABI2 :=
TARGET_CPU_VARIANT := cortex-a76

TARGET_2ND_ARCH := arm
TARGET_2ND_ARCH_VARIANT := armv8-2a
TARGET_2ND_CPU_ABI := armeabi-v7a
TARGET_2ND_CPU_ABI2 := armeabi
TARGET_2ND_CPU_VARIANT := cortex-a55

# Bootloader / Platform
TARGET_BOOTLOADER_BOARD_NAME := k6889v1_64
TARGET_NO_BOOTLOADER := true
TARGET_BOARD_PLATFORM := mt6885

# Build broken flags (A10 blobs on A17)
BUILD_BROKEN_DUP_RULES := true
BUILD_BROKEN_ELF_PREBUILT_PRODUCT_COPY_FILES := true
BUILD_BROKEN_INCORRECT_PARTITION_TYPE := true
BUILD_BROKEN_VENDOR_PROPERTY_NAMESPACE := true

# Kernel (prebuilt — no public source)
include kernel/tdtech/oceanm/BoardConfigKernel.mk

BOARD_KERNEL_BASE := 0x40078000
BOARD_KERNEL_PAGESIZE := 2048
# Offsets relative to BASE (stock absolute tags/dtb = 0x47c80000)
BOARD_KERNEL_TAGS_OFFSET := 0x07c08000
BOARD_KERNEL_OFFSET := 0x00008000
BOARD_RAMDISK_OFFSET := 0x11088000
BOARD_DTB_OFFSET := 0x07c08000
BOARD_BOOT_HEADER_VERSION := 2
BOARD_KERNEL_CMDLINE := bootopt=64S3,32N2,64N2 page_tracker=on
BOARD_KERNEL_CMDLINE += unmovable_isolate1=2:256M,3:312M,4:348M
# Do NOT set androidboot.selinux=permissive: stock Huawei kernel rejects
# security_setenforce(0) (EINVAL) → init InitFatalReboot splash loop.
# Boot enforcing; fix sepolicy as denials appear (SELINUX_IGNORE_NEVERALLOWS).
BOARD_KERNEL_CMDLINE += androidboot.init_fatal_reboot_target=recovery
BOARD_KERNEL_CMDLINE += androidboot.super_partition=super
# Required for first-stage to map system/vendor/... out of super (same lesson as recovery).
BOARD_KERNEL_CMDLINE += androidboot.dynamic_partitions=true
BOARD_MKBOOTIMG_ARGS := \
    --base $(BOARD_KERNEL_BASE) \
    --pagesize $(BOARD_KERNEL_PAGESIZE) \
    --kernel_offset $(BOARD_KERNEL_OFFSET) \
    --ramdisk_offset $(BOARD_RAMDISK_OFFSET) \
    --tags_offset $(BOARD_KERNEL_TAGS_OFFSET) \
    --dtb_offset $(BOARD_DTB_OFFSET) \
    --header_version $(BOARD_BOOT_HEADER_VERSION) \
    --dtb $(BOARD_PREBUILT_DTBIMAGE)

# Huawei/EMUI quirk: boot.img = kernel(+dtb) only; ramdisk is a separate partition
BOARD_CUSTOM_BOOTIMG := true
BOARD_CUSTOM_BOOTIMG_HAS_RAMDISK := true
BOARD_CUSTOM_BOOTIMG_MK := $(DEVICE_PATH)/mkbootimg.mk
BOARD_INCLUDE_DTB_IN_BOOTIMG := true
BOARD_KERNEL_SEPARATED_DTBO := true

# Partitions (from MT6885_Android_scatter.txt)
BOARD_FLASH_BLOCK_SIZE := 131072
BOARD_BOOTIMAGE_PARTITION_SIZE := 31457280
BOARD_BOOTRAMDISKIMAGE_PARTITION_SIZE := 2097152
# EMUI: recovery = kernel image (45MB); recovery_ramdisk = UI ramdisk (32MB)
BOARD_RECOVERYIMAGE_PARTITION_SIZE := 47185920
BOARD_RECOVERYRAMDISKIMAGE_PARTITION_SIZE := 33554432
BOARD_RECVENDORIMAGE_PARTITION_SIZE := 25165824
BOARD_DTBOIMG_PARTITION_SIZE := 14680064
BOARD_CACHEIMAGE_PARTITION_SIZE := 109051904
BOARD_CACHEIMAGE_FILE_SYSTEM_TYPE := ext4

BOARD_USES_METADATA_PARTITION := true

# Dynamic partitions — remap EMUI super (system/vendor/odm/cust/hw_product)
# to AOSP system/system_ext/product/vendor/odm for Lineage.
BOARD_SUPER_PARTITION_SIZE := 7314866176
BOARD_SUPER_PARTITION_GROUPS := tdtech_dynamic_partitions
BOARD_TDTECH_DYNAMIC_PARTITIONS_PARTITION_LIST := system system_ext product vendor odm
# Leave headroom for metadata / alignment inside super
BOARD_TDTECH_DYNAMIC_PARTITIONS_SIZE := 7310671872

# Huawei/EMUI is picky: vendor (and GSI bringup) expects ext4, not erofs
BOARD_SYSTEMIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_SYSTEM_EXTIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_PRODUCTIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_VENDORIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_ODMIMAGE_FILE_SYSTEM_TYPE := ext4

TARGET_COPY_OUT_SYSTEM_EXT := system_ext
TARGET_COPY_OUT_PRODUCT := product
TARGET_COPY_OUT_VENDOR := vendor
TARGET_COPY_OUT_ODM := odm

BOARD_ROOT_EXTRA_FOLDERS += \
    cust \
    hw_product \
    version \
    preload \
    preas \
    preavs \
    log \
    modem_log \
    sec_storage \
    3rdmodem \
    3rdmodemnvm \
    3rdmodemnvmbkp

TARGET_USERIMAGES_USE_EXT4 := true
TARGET_USERIMAGES_USE_F2FS := true

# AVB — stock uses Huawei vbmeta set; disable enforcement for bringup images
BOARD_AVB_ENABLE := true
BOARD_AVB_MAKE_VBMETA_IMAGE_ARGS += --flags 3
BOARD_AVB_ROLLBACK_INDEX := $(PLATFORM_SECURITY_PATCH_TIMESTAMP)
BOARD_AVB_RECOVERY_KEY_PATH := external/avb/test/data/testkey_rsa4096.pem
BOARD_AVB_RECOVERY_ALGORITHM := SHA256_RSA4096
BOARD_AVB_RECOVERY_ROLLBACK_INDEX := 1
BOARD_AVB_RECOVERY_ROLLBACK_INDEX_LOCATION := 1

# Display
TARGET_SCREEN_DENSITY := 480

# LOS24 enables require_gralloc4_or_newer; MTK A10 gralloc is mapper 2.x.
# Force libui to keep Gralloc2/3 fallback paths.
$(call soong_config_set_bool,libui,legacy_gralloc,true)

# Default libion is a stub (ion_open always -1). MTK A10 mali_gralloc needs
# real /dev/ion via ion_legacy.c — without this bootanim never gets buffers.
# Must pair with lineage libion sepolicy (AOSP plat only grants dmabuf_* now;
# this kernel has /dev/ion and no /dev/dma_heap). Early bringup only hand-copied
# a graphics/app subset into bringup.te and missed mediaserver → mute ringtone.
$(call soong_config_set_bool,libion,legacy_impl,true)
include device/lineage/sepolicy/libion/sepolicy.mk

# Properties
TARGET_SYSTEM_PROP += $(DEVICE_PATH)/system.prop
TARGET_VENDOR_PROP += $(DEVICE_PATH)/vendor.prop

# Recovery (Huawei: recovery + recovery_ramdisk + recovery_vendor + recovery_vbmeta)
# Verified SET D: stock recovery.img + LOS recovery_ramdisk + slim vendor + vbmeta flags=3
BOARD_USES_FULL_RECOVERY_IMAGE := false
BOARD_INCLUDE_RECOVERY_DTBO := true
TARGET_RECOVERY_FSTAB := $(DEVICE_PATH)/rootdir/etc/recovery.fstab
TARGET_RECOVERY_PIXEL_FORMAT := RGBX_8888
TARGET_RECOVERY_DEVICE_DIRS += $(DEVICE_PATH)

# Releasetools (Huawei-style extra images)
TARGET_RELEASETOOLS_EXTENSIONS := $(DEVICE_PATH)/releasetools

# RIL / Telephony
ENABLE_VENDOR_RIL_SERVICE := true

# SEPolicy (minimal vendor placeholders; expand during bringup)
BOARD_VENDOR_SEPOLICY_DIRS += $(DEVICE_PATH)/sepolicy/vendor
SYSTEM_EXT_PUBLIC_SEPOLICY_DIRS += $(DEVICE_PATH)/sepolicy/system_ext/public
SYSTEM_EXT_PRIVATE_SEPOLICY_DIRS += $(DEVICE_PATH)/sepolicy/private
SELINUX_IGNORE_NEVERALLOWS := true

# SPL — stock vendor patch
VENDOR_SECURITY_PATCH := 2021-06-05
BOOT_SECURITY_PATCH := 2021-06-05

# VINTF — stock A10 manifests will need adaptation for A17
# Radio must be declared: LazyServiceRegistrar aborts undeclared HIDL
# (same class of bug as wifi_ext). Stage-1 already boots with fsd/rild/shim;
# hang suspect was vibrator Manager, not this fragment.
# DEVICE_MANIFEST_FILE is assembled into /vendor/etc/vintf/manifest.xml.
# Stock proprietary mega-manifest is NOT used as that file (only odm +
# scattered fragments). BT/GNSS/FM MUST be listed here or HAL register aborts.
# Never also adb-push the same XML under vendor/etc/vintf/manifest/ — that
# duplicates FqInstance vs the assembled manifest.xml and bricks boot.
DEVICE_MANIFEST_FILE += \
    $(DEVICE_PATH)/manifest.xml \
    $(DEVICE_PATH)/vintf/manifest_radio_oceanm.xml \
    $(DEVICE_PATH)/vintf/manifest_fm_oceanm.xml \
    $(DEVICE_PATH)/vintf/manifest_bt_gnss_oceanm.xml \
    $(DEVICE_PATH)/vintf/manifest_media_omx_oceanm.xml \
    $(DEVICE_PATH)/vintf/manifest_camera_oceanm.xml \
    $(DEVICE_PATH)/vintf/manifest_nfc_oceanm.xml
DEVICE_MATRIX_FILE += $(DEVICE_PATH)/compatibility_matrix.xml
DEVICE_FRAMEWORK_COMPATIBILITY_MATRIX_FILE += \
    $(DEVICE_PATH)/framework_compatibility_matrix.xml \
    hardware/mediatek/vintf/mediatek_framework_compatibility_matrix.xml

# VNDK — EMUI A10 vendor against newer system
BOARD_VNDK_VERSION := current
PRODUCT_USE_VNDK_OVERRIDE := true

# WiFi (MTK gen4m)
WPA_SUPPLICANT_VERSION := VER_0_8_X
BOARD_WPA_SUPPLICANT_DRIVER := NL80211
BOARD_HOSTAPD_DRIVER := NL80211
# Install android.hardware.wifi.supplicant-service.rc so lazy HAL start works.
WIFI_HIDL_UNIFIED_SUPPLICANT_SERVICE_RC_ENTRY := true

# Inherit proprietary board flags if present
-include vendor/tdtech/oceanm/BoardConfigVendor.mk
