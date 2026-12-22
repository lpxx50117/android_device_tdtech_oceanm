#!/usr/bin/env python3
"""Regenerate RIL ABI shim libs for OceanM bring-up.

1) libmtkutils.so — localize SharedBuffer + String16 exports so A17 libbinder's
   String16 binds to A17 libutils (MTK copies crash A17 String16 objects).
2) libsysenv.so — add DT_NEEDED libbase_basename_compat.so (Basename ABI for
   A10 libsysenv). Prefer DT_NEEDED over LD_PRELOAD: libteec_vendor kills
   processes that set LD_PRELOAD.
"""
from __future__ import annotations

import shutil
import subprocess
import sys
from pathlib import Path

try:
    from elftools.elf.elffile import ELFFile
except ImportError as e:
    sys.exit(f"pyelftools required: {e}")

ROOT = Path(__file__).resolve().parents[1]
PROP = ROOT.parents[2] / "vendor/tdtech/oceanm/proprietary/vendor/lib64"
OUT = ROOT / "prebuilts/lib64"
PREFIXES = (
    b"_ZN7android12SharedBuffer",
    b"_ZNK7android12SharedBuffer",
    b"_ZN7android8String16",
    b"_ZNK7android8String16",
)


def localize_mtkutils(src: Path, dst: Path) -> None:
    shutil.copy(src, dst)
    with dst.open("r+b") as f:
        elf = ELFFile(f)
        dynsym = elf.get_section_by_name(".dynsym")
        entry_size = dynsym["sh_entsize"]
        sym_off = dynsym["sh_offset"]
        n = 0
        for i, sym in enumerate(dynsym.iter_symbols()):
            nb = sym.name.encode() if sym.name else b""
            if any(nb.startswith(p) for p in PREFIXES):
                pos = sym_off + i * entry_size + 4
                f.seek(pos)
                st_info = ord(f.read(1))
                typ = st_info & 0xF
                bind = st_info >> 4
                if bind != 0:
                    f.seek(pos)
                    f.write(bytes([(0 << 4) | typ]))
                    n += 1
    print(f"libmtkutils: localized {n} String16/SharedBuffer symbols -> {dst}")


def patch_sysenv(src: Path, dst: Path) -> None:
    shutil.copy(src, dst)
    subprocess.check_call(["patchelf", "--add-needed", "libbase_basename_compat.so", str(dst)])
    print(f"libsysenv: DT_NEEDED libbase_basename_compat.so -> {dst}")


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    localize_mtkutils(PROP / "libmtkutils.so", OUT / "libmtkutils.so"  # installed to vendor/lib64/oceanm_ril/)
    # Stock libsysenv from device proprietary or live pull
    src_sys = PROP / "libsysenv.so"
    if not src_sys.exists():
        sys.exit(f"missing {src_sys} — extract from vendor image first")
    patch_sysenv(src_sys, OUT / "libsysenv.so")


if __name__ == "__main__":
    main()
