# SPDX-License-Identifier: Apache-2.0
#
# EMUI flash layout (MT6885_Android_scatter.txt) needs more than AOSP's
# boot(+optional recovery). Package + flash the full bring-up set:
#
#   boot side:   boot + ramdisk + vbmeta(+Huawei stubs) + dtbo
#   recovery:    recovery + recovery_ramdisk + recovery_vendor + recovery_vbmeta
#
# Standard non-A/B OTA only puts boot.img + recovery.img in the zip and only
# flashes /boot. Everything else must be copied from IMAGES/ or RADIO/ here.
#
# Also: stock EMUI puts ALL logical volumes in liblp's "default" group.
# AOSP full-OTA emit `remove_all_groups`, but MetadataBuilder refuses to
# clear the default group — so `add system` hits "duplication partition".
# Inject explicit `remove` for EMUI leftovers after remove_all_groups.

import common

# Stock EMUI super volumes (lpdump) + LOS names if a prior partial flash exists.
_EMUI_DEFAULT_GROUP_PARTITIONS = (
    "system",
    "vendor",
    "odm",
    "cust",
    "hw_product",
    "product",
    "system_ext",
)

_orig_dp_compute = common.DynamicPartitionsDifference._Compute


def _Compute_oceanm(self):
    _orig_dp_compute(self)
    if not getattr(self, "_remove_all_before_apply", False):
        return
    inject = [
        "# OceanM: remove_all_groups skips liblp default group; EMUI lives there",
    ]
    for name in _EMUI_DEFAULT_GROUP_PARTITIONS:
        inject.append("remove %s" % name)
    out = []
    for line in self._op_list:
        out.append(line)
        if line.strip() == "remove_all_groups":
            out.extend(inject)
    self._op_list = out


common.DynamicPartitionsDifference._Compute = _Compute_oceanm

# Huawei vbmeta* partitions are 1 MiB; AOSP vbmeta.img is truncated to 64K.
_VBMETA_PART_SIZE = 1048576

# Already packaged by non_ab_ota into the zip root — flash only.
_FLASH_ONLY = (
    ("recovery.img", "/dev/block/by-name/recovery"),
)

# (source name in IMAGES|RADIO, dest block, zip entry name or None, pad_to)
_IMAGES = (
    ("ramdisk.img", "/dev/block/by-name/ramdisk", None, None),
    # Boot-side vbmeta: empty flags=3 stub as vbmeta.img (NOT AOSP hashtree vbmeta)
    ("vbmeta_disabled.img", "/dev/block/by-name/vbmeta", "vbmeta.img", None),
    ("dtbo.img", "/dev/block/by-name/dtbo", None, None),
    # Huawei chained vbmeta slots (flags=3 stubs)
    ("vbmeta_system.img", "/dev/block/by-name/vbmeta_system", None, None),
    ("vbmeta_vendor.img", "/dev/block/by-name/vbmeta_vendor", None, None),
    ("vbmeta_odm.img", "/dev/block/by-name/vbmeta_odm", None, None),
    ("vbmeta_cust.img", "/dev/block/by-name/vbmeta_cust", None, None),
    ("vbmeta_hw_product.img", "/dev/block/by-name/vbmeta_hw_product", None, None),
    # recovery stack (SET D)
    ("recovery_ramdisk.img", "/dev/block/by-name/recovery_ramdisk", None, None),
    ("recovery_vendor.img", "/dev/block/by-name/recovery_vendor", None, None),
    ("recovery_vbmeta.img", "/dev/block/by-name/recovery_vbmeta", None, None),
)

_REQUIRED = {
    "ramdisk.img",
    "vbmeta_disabled.img",
    "recovery_ramdisk.img",
    "recovery_vendor.img",
    "recovery_vbmeta.img",
}


def FullOTA_InstallEnd(info):
    OTA_InstallEnd(info)


def IncrementalOTA_InstallEnd(info):
    OTA_InstallEnd(info)


def _ReadImage(info, basename):
    for prefix in ("RADIO/", "IMAGES/"):
        path = prefix + basename
        if path in info.input_zip.namelist():
            return info.input_zip.read(path)
    return None


def _Pad(data, size):
    if size is None or len(data) >= size:
        return data
    return data + (b"\0" * (size - len(data)))


def _Flash(info, zip_name, dest):
    info.script.Print("Flashing {} -> {}".format(zip_name, dest))
    info.script.AppendExtra(
        'package_extract_file("%s", "%s");' % (zip_name, dest))


def OTA_InstallEnd(info):
    info.script.Print(
        "TDTech OceanM: flash boot/ramdisk/vbmeta/dtbo + recovery SET D stack")

    for basename, dest in _FLASH_ONLY:
        _Flash(info, basename, dest)

    written = set()
    for basename, dest, zip_name, pad_to in _IMAGES:
        zip_name = zip_name or basename
        data = _ReadImage(info, basename)
        if data is None:
            if basename in _REQUIRED:
                raise common.ExternalError(
                    "OceanM OTA missing required image: {} (RADIO/ or IMAGES/)"
                    .format(basename))
            info.script.Print("Skip missing optional image: " + basename)
            continue

        data = _Pad(data, pad_to)
        if zip_name not in written:
            common.ZipWriteStr(info.output_zip, zip_name, data)
            written.add(zip_name)
        _Flash(info, zip_name, dest)
