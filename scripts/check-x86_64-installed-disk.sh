#!/usr/bin/env sh
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
IMAGE="$ROOT/dist/liam_os_x86_64_installed.img"
LOG="${TMPDIR:-/tmp}/liam_os_x86_64_installed_disk.log"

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
    printf 'Missing installed-disk marker: %s\n' "$marker"
    printf '%s\n' '--- installed-disk serial log ---'
    cat "$LOG"
    exit 1
  fi
}

"$ROOT/scripts/build-x86_64-installed-image.sh" >/dev/null
"$ROOT/scripts/check-gpt-image.sh" --installed "$IMAGE"

OVMF_CODE="$(find_ovmf_code || true)"
if [ -z "$OVMF_CODE" ]; then
  printf '%s\n' "Missing OVMF firmware for installed-disk validation"
  exit 1
fi

printf 'Running x86_64 installed-disk QEMU smoke test with %s...\n' "$OVMF_CODE"
printf 'Installed-disk log: %s\n' "$LOG"

set +e
timeout 60s qemu-system-x86_64 \
  -display none \
  -monitor none \
  -serial stdio \
  -drive if=pflash,format=raw,readonly=on,file="$OVMF_CODE" \
  -drive if=none,id=liamdisk,file="$IMAGE",format=raw,readonly=on \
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

printf '%s\n' "x86_64 installed-disk smoke test passed"
printf 'x86_64 installed-disk log: %s\n' "$LOG"
