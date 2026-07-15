#!/usr/bin/env sh
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CORE="$ROOT/core"
ISO="$CORE/build/x86_64/liam_os_x86_64.iso"
LOG="${TMPDIR:-/tmp}/liam_os_x86_64_uefi.log"

find_ovmf_code() {
  for path in \
    /usr/share/OVMF/OVMF_CODE_4M.fd \
    /usr/share/OVMF/OVMF_CODE.fd \
    /usr/share/ovmf/OVMF.fd \
    /usr/share/qemu/OVMF.fd
  do
    if [ -f "$path" ]; then
      printf '%s\n' "$path"
      return 0
    fi
  done
  return 1
}

require_marker() {
  marker="$1"
  if ! grep -F "$marker" "$LOG" >/dev/null 2>&1; then
    printf 'Missing x86_64 UEFI marker: %s\n' "$marker"
    printf '%s\n' '--- UEFI serial log ---'
    cat "$LOG"
    exit 1
  fi
}

cd "$CORE"
make x86_64-iso

if ! command -v xorriso >/dev/null 2>&1; then
  printf '%s\n' "Missing tool: xorriso"
  exit 1
fi

if ! xorriso -indev "$ISO" -report_el_torito plain 2>/dev/null | grep -F "UEFI" >/dev/null 2>&1; then
  printf '%s\n' "x86_64 UEFI El Torito boot image missing from ISO"
  printf '%s\n' "Install GRUB x86_64-efi modules, for example grub-efi-amd64-bin on Ubuntu/Debian,"
  printf '%s\n' "or add a native EFI loader, then rebuild the ISO."
  exit 1
fi

OVMF_CODE="$(find_ovmf_code || true)"
if [ -z "$OVMF_CODE" ]; then
  printf '%s\n' "Missing OVMF firmware for QEMU UEFI validation"
  exit 1
fi

printf 'Running x86_64 UEFI QEMU smoke test with %s...\n' "$OVMF_CODE"
printf 'UEFI log: %s\n' "$LOG"

set +e
timeout 60s qemu-system-x86_64 \
  -display none \
  -monitor none \
  -serial stdio \
  -drive if=pflash,format=raw,readonly=on,file="$OVMF_CODE" \
  -cdrom "$ISO" >"$LOG" 2>&1
status=$?
set -e

if [ "$status" -ne 0 ] && [ "$status" -ne 124 ]; then
  cat "$LOG"
  exit "$status"
fi

require_marker "boot-pipeline: GRUB ready"
require_marker "boot-pipeline: Kernel ready"
require_marker "Liam_OS x86_64 shell online"

printf '%s\n' "x86_64 UEFI smoke test passed"
printf 'x86_64 UEFI log: %s\n' "$LOG"
