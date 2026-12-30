#!/usr/bin/env sh
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-installer-check.XXXXXXXX")"
IMAGE="$WORK/liam_os_installed_from_blank.img"
LOG="$WORK/serial.log"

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
cp "$IMAGE" "$WORK/before.img"

. "$ROOT/scripts/ovmf-pair.sh"
prepare_ovmf_pair "$WORK"

printf 'Running x86_64 installer QEMU smoke test with %s...\n' "$OVMF_CODE"
printf 'Installer log: %s\n' "$LOG"

set +e
timeout 60s qemu-system-x86_64 \
  -display none -no-reboot \
  -monitor none \
  -serial stdio \
  -drive if=pflash,unit=0,format=raw,readonly=on,file="$OVMF_CODE" \
  -drive if=pflash,unit=1,format=raw,file="$OVMF_VARS" \
  -drive if=none,id=liamdisk,file="$IMAGE",format=raw \
  -device ich9-ahci,id=ahci \
  -device ide-hd,drive=liamdisk,bus=ahci.0,bootindex=1 \
  -boot c >"$LOG" 2>&1
status=$?
set -e

if [ "$status" -ne 124 ]; then
  echo "FAIL: installed VM exited unexpectedly ($status)" >&2
  cat "$LOG"
  exit 1
fi

require_marker "boot-pipeline: GRUB ready"
require_marker "boot-pipeline: Kernel ready"
require_marker "Native update integrity selftest: 1"
require_marker "Native update journal selftest: 1"
require_marker "Native update store RAM selftest: 1"
require_marker "Liam_OS x86_64 shell online"
require_marker "Installed root read-only ready: 1"
require_marker "Installed update journal read-only ready: 1"
require_marker "Installed root block writes: 0"
require_marker "LiamFS read only: 1"
if ! cmp -s "$WORK/before.img" "$IMAGE"; then
  echo "FAIL: AHCI installed boot modified disk (whole disk invariant retained)"
  cmp -l "$WORK/before.img" "$IMAGE" | head -20 || true
  grep -Ei 'Installed root|AHCI write|LiamFS read only|Disposable storage smoke' "$LOG" || true
  exit 1
fi

printf '%s\n' "x86_64 installer AHCI read-only mount and disk integrity passed"
printf 'x86_64 installer log: %s\n' "$LOG"
