#!/usr/bin/env sh
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
IMAGE="$ROOT/dist/liam_os_x86_64_installed.img"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-installed-test.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM
LOG="$WORK/serial.log"
VM_IMAGE="$WORK/nvme.img"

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
cp "$IMAGE" "$VM_IMAGE"

. "$ROOT/scripts/ovmf-pair.sh"
prepare_ovmf_pair "$WORK"

printf 'Running x86_64 installed-disk QEMU smoke test with %s...\n' "$OVMF_CODE"
printf 'Installed-disk log: %s\n' "$LOG"

# Keep the writable disposable backend: a read-only QEMU backend alone would
# hide unexpected writes. Where available, record NVMe write commands to help
# distinguish an ESP/firmware write from a native root-volume write.
set --
if qemu-system-x86_64 -trace help 2>/dev/null | grep -Fx pci_nvme_write >/dev/null; then
  set -- -trace enable=pci_nvme_write
fi
set +e
timeout 60s qemu-system-x86_64 "$@" \
  -display none -no-reboot \
  -monitor none \
  -serial stdio \
  -drive if=pflash,unit=0,format=raw,readonly=on,file="$OVMF_CODE" \
  -drive if=pflash,unit=1,format=raw,file="$OVMF_VARS" \
  -drive if=none,id=liamdisk,file="$VM_IMAGE",format=raw \
  -device nvme,drive=liamdisk,serial=liam-installed-root,bootindex=1 \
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
if ! cmp -s "$IMAGE" "$VM_IMAGE"; then
  echo "FAIL: NVMe installed boot modified disk (whole disk invariant retained)"
  echo "EFI directory listing before and after VM boot (diagnostic only):"
  mdir -i "$IMAGE@@1048576" -/ :: || true
  mdir -i "$VM_IMAGE@@1048576" -/ :: || true
  echo "First changed byte positions (1-based), old/new octal bytes:"
  cmp -l "$IMAGE" "$VM_IMAGE" | head -20 || true
  echo "NVMe write trace and storage diagnostic summary:"
  grep -Ei 'pci_nvme_write|Installed root|NVMe write|LiamFS read only|Disposable storage smoke' "$LOG" || true
  exit 1
fi

printf '%s\n' "x86_64 installed-disk NVMe read-only mount and disk integrity passed"
printf 'x86_64 installed-disk log: %s\n' "$LOG"
