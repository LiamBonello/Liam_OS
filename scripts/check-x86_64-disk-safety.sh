#!/usr/bin/env sh
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ISO="${LIAM_OS_TEST_ISO:-$ROOT/core/build/x86_64/liam_os_x86_64.iso}"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-disk-safety.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM

if [ -z "${LIAM_OS_TEST_ISO:-}" ]; then
  make -C "$ROOT/core" x86_64-iso
fi

# Never attach host disks. The test only operates on temporary regular files.
for drive in ahci nvme; do
  truncate -s 64M "$WORK/$drive.img"
  printf '%s' "foreign disk sentinel" | dd of="$WORK/$drive.img" bs=1 seek=4096 conv=notrunc status=none
  cp "$WORK/$drive.img" "$WORK/$drive.before"
done

set +e
timeout 60s qemu-system-x86_64 \
  -display none -monitor none -serial stdio -net none \
  -boot d -cdrom "$ISO" \
  -device ich9-ahci,id=ahci \
  -drive if=none,id=ahcidisk,file="$WORK/ahci.img",format=raw \
  -device ide-hd,drive=ahcidisk,bus=ahci.0 \
  -drive if=none,id=nvmedisk,file="$WORK/nvme.img",format=raw \
  -device nvme,drive=nvmedisk,serial=liam-safe-test \
  >"$WORK/serial.log" 2>&1
status=$?
set -e

if [ "$status" -ne 0 ] && [ "$status" -ne 124 ]; then
  cat "$WORK/serial.log"
  exit "$status"
fi

for marker in "Disposable storage smoke enabled: 0" "Liam_OS x86_64 shell online"; do
  if ! grep -F "$marker" "$WORK/serial.log" >/dev/null; then
    cat "$WORK/serial.log"
    printf 'Missing normal-boot marker: %s\n' "$marker" >&2
    exit 1
  fi
done

for drive in ahci nvme; do
  if ! cmp -s "$WORK/$drive.img" "$WORK/$drive.before"; then
    printf 'FAIL: normal boot modified the attached %s disk\n' "$drive" >&2
    exit 1
  fi
done
printf '%s\n' "PASS: normal boot reached the shell and left both VM disks byte-identical"
