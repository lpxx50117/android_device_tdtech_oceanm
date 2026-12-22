#
# Copyright (C) 2022 The LineageOS Project
# Adapted for TDTech OceanM (MTK + EMUI separated ramdisk)
#
# SPDX-License-Identifier: Apache-2.0
#
# EMUI flash layout (from scatter):
#   boot            — kernel + dtb (+ tiny placeholder ramdisk)
#   ramdisk         — first-stage Android ramdisk (separate partition)
#   recovery        — kernel + dtb + recovery_dtbo (+ tiny placeholder ramdisk)
#   recovery_ramdisk— real recovery UI ramdisk (Lineage recovery lives here)
#   recovery_vendor — vendor bits needed by recovery (touch/TEE/…)
#

LOCAL_PATH := $(call my-dir)

BOARD_CUSTOM_BOOTIMG_HAS_RAMDISK ?= true

#
# boot.img — kernel + dtb + tiny placeholder ramdisk (real ramdisk is separate)
#
OCEANM_BOOT_PLACEHOLDER_RAMDISK := $(DEVICE_PATH)/prebuilt/boot_placeholder_ramdisk.cpio.gz
INTERNAL_CUSTOM_BOOTIMAGE_ARGS := \
    --base $(BOARD_KERNEL_BASE) \
    --pagesize $(BOARD_KERNEL_PAGESIZE) \
    --kernel $(INSTALLED_KERNEL_TARGET) \
    --header_version $(BOARD_BOOT_HEADER_VERSION) \
    --ramdisk $(OCEANM_BOOT_PLACEHOLDER_RAMDISK) \
    --cmdline "$(BOARD_KERNEL_CMDLINE) buildvariant=$(TARGET_BUILD_VARIANT)"

ifneq ($(BOARD_PREBUILT_DTBIMAGE),)
INTERNAL_CUSTOM_BOOTIMAGE_ARGS += --dtb $(BOARD_PREBUILT_DTBIMAGE)
endif

# Stock sets second_addr even when second_size=0 (boot: 0x40f00000).
OCEANM_PATCH_BOOTIMG_SECOND_ADDR ?= $(DEVICE_PATH)/tools/patch_bootimg_second_addr.py

$(INSTALLED_BOOTIMAGE_TARGET): $(MKBOOTIMG) $(AVBTOOL) $(INTERNAL_BOOTIMAGE_FILES) $(BOOTIMAGE_EXTRA_DEPS) $(INSTALLED_KERNEL_TARGET) $(OCEANM_BOOT_PLACEHOLDER_RAMDISK) $(OCEANM_PATCH_BOOTIMG_SECOND_ADDR)
	$(call pretty,"Target boot image (kernel-only): $@")
	$(hide) $(MKBOOTIMG) $(INTERNAL_CUSTOM_BOOTIMAGE_ARGS) $(INTERNAL_MKBOOTIMG_VERSION_ARGS) $(BOARD_MKBOOTIMG_ARGS) --output $@
	$(hide) python3 $(OCEANM_PATCH_BOOTIMG_SECOND_ADDR) $@ 0x40f00000
	$(hide) $(call assert-max-image-size,$@,$(BOARD_BOOTIMAGE_PARTITION_SIZE))
	$(hide) $(AVBTOOL) add_hash_footer \
		--image $@ \
		--partition_size $(BOARD_BOOTIMAGE_PARTITION_SIZE) \
		--partition_name boot $(INTERNAL_AVB_BOOT_SIGNING_ARGS) \
		$(BOARD_AVB_BOOT_ADD_HASH_FOOTER_ARGS)

#
# ramdisk.img — Huawei/EMUI separate ramdisk partition (stock name)
#
# AOSP also uses $(PRODUCT_OUT)/ramdisk.img for the raw compressed cpio
# (BUILT_RAMDISK_TARGET). Using the same path for the flashable bootimg-wrapped
# partition would create a ninja/make dependency cycle. So:
#   - raw cpio  -> ramdisk_cpio.img
#   - partition -> ramdisk.img  (overrides AOSP's recipe for that path)
#
ifeq ($(BOARD_CUSTOM_BOOTIMG_HAS_RAMDISK),true)

OCEANM_RAMDISK_CPIO := $(PRODUCT_OUT)/ramdisk_cpio.img

$(OCEANM_RAMDISK_CPIO): PRIVATE_DIRS := debug_ramdisk dev metadata mnt proc second_stage_resources sys
$(OCEANM_RAMDISK_CPIO): $(MKBOOTFS) $(RAMDISK_NODE_LIST) $(INTERNAL_RAMDISK_FILES) $(INSTALLED_FILES_FILE_RAMDISK) | $(COMPRESSION_COMMAND_DEPS)
	$(call pretty,"Target ramdisk cpio (oceanm): $@")
	$(hide) mkdir -p $(addprefix $(TARGET_RAMDISK_OUT)/,$(PRIVATE_DIRS))
	$(hide) $(MKBOOTFS) -n $(RAMDISK_NODE_LIST) -d $(TARGET_OUT) $(TARGET_RAMDISK_OUT) | $(COMPRESSION_COMMAND) > $@

INSTALLED_BOOTRAMDISKIMAGE_TARGET := $(PRODUCT_OUT)/ramdisk.img
# Stock EMUI ramdisk header uses base 0x80000000 (not boot's 0x40078000)
# Keep DP props on ramdisk header too (boot.img is primary; this matches SET D lessons).
INTERNAL_CUSTOM_BOOTRAMDISKIMAGE_ARGS := \
    --header_version 0 \
    --pagesize $(BOARD_KERNEL_PAGESIZE) \
    --base 0x80000000 \
    --kernel_offset 0x00008000 \
    --ramdisk_offset 0x02000000 \
    --tags_offset 0x00000100 \
    --kernel /dev/null \
    --ramdisk $(OCEANM_RAMDISK_CPIO) \
    --cmdline "androidboot.super_partition=super androidboot.dynamic_partitions=true buildvariant=$(TARGET_BUILD_VARIANT)"

.PHONY: bootramdiskimage
bootramdiskimage: $(INSTALLED_BOOTRAMDISKIMAGE_TARGET)

# Overrides AOSP recipe for ramdisk.img (included earlier in Makefile).
# Stock second_addr 0x80f00000 (same as recovery_ramdisk).
$(INSTALLED_BOOTRAMDISKIMAGE_TARGET): $(MKBOOTIMG) $(AVBTOOL) $(OCEANM_RAMDISK_CPIO) $(OCEANM_PATCH_BOOTIMG_SECOND_ADDR)
	$(call pretty,"Target ramdisk partition image: $@")
	$(hide) $(MKBOOTIMG) $(INTERNAL_CUSTOM_BOOTRAMDISKIMAGE_ARGS) $(INTERNAL_MKBOOTIMG_VERSION_ARGS) --output $@
	$(hide) python3 $(OCEANM_PATCH_BOOTIMG_SECOND_ADDR) $@ 0x80f00000
	$(hide) $(call assert-max-image-size,$@,$(BOARD_BOOTRAMDISKIMAGE_PARTITION_SIZE))
	$(hide) $(AVBTOOL) add_hash_footer \
		--image $@ \
		--partition_size $(BOARD_BOOTRAMDISKIMAGE_PARTITION_SIZE) \
		--partition_name ramdisk $(INTERNAL_AVB_BOOT_SIGNING_ARGS) \
		$(BOARD_AVB_BOOT_ADD_HASH_FOOTER_ARGS)

INSTALLED_RADIOIMAGE_TARGET += $(INSTALLED_BOOTRAMDISKIMAGE_TARGET)

# Prefer raw cpio for any late consumers of these variables.
INSTALLED_RAMDISK_TARGET := $(OCEANM_RAMDISK_CPIO)
BUILT_RAMDISK_TARGET := $(OCEANM_RAMDISK_CPIO)

endif

#
# Working recovery set (SET D, verified on device):
#   recovery.img        — stock dump (prebuilt)
#   recovery_ramdisk    — Lineage UI @ EMUI load addresses
#   recovery_vendor     — slim prebuilt (no init.recovery.huawei.rc)
#   recovery_vbmeta     — flags=3
#
# recovery.img — prefer verified stock prebuilt
ifneq ($(wildcard $(DEVICE_PATH)/prebuilt/recovery.img),)

$(INSTALLED_RECOVERYIMAGE_TARGET): $(DEVICE_PATH)/prebuilt/recovery.img
	$(call pretty,"Target recovery image (stock prebuilt / SET D): $@")
	$(hide) cp $< $@
	$(hide) $(call assert-max-image-size,$@,$(BOARD_RECOVERYIMAGE_PARTITION_SIZE))

else

OCEANM_RECOVERY_DTBO := $(DEVICE_PATH)/prebuilt/recovery_dtbo.stock.img
ifeq ($(wildcard $(OCEANM_RECOVERY_DTBO)),)
OCEANM_RECOVERY_DTBO := $(BOARD_PREBUILT_DTBOIMAGE)
endif
OCEANM_RECOVERY_PLACEHOLDER_RAMDISK := $(DEVICE_PATH)/prebuilt/recovery_placeholder_ramdisk.cpio.gz
BOARD_RECOVERY_KERNEL_CMDLINE := bootopt=64S3,32N2,64N2 page_tracker=on
BOARD_RECOVERY_KERNEL_CMDLINE += unmovable_isolate1=2:256M,3:312M,4:348M
BOARD_RECOVERY_KERNEL_CMDLINE += androidboot.selinux=permissive

INTERNAL_CUSTOM_RECOVERYIMAGE_ARGS := \
    --base $(BOARD_KERNEL_BASE) \
    --pagesize $(BOARD_KERNEL_PAGESIZE) \
    --kernel $(INSTALLED_KERNEL_TARGET) \
    --header_version $(BOARD_BOOT_HEADER_VERSION) \
    --ramdisk $(OCEANM_RECOVERY_PLACEHOLDER_RAMDISK) \
    --os_version 10.0.0 \
    --os_patch_level 2020-11-01 \
    --cmdline "$(BOARD_RECOVERY_KERNEL_CMDLINE) buildvariant=$(TARGET_BUILD_VARIANT)"

ifneq ($(BOARD_PREBUILT_DTBIMAGE),)
INTERNAL_CUSTOM_RECOVERYIMAGE_ARGS += --dtb $(BOARD_PREBUILT_DTBIMAGE)
endif
ifneq ($(OCEANM_RECOVERY_DTBO),)
INTERNAL_CUSTOM_RECOVERYIMAGE_ARGS += --recovery_dtbo $(OCEANM_RECOVERY_DTBO)
endif

$(INSTALLED_RECOVERYIMAGE_TARGET): $(MKBOOTIMG) $(AVBTOOL) $(INSTALLED_KERNEL_TARGET) $(OCEANM_RECOVERY_DTBO) $(OCEANM_RECOVERY_PLACEHOLDER_RAMDISK) $(OCEANM_PATCH_BOOTIMG_SECOND_ADDR)
	@echo "----- Making recovery kernel image (fallback) ------"
	$(hide) $(MKBOOTIMG) $(INTERNAL_CUSTOM_RECOVERYIMAGE_ARGS) $(INTERNAL_MKBOOTIMG_VERSION_ARGS) $(BOARD_MKBOOTIMG_ARGS) --output $@
	$(hide) python3 $(OCEANM_PATCH_BOOTIMG_SECOND_ADDR) $@ 0x40f00000
	$(hide) $(call assert-max-image-size,$@,$(BOARD_RECOVERYIMAGE_PARTITION_SIZE))
	$(hide) $(AVBTOOL) add_hash_footer \
		--image $@ \
		--partition_size $(BOARD_RECOVERYIMAGE_PARTITION_SIZE) \
		--partition_name recovery $(INTERNAL_AVB_RECOVERY_SIGNING_ARGS) \
		$(BOARD_AVB_RECOVERY_ADD_HASH_FOOTER_ARGS)

endif

#
# recovery_ramdisk.img — Lineage recovery UI
# Stock EMUI addresses: base 0x80000000, second_addr 0x80f00000
#
INSTALLED_RECOVERY_RAMDISK_IMAGE_TARGET := $(PRODUCT_OUT)/recovery_ramdisk.img
INTERNAL_CUSTOM_RECOVERY_RAMDISK_IMAGE_ARGS := \
    --header_version 0 \
    --pagesize $(BOARD_KERNEL_PAGESIZE) \
    --base 0x80000000 \
    --kernel_offset 0x00008000 \
    --ramdisk_offset 0x02000000 \
    --tags_offset 0x00000100 \
    --kernel /dev/null \
    --ramdisk $(recovery_ramdisk) \
    --os_version 10.0.0 \
    --os_patch_level 2020-11-01 \
    --cmdline "androidboot.selinux=permissive buildvariant=$(TARGET_BUILD_VARIANT)"

.PHONY: recoveryramdiskimage
recoveryramdiskimage: $(INSTALLED_RECOVERY_RAMDISK_IMAGE_TARGET)

$(INSTALLED_RECOVERY_RAMDISK_IMAGE_TARGET): $(MKBOOTIMG) $(AVBTOOL) $(recovery_ramdisk) $(OCEANM_PATCH_BOOTIMG_SECOND_ADDR)
	@echo "----- Making recovery_ramdisk image ------"
	$(hide) $(MKBOOTIMG) $(INTERNAL_CUSTOM_RECOVERY_RAMDISK_IMAGE_ARGS) $(INTERNAL_MKBOOTIMG_VERSION_ARGS) --output $@
	$(hide) python3 $(OCEANM_PATCH_BOOTIMG_SECOND_ADDR) $@ 0x80f00000
	$(hide) $(call assert-max-image-size,$@,$(BOARD_RECOVERYRAMDISKIMAGE_PARTITION_SIZE))
	$(hide) $(AVBTOOL) add_hash_footer \
		--image $@ \
		--partition_size $(BOARD_RECOVERYRAMDISKIMAGE_PARTITION_SIZE) \
		--partition_name recovery_ramdisk $(INTERNAL_AVB_RECOVERY_SIGNING_ARGS) \
		$(BOARD_AVB_RECOVERY_ADD_HASH_FOOTER_ARGS)

INSTALLED_RADIOIMAGE_TARGET += $(INSTALLED_RECOVERY_RAMDISK_IMAGE_TARGET)

#
# recovery_vendor.img — slim prebuilt (SET D; no Huawei recovery init)
#
INSTALLED_RECVENDORIMAGE_TARGET := $(PRODUCT_OUT)/recovery_vendor.img

ifneq ($(wildcard $(DEVICE_PATH)/prebuilt/recovery_vendor.img),)

$(INSTALLED_RECVENDORIMAGE_TARGET): $(DEVICE_PATH)/prebuilt/recovery_vendor.img
	$(call pretty,"Target recovery_vendor image (slim prebuilt / SET D): $@")
	$(hide) cp $< $@
	$(hide) $(call assert-max-image-size,$@,$(BOARD_RECVENDORIMAGE_PARTITION_SIZE))

else

INSTALLED_RECVENDOR_RAMDISK_TARGET := $(PRODUCT_OUT)/ramdisk-recovery_vendor.img
INSTALLED_RECVENDOR_RAMDISK_PLACEHOLDER_TARGET := $(PRODUCT_OUT)/ramdisk-recovery_vendor

$(INSTALLED_RECVENDOR_RAMDISK_PLACEHOLDER_TARGET):
	$(hide) mkdir -p $@/vendor
	$(hide) touch $@/vendor/placeholder

$(INSTALLED_RECVENDOR_RAMDISK_TARGET): $(MKBOOTFS) $(MINIGZIP) $(INSTALLED_RECVENDOR_RAMDISK_PLACEHOLDER_TARGET)
	$(call pretty,"Target recovery_vendor ramdisk: $@")
	$(hide) $(MKBOOTFS) -d $(PRODUCT_OUT) $(INSTALLED_RECVENDOR_RAMDISK_PLACEHOLDER_TARGET) | $(MINIGZIP) > $@

INTERNAL_CUSTOM_RECVENDORIMAGE_ARGS := \
    --header_version 0 \
    --pagesize $(BOARD_KERNEL_PAGESIZE) \
    --kernel /dev/null \
    --ramdisk $(INSTALLED_RECVENDOR_RAMDISK_TARGET) \
    --cmdline "buildvariant=$(TARGET_BUILD_VARIANT)"

$(INSTALLED_RECVENDORIMAGE_TARGET): $(MKBOOTIMG) $(AVBTOOL) $(INSTALLED_RECVENDOR_RAMDISK_TARGET)
	$(call pretty,"Target recovery_vendor image (placeholder): $@")
	$(hide) $(MKBOOTIMG) $(INTERNAL_CUSTOM_RECVENDORIMAGE_ARGS) $(INTERNAL_MKBOOTIMG_VERSION_ARGS) --output $@
	$(hide) $(call assert-max-image-size,$@,$(BOARD_RECVENDORIMAGE_PARTITION_SIZE))
	$(hide) $(AVBTOOL) add_hash_footer \
		--image $@ \
		--partition_size $(BOARD_RECVENDORIMAGE_PARTITION_SIZE) \
		--partition_name recovery_vendor $(INTERNAL_AVB_RECOVERY_SIGNING_ARGS) \
		$(BOARD_AVB_RECOVERY_ADD_HASH_FOOTER_ARGS)

endif

.PHONY: recoveryvendorimage
recoveryvendorimage: $(INSTALLED_RECVENDORIMAGE_TARGET)

INSTALLED_RADIOIMAGE_TARGET += $(INSTALLED_RECVENDORIMAGE_TARGET)

#
# recovery_vbmeta.img — flags=3 (SET D)
#
BOARD_RECVBMETAIMAGE_PARTITION_SIZE ?= 1048576
INSTALLED_RECOVERY_VBMETA_IMAGE_TARGET := $(PRODUCT_OUT)/recovery_vbmeta.img

ifneq ($(wildcard $(DEVICE_PATH)/prebuilt/recovery_vbmeta.img),)

$(INSTALLED_RECOVERY_VBMETA_IMAGE_TARGET): $(DEVICE_PATH)/prebuilt/recovery_vbmeta.img
	$(call pretty,"Target recovery_vbmeta image (flags=3 / SET D): $@")
	$(hide) cp $< $@
	$(hide) $(call assert-max-image-size,$@,$(BOARD_RECVBMETAIMAGE_PARTITION_SIZE))

else

$(INSTALLED_RECOVERY_VBMETA_IMAGE_TARGET): $(AVBTOOL) $(BOARD_AVB_RECOVERY_KEY_PATH)
	$(call pretty,"Target recovery_vbmeta image (flags=3): $@")
	$(hide) $(AVBTOOL) make_vbmeta_image \
		--flags 3 \
		--padding_size 4096 \
		--algorithm $(BOARD_AVB_RECOVERY_ALGORITHM) \
		--key $(BOARD_AVB_RECOVERY_KEY_PATH) \
		--rollback_index 0 \
		--output $@
	$(hide) truncate -s $(BOARD_RECVBMETAIMAGE_PARTITION_SIZE) $@

endif

.PHONY: recoveryvbmetaimage
recoveryvbmetaimage: $(INSTALLED_RECOVERY_VBMETA_IMAGE_TARGET)

INSTALLED_RADIOIMAGE_TARGET += $(INSTALLED_RECOVERY_VBMETA_IMAGE_TARGET)

#
# Huawei chained vbmeta slots (scatter): vbmeta_system / vbmeta_vendor /
# vbmeta_odm (+ cust/hw_product). Build flags=3 stubs so OTA can overwrite
# stock chain without needing full AVB chaining for bringup.
#
BOARD_VBMETA_STUB_PARTITION_SIZE ?= 1048576

define oceanm-build-vbmeta-stub
INSTALLED_$(1)_IMAGE_TARGET := $$(PRODUCT_OUT)/$(2).img

$$(INSTALLED_$(1)_IMAGE_TARGET): $$(AVBTOOL) $$(BOARD_AVB_RECOVERY_KEY_PATH)
	$$(call pretty,"Target $(2) image (flags=3 stub): $$@")
	$$(hide) $$(AVBTOOL) make_vbmeta_image \
		--flags 3 \
		--padding_size 4096 \
		--algorithm $$(BOARD_AVB_RECOVERY_ALGORITHM) \
		--key $$(BOARD_AVB_RECOVERY_KEY_PATH) \
		--rollback_index 0 \
		--output $$@
	$$(hide) truncate -s $$(BOARD_VBMETA_STUB_PARTITION_SIZE) $$@

.PHONY: $(3)
$(3): $$(INSTALLED_$(1)_IMAGE_TARGET)

INSTALLED_RADIOIMAGE_TARGET += $$(INSTALLED_$(1)_IMAGE_TARGET)
endef

# Top-level vbmeta: flash empty flags=3 (same idea as SET D recovery_vbmeta).
# Do NOT flash the AOSP-built vbmeta.img (testkey + hashtrees) — stock LK chains
# boot+ramdisk under Huawei keys; swapping in AOSP vbmeta → splash bootloop.
$(eval $(call oceanm-build-vbmeta-stub,VBMETA_DISABLED,vbmeta_disabled,vbmetadisabledimage))
$(eval $(call oceanm-build-vbmeta-stub,VBMETA_SYSTEM,vbmeta_system,vbmetasystemimage))
$(eval $(call oceanm-build-vbmeta-stub,VBMETA_VENDOR,vbmeta_vendor,vbmetavendorimage))
$(eval $(call oceanm-build-vbmeta-stub,VBMETA_ODM,vbmeta_odm,vbmetaodmimage))
$(eval $(call oceanm-build-vbmeta-stub,VBMETA_CUST,vbmeta_cust,vbmetacustimage))
$(eval $(call oceanm-build-vbmeta-stub,VBMETA_HW_PRODUCT,vbmeta_hw_product,vbmetahwproductimage))
