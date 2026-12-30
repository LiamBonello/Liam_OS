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

if [ -f "dist/liam_os_x86_64_usb.img" ] && make check-x86_64-usb; then
  pass "raw GPT/EFI USB image boots in a 2 GiB UEFI VM"
else
  fail "raw GPT/EFI USB image boot"
fi

if [ -f "dist/SHA256SUMS" ]; then
  if (
    cd dist
    if command -v sha256sum >/dev/null 2>&1; then
      sha256sum -c SHA256SUMS >/dev/null
    elif command -v shasum >/dev/null 2>&1; then
      shasum -a 256 -c SHA256SUMS >/dev/null
    else
      exit 2
    fi
  ); then
    pass "release checksums verify"
  else
    fail "release checksums verify"
  fi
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
# Inspecting test source for marker strings is not evidence that a guest booted.
# Run real checks. These establish a development baseline, not a production certification.
if make check-storage-safety-host check-memory-safety-host check-installer-safety-host check-gpt-safety-host check-update-safety-host; then
  pass "host storage, GPT, memory, installer and update safety regressions passed"
else
  fail "host safety regressions"
fi
if make check-x86_64; then
  pass "disposable VM runtime smoke passed"
else
  fail "disposable VM runtime smoke"
fi
if [ -f "dist/liam_os_x86_64.iso" ] &&
   LIAM_OS_TEST_ISO="$ROOT/dist/liam_os_x86_64.iso" ./scripts/check-x86_64-disk-safety.sh; then
  pass "release ISO normal boot left attached VM disks unchanged"
else
  fail "release ISO normal-boot disk safety"
fi

# Intentional release blocker: no partition-aware writable installed system exists yet.
fail "physical writable installation and scalable native writable filesystem are not implemented; only host-staged bounded snapshots are transactional; normal boots keep storage offline"
fail "native OTA update, production trust chain, bootloader trial/recovery and transport are not implemented"

if [ "$FAILURES" -ne 0 ]; then
  printf '\nProduction readiness failed with %u blocker(s).\n' "$FAILURES"
  exit 1
fi

printf '%s\n' "Production readiness passed"
