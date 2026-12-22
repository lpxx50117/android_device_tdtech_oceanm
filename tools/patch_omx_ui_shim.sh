#!/bin/bash
# Add DT_NEEDED libui_shim.so to MTK OMX video blobs (A10 GraphicBufferMapper ABI).
# Run after extracting proprietary blobs from /mnt/g/tools/MIO/super.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../../../../.." && pwd)"
PROP="$ROOT/vendor/tdtech/oceanm/proprietary/vendor/lib"
PATCHELF="${PATCHELF:-$ROOT/prebuilts/extract-tools/linux-x86/bin/patchelf-0_17_2}"
for f in libMtkOmxVdecEx.so libMtkOmxVenc.so; do
  p="$PROP/$f"
  [[ -f "$p" ]] || { echo "missing $p"; exit 1; }
  if llvm-readelf -d "$p" | grep -q '\[libui_shim\.so\]'; then
    echo "already patched: $f"
  else
    "$PATCHELF" --add-needed libui_shim.so "$p"
    echo "patched: $f"
  fi
done
