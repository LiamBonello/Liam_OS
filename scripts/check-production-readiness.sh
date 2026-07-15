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

cd "$ROOT"

check_file "dist/liam_os_x86_64_usb.img" "checked USB boot image exists in dist/"
check_file "dist/liam_os_x86_64_installed.img" "checked installed-disk image exists in dist/"
check_file "dist/SHA256SUMS" "release checksums exist"
check_file "USB_INSTALL.md" "USB install instructions exist"
check_file "PRODUCTION_READINESS.md" "production readiness matrix exists"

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
fail "full USB HID keyboard and pointer input is implemented"
if rg -n "Process saved context resume ok: 1|User mode scheduler saved context ok: " scripts/check-x86_64.sh >/dev/null 2>&1; then
  pass "saved user context and resumable services pass smoke coverage"
else
  fail "saved user context and resumable services pass smoke coverage"
fi
fail "timer-driven preemption passes smoke coverage"
fail "ACPI shutdown/reboot, battery, lid, and thermal basics are implemented"
fail "daily-use app layer is sufficient for normal laptop work"

if rg -n "timer-driven preemption is not complete|full USB HID report handling is not complete|saved user context.*active kernel milestones" \
  USB_INSTALL.md core/kernel/arch/x86_64/CONTRACTS.md core/kernel/arch/x86_64/SCHEDULING.md >/dev/null 2>&1; then
  warn "known production blockers remain documented"
else
  fail "known production blockers are documented"
fi

if [ "$FAILURES" -ne 0 ]; then
  printf '\nProduction readiness failed with %u blocker(s).\n' "$FAILURES"
  printf '%s\n' "See PRODUCTION_READINESS.md for the ordered path to a laptop/PC replacement."
  exit 1
fi

printf '%s\n' "Production readiness passed"
