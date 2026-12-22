#
# Copyright (C) 2025 The LineageOS Project
#
# SPDX-License-Identifier: Apache-2.0
#

# Prefer 64-bit-only zygote. core_64_bit.mk otherwise sets
# PRODUCT_VENDOR_PROPERTIES ro.zygote=zygote64_32, which wins over
# default.prop/system.prop and crash-loops via secondary zygote onrestart.
ZYGOTE_FORCE_64 := true

# Bring-up: Lineage userdebug still sets system_ext ro.adb.secure=1 unless
# this is set (see vendor/lineage/config/common.mk). Without it host shows
# "unauthorized" and there is no UI to tap Allow.
WITH_ADB_INSECURE := true

# Inherit from those products. Most specific first.
$(call inherit-product, $(SRC_TARGET_DIR)/product/core_64_bit.mk)
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)

# Inherit some common Lineage stuff.
$(call inherit-product, vendor/lineage/config/common_full_phone.mk)

# Inherit from oceanm device
$(call inherit-product, device/tdtech/oceanm/device.mk)

# After lineage common.mk: keep userdebug actually debuggable (adb root/remount).
PRODUCT_NOT_DEBUGGABLE_IN_USERDEBUG := false

# Top product makefile must set this: single-value PRODUCT_ENABLE_UFFD_GC from
# default_art_config (via full_base) wins over device.mk. OEM 4.14 lacks UFFD
# GC; CMC boot.oat vs CC runtime → zygote read-barrier mismatch loop.
PRODUCT_ENABLE_UFFD_GC := false

PRODUCT_DEVICE := oceanm
PRODUCT_NAME := lineage_oceanm
PRODUCT_BRAND := TDTech
PRODUCT_MODEL := TDT-MA01
PRODUCT_MANUFACTURER := TDTech

# Default locale CN (avoid ro.product.locale dup with gen_build_prop)
PRODUCT_LOCALES := zh_CN en_US

PRODUCT_SYSTEM_NAME := TDT-MA01
PRODUCT_SYSTEM_DEVICE := TDTMA-M

PRODUCT_BUILD_PROP_OVERRIDES += \
    BuildDesc="TDT-MA01-user 10 QP1A.190711.020 183-CHN-LGRP5 release-keys" \
    BuildFingerprint="TDTech/TDT-MA01/TDTMA-M:10/QP1A.190711.020/183-CHN-LGRP5:user/release-keys"

BUILD_FINGERPRINT := TDTech/TDT-MA01/TDTMA-M:10/QP1A.190711.020/183-CHN-LGRP5:user/release-keys
