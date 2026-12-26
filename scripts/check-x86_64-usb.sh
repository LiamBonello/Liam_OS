#!/usr/bin/env sh
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
IMAGE="${1:-$ROOT/dist/liam_os_x86_64_usb.img}"
MODE="${2:-}"
case "$MODE" in ""|--interactive) ;; *) echo "Invalid USB mode" >&2; exit 2 ;; esac
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-usb-test.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM
LOG="$WORK/serial.log"
test -f "$IMAGE" && test ! -L "$IMAGE"
"$ROOT/scripts/check-gpt-image.sh" "$IMAGE"
. "$ROOT/scripts/ovmf-pair.sh"
prepare_ovmf_pair "$WORK"

# This validates the actual raw USB artifact and a modern/larger RAM configuration.
# Read-only disk protects the generated image and catches unexpected write requests.
# Real machines can also contain internal SATA and NVMe drives. Keep writable
# disposable sentinels attached and require their complete bytes to stay intact.
for disk in sata nvme; do
  truncate -s 64M "$WORK/$disk.img"
  printf 'Liam live USB sentinel %s' "$disk" | dd of="$WORK/$disk.img" bs=1 seek=8192 conv=notrunc status=none
  cp "$WORK/$disk.img" "$WORK/$disk.before"
done
set -- qemu-system-x86_64 \
  -m 2048 -display none -monitor none -serial stdio -no-reboot \
  -d cpu_reset,guest_errors -D "$WORK/qemu-debug.log" \
  -drive if=pflash,unit=0,format=raw,readonly=on,file="$OVMF_CODE" \
  -drive if=pflash,unit=1,format=raw,file="$OVMF_VARS" \
  -device qemu-xhci,id=xhci \
  -drive if=none,id=liamusb,file="$IMAGE",format=raw,readonly=on \
  -device usb-storage,bus=xhci.0,drive=liamusb,bootindex=1 \
  -drive if=none,id=sentinelsata,file="$WORK/sata.img",format=raw \
  -device ich9-ahci,id=ahci \
  -device ide-hd,drive=sentinelsata,bus=ahci.0 \
  -drive if=none,id=sentinelnvme,file="$WORK/nvme.img",format=raw \
  -device nvme,drive=sentinelnvme,serial=liam-live-sentinel
if [ "$MODE" = "--interactive" ]; then
  "$@"
  exit $?
fi
status=0
timeout 75s "$@" >"$LOG" 2>&1 || status=$?
if [ "$status" -ne 124 ]; then
  echo "FAIL: live VM exited unexpectedly ($status)" >&2
  cat "$LOG"; tail -100 "$WORK/qemu-debug.log" >&2; exit 1
fi
for marker in "boot-pipeline: GRUB ready" "boot-pipeline: Kernel ready" "Memory protection: NX and supervisor write protect enabled" "Boot paging activation ready: 1" "Liam_OS x86_64 shell online" "Framebuffer terminal ready: 1" "USB HID xHCI MMIO mapped: 1" "Storage AHCI MMIO mapped: 1" "Storage NVMe MMIO mapped: 1" "Disposable storage smoke enabled: 0"; do
  if ! grep -F "$marker" "$LOG" >/dev/null; then
    echo "Missing USB marker: $marker" >&2
    cat "$LOG"
    exit 1
  fi
done
for disk in sata nvme; do
  cmp -s "$WORK/$disk.img" "$WORK/$disk.before" || { echo "FAIL: live USB modified $disk"; exit 1; }
done
echo "x86_64 raw UEFI USB boot, framebuffer terminal and attached-disk integrity passed (2 GiB VM)"
