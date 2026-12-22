#!/usr/bin/env bash
# A10 libnvram needs Basename/Trim(string); A17 libbase dropped those ABIs.
# Add DT_NEEDED libbase_basename_compat.so (same approach as libsysenv in
# patch_ril_abi_libs.py). Prefer DT_NEEDED over LD_PRELOAD for HAL processes.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PROP="$ROOT/../../vendor/tdtech/oceanm/proprietary/vendor"
for f in "$PROP/lib64/libnvram.so" "$PROP/lib/libnvram.so"; do
  [[ -f "$f" ]] || { echo "missing $f"; exit 1; }
  if readelf -d "$f" | grep -q 'libbase_basename_compat.so'; then
    echo "already patched: $f"
    continue
  fi
  patchelf --add-needed libbase_basename_compat.so "$f"
  echo "patched: $f"
done
