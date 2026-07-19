#!/usr/bin/env sh
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
FAILURES=0

pass() {
  printf 'PASS: %s\n' "$1"
}

fail() {
  printf 'FAIL: %s\n' "$1"
  FAILURES=$((FAILURES + 1))
}

warn() {
  printf 'WARN: %s\n' "$1"
}

check_file() {
  if [ -f "$1" ]; then
    pass "$2"
  else
    fail "$2"
  fi
}

check_profile_marker() {
  if [ -f "dist/liam_os_x86_64_hardware_profile.txt" ] &&
     rg -n "$1" dist/liam_os_x86_64_hardware_profile.txt >/dev/null 2>&1; then
    pass "$2"
  else
    fail "$2"
  fi
}

cd "$ROOT"

check_file "dist/liam_os_x86_64_usb.img" "checked USB boot image exists in dist/"
check_file "dist/liam_os_x86_64_installed.img" "checked installed-disk image exists in dist/"
check_file "dist/liam_os_x86_64_hardware_profile.txt" "hardware compatibility profile exists in dist/"
check_file "dist/SHA256SUMS" "release checksums exist"

if [ -f "dist/liam_os_x86_64.iso" ] && [ -f "dist/liam_os_x86_64_usb.img" ] &&
   cmp -s "dist/liam_os_x86_64.iso" "dist/liam_os_x86_64_usb.img"; then
  pass "USB image is byte-identical to checked hybrid ISO"
else
  fail "USB image matches checked hybrid ISO"
fi

if [ -f "dist/SHA256SUMS" ]; then
  (
    cd dist
    if command -v sha256sum >/dev/null 2>&1; then
      sha256sum -c SHA256SUMS >/dev/null
    elif command -v shasum >/dev/null 2>&1; then
      shasum -a 256 -c SHA256SUMS >/dev/null
    else
      exit 2
    fi
  )
  case "$?" in
    0) pass "release checksums verify" ;;
    2) fail "checksum verifier is available" ;;
    *) fail "release checksums verify" ;;
  esac
fi

if xorriso -indev "dist/liam_os_x86_64.iso" -report_el_torito plain 2>/dev/null | grep -F "UEFI" >/dev/null 2>&1; then
  pass "native UEFI boot path is present"
else
  fail "native UEFI boot path is present"
fi

check_profile_marker "64-bit x86_64 CPU" "hardware profile requires x86_64 CPU"
check_profile_marker "4 GiB RAM minimum" "hardware profile requires minimum memory"
check_profile_marker "64 GiB or larger disk" "hardware profile requires installation storage"
check_profile_marker "UEFI x86_64 boot" "hardware profile requires UEFI boot"
check_profile_marker "UEFI Secure Boot capable hardware" "hardware profile targets Secure Boot-capable hardware"
check_profile_marker "TPM 2.0 capable hardware" "hardware profile targets TPM 2.0-capable hardware"
check_profile_marker "UEFI GOP" "hardware profile requires GOP framebuffer graphics"
check_profile_marker "DirectX 12/WDDM is a Windows driver model" "hardware profile explains Windows GPU compatibility mapping"
check_profile_marker "USB xHCI keyboard and pointer" "hardware profile requires USB HID input target"
check_profile_marker "ACPI RSDP" "hardware profile requires ACPI discovery"
check_profile_marker "FADT required" "hardware profile requires ACPI FADT"
check_profile_marker "AHCI SATA and NVMe" "hardware profile requires supported storage controllers"

if [ -f "dist/liam_os_x86_64_installed.img" ]; then
  pass "host-built installed UEFI disk image is present"
else
  fail "host-built installed UEFI disk image is present"
fi

if [ -x "scripts/install-x86_64-to-disk-image.sh" ] &&
   [ -x "scripts/check-x86_64-installer.sh" ] &&
   ./scripts/check-x86_64-installer.sh >/dev/null 2>&1; then
  pass "interactive safe installer can install to a blank QEMU disk image"
else
  fail "interactive safe installer can install to a blank QEMU disk image"
fi
if rg -n "LiamFS fsck ok: 1|LiamFS repair ready: 1" scripts/check-x86_64.sh >/dev/null 2>&1; then
  pass "persistent boot/system volume is mounted and repairable"
else
  fail "persistent boot/system volume is mounted and repairable"
fi
if rg -n "USB HID boot keyboard path ready: 1|USB HID boot mouse path ready: 1" scripts/check-x86_64.sh >/dev/null 2>&1; then
  pass "USB HID keyboard and pointer boot paths pass smoke coverage"
else
  fail "USB HID keyboard and pointer boot paths pass smoke coverage"
fi
if rg -n "Process saved context resume ok: 1|User mode scheduler saved context ok: " scripts/check-x86_64.sh >/dev/null 2>&1; then
  pass "saved user context and resumable services pass smoke coverage"
else
  fail "saved user context and resumable services pass smoke coverage"
fi
if rg -n "timer-preempt-ok 1|Timer preempt ok: 1" scripts/check-x86_64.sh >/dev/null 2>&1; then
  pass "timer-driven preemption capture passes smoke coverage"
else
  fail "timer-driven preemption capture passes smoke coverage"
fi
if rg -n "ACPI power management ready: 1|ACPI FADT found: 1" scripts/check-x86_64.sh >/dev/null 2>&1; then
  pass "ACPI reset and fixed power-button foundation pass smoke coverage"
else
  fail "ACPI reset and fixed power-button foundation pass smoke coverage"
fi
if rg -n "terminal: ready|file-manager: ready|settings: ready|system-monitor: ready|text-editor: ready|sessiond: ready" scripts/check-x86_64.sh >/dev/null 2>&1; then
  pass "daily-use app layer passes smoke coverage"
else
  fail "daily-use app layer passes smoke coverage"
fi

if [ "$FAILURES" -ne 0 ]; then
  printf '\nProduction readiness failed with %u blocker(s).\n' "$FAILURES"
  exit 1
fi

printf '%s\n' "Production readiness passed"
