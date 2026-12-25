#!/usr/bin/env sh
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${TMPDIR:-/tmp}/liam_os_installer_check.$$"
IMAGE="$WORK/liam_os_installed_from_blank.img"
LOG="${TMPDIR:-/tmp}/liam_os_x86_64_installer.log"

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
    printf 'Missing installer marker: %s\n' "$marker"
    printf '%s\n' '--- installer serial log ---'
    cat "$LOG"
    exit 1
  fi
}

cleanup() {
  rm -rf "$WORK"
}

trap cleanup EXIT INT TERM

mkdir -p "$WORK"
"$ROOT/scripts/install-x86_64-to-disk-image.sh" --yes --installed "$IMAGE" >/dev/null

OVMF_CODE="$(find_ovmf_code || true)"
if [ -z "$OVMF_CODE" ]; then
  printf '%s\n' "Missing OVMF firmware for installer validation"
  exit 1
fi

printf 'Running x86_64 installer QEMU smoke test with %s...\n' "$OVMF_CODE"
printf 'Installer log: %s\n' "$LOG"

set +e
timeout 60s qemu-system-x86_64 \
  -display none \
  -monitor none \
  -serial stdio \
  -drive if=pflash,format=raw,readonly=on,file="$OVMF_CODE" \
  -drive if=none,id=liamdisk,file="$IMAGE",format=raw \
  -device virtio-blk-pci,drive=liamdisk \
  -boot c >"$LOG" 2>&1
status=$?
set -e

if [ "$status" -ne 0 ] && [ "$status" -ne 124 ]; then
  cat "$LOG"
  exit "$status"
fi

require_marker "boot-pipeline: GRUB ready"
require_marker "boot-pipeline: Kernel ready"
require_marker "Liam_OS x86_64 shell online"

printf '%s\n' "x86_64 installer smoke test passed"
printf 'x86_64 installer log: %s\n' "$LOG"
