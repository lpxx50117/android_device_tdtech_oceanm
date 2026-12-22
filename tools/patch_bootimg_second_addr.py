#!/usr/bin/env python3
"""Patch boot_img_hdr.second_addr (offset 28) before AVB hash footer is added."""
import struct
import sys
from pathlib import Path


def main() -> int:
    if len(sys.argv) != 3:
        print(f"usage: {sys.argv[0]} <boot.img> <second_addr>", file=sys.stderr)
        return 2
    path = Path(sys.argv[1])
    addr = int(sys.argv[2], 0)
    data = bytearray(path.read_bytes())
    if data[:8] != b"ANDROID!":
        print(f"{path}: not an Android boot image", file=sys.stderr)
        return 1
    old = struct.unpack_from("<I", data, 28)[0]
    struct.pack_into("<I", data, 28, addr)
    path.write_bytes(data)
    print(f"{path}: second_addr {old:#x} -> {addr:#x}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
