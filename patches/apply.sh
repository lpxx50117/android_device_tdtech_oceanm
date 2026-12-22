#!/usr/bin/env bash
# Apply TDTech OceanM (TDT-MA01) device patches onto a LineageOS 24
# (lineage-24.0) source tree, including hardware/mediatek.
#
# Usage:
#   bash device/tdtech/oceanm/patches/apply.sh [--check] [SOURCE_ROOT]
#
# If SOURCE_ROOT is omitted, the script checks the current working directory
# and walks upward from its own directory looking for build/make.
set -euo pipefail

CHECK_ONLY=0
ROOT=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --check|-n)
      CHECK_ONLY=1
      shift
      ;;
    -h|--help)
      sed -n '2,9p' "$0"
      exit 0
      ;;
    -*)
      echo "Unknown option: $1" >&2
      exit 2
      ;;
    *)
      if [[ -n "$ROOT" ]]; then
        echo "Unexpected extra argument: $1" >&2
        exit 2
      fi
      ROOT="$1"
      shift
      ;;
  esac
done

PATCH_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

find_root() {
  local d
  if [[ -f "$PWD/build/make/core/soong_extra_config.mk" ]]; then
    echo "$PWD"
    return 0
  fi
  d="$PATCH_DIR"
  while [[ "$d" != "/" ]]; do
    if [[ -f "$d/build/make/core/soong_extra_config.mk" ]]; then
      echo "$d"
      return 0
    fi
    d="$(dirname "$d")"
  done
  return 1
}

if [[ -z "$ROOT" ]]; then
  if ! ROOT="$(find_root)"; then
    echo "Could not auto-detect LineageOS source root. Pass SOURCE_ROOT explicitly." >&2
    exit 2
  fi
fi

ROOT="$(cd "$ROOT" && pwd)"
TMPCFG="$(mktemp)"
trap 'rm -f "$TMPCFG"' EXIT
printf '[safe]\n\tdirectory = *\n' > "$TMPCFG"
export GIT_CONFIG_GLOBAL="$TMPCFG"
export GIT_CONFIG_SYSTEM=/dev/null

FAIL=0

apply_one() {
  local repo="$1"
  local label="$2"
  local patch="$PATCH_DIR/$label"

  if [[ ! -f "$patch" ]]; then
    echo "MISSING patch: $label"
    FAIL=1
    return 1
  fi

  if [[ ! -d "$ROOT/$repo" ]]; then
    echo "SKIP missing tree: $repo ($label)"
    return 0
  fi

  if (cd "$ROOT/$repo" && git apply --unsafe-paths --reverse --check "$patch") >/dev/null 2>&1; then
    echo "OK already: $label @ $repo"
    return 0
  fi

  if [[ "$CHECK_ONLY" -eq 1 ]]; then
    if (cd "$ROOT/$repo" && git apply --unsafe-paths --check "$patch") >/dev/null 2>&1; then
      echo "CAN apply: $label @ $repo"
    else
      echo "FAIL check: $label @ $repo"
      (cd "$ROOT/$repo" && git apply --unsafe-paths --check "$patch") 2>&1 | tail -8
      FAIL=1
    fi
    return 0
  fi

  if (cd "$ROOT/$repo" && git apply --unsafe-paths --check "$patch") >/dev/null 2>&1; then
    (cd "$ROOT/$repo" && git apply --unsafe-paths "$patch")
    echo "APPLIED: $label @ $repo"
    return 0
  fi

  echo "FAIL apply: $label @ $repo"
  (cd "$ROOT/$repo" && git apply --unsafe-paths --check "$patch") 2>&1 | tail -8
  FAIL=1
  return 1
}

echo "ROOT=$ROOT"
set +e
apply_one frameworks/opt/telephony 0201-telephony-oceanm-card2-huawei-manual-select.patch
apply_one frameworks/av 0202-OmxInfoBuilder-mtk-hevc-profile-levels.patch
apply_one packages/modules/Wifi 0203-wifi-standby-keep-connected.patch
apply_one packages/apps/CarrierConfig 0204-carrierconfig-vendor-xml-versioncode.patch
apply_one hardware/lineage/compat 0205-libui-shim-fence-abi-mtk-omx.patch
apply_one packages/modules/ImsMedia 0206-imsmedia-aaudio-voip-silence.patch
apply_one packages/modules/Connectivity 0207-connectivity-bpf-null-guards-4.14.patch
apply_one bionic 0208-bionic-spawn-close-range-4.14.patch
apply_one system/netd 0209-system-netd-4.14-bpf-and-tether.patch
apply_one packages/modules/DnsResolver 0210-dnsresolver-4.14-bpf-compat.patch
apply_one system/linkerconfig 0211-system-linkerconfig-a10-vendor-compat.patch
apply_one system/libhidl 0212-system-libhidl-lazy-utils.patch
apply_one system/memory/libmeminfo 0213-system-libmeminfo-4.14-compat.patch
apply_one bootable/recovery 0214-bootable-recovery-musb-usb-rebind.patch
apply_one frameworks/av 0215-frameworks-av-ccodec-compat.patch
apply_one frameworks/base 0216-frameworks-base-oceanm-hwui-services.patch
apply_one frameworks/native 0217-frameworks-native-gpumem-4.14.patch
apply_one packages/apps/FMRadio 0218-packages-apps-fmradio-oceanm.patch
apply_one packages/apps/SetupWizard 0219-packages-apps-setupwizard-oceanm.patch
apply_one packages/apps/Settings 0220-packages-apps-settings-hardware-info-and-wifi-standby.patch
apply_one build/make 0221-build-make-soong-extra-config-debuggable-bool.patch
apply_one hardware/mediatek 0222-hardware-mediatek-isolate-stock-prebuilt-conflicts.patch
apply_one packages/modules/Connectivity 0223-connectivity-libnetworkstats-bpf-map-init-4.14.patch
apply_one packages/modules/Connectivity 0224-connectivity-loopback-event-handler-ringbuf-softfail.patch
apply_one packages/modules/Connectivity 0225-connectivity-netbpfload-rc-stub-no-reboot.patch
apply_one system/core 0226-system-core-init-restore-magisk-hijack-after-overlay.patch
set -e

if [[ "$FAIL" -ne 0 ]]; then
  exit 1
fi

if [[ "$CHECK_ONLY" -eq 1 ]]; then
  echo "All OceanM patches OK."
else
  echo "Done."
fi
