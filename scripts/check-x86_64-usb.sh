#!/usr/bin/env sh
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
IMAGE="${1:-$ROOT/dist/liam_os_x86_64_usb.img}"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-usb-test.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM
LOG="$WORK/serial.log"
test -f "$IMAGE" && test ! -L "$IMAGE"
OVMF_CODE=""
for path in /usr/share/OVMF/OVMF_CODE_4M.fd /usr/share/OVMF/OVMF_CODE.fd /usr/share/ovmf/OVMF.fd; do
  if [ -f "$path" ]; then OVMF_CODE="$path"; break; fi
done
if [ -z "$OVMF_CODE" ]; then echo "Missing OVMF firmware" >&2; exit 1; fi

# This validates the actual raw USB artifact and a modern/larger RAM configuration.
# Read-only disk protects the generated image and catches unexpected write requests.
status=0
timeout 75s qemu-system-x86_64 \
  -m 2048 -display none -monitor none -serial stdio -no-reboot \
  -drive if=pflash,format=raw,readonly=on,file="$OVMF_CODE" \
  -device qemu-xhci,id=xhci \
  -drive if=none,id=liamusb,file="$IMAGE",format=raw,readonly=on \
  -device usb-storage,bus=xhci.0,drive=liamusb,bootindex=1 >"$LOG" 2>&1 || status=$?
if [ "$status" -ne 0 ] && [ "$status" -ne 124 ]; then cat "$LOG"; exit "$status"; fi
for marker in "boot-pipeline: GRUB ready" "boot-pipeline: Kernel ready" "Memory protection: NX and supervisor write protect enabled" "Liam_OS x86_64 shell online"; do
  if ! grep -F "$marker" "$LOG" >/dev/null; then
    echo "Missing USB marker: $marker" >&2
    cat "$LOG"
    exit 1
  fi
done
echo "x86_64 raw UEFI USB boot smoke test passed (2 GiB VM)"
