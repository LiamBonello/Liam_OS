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

# Never attach host disks. Test marked disposable update fixtures, not just
# arbitrary blank drives, so unintended entry into the update test is detectable.
python3 "$ROOT/scripts/vm-update-fixture.py" create "$WORK/ahci.img" "$WORK/nvme.img"
for drive in ahci nvme; do
  printf '%s' "foreign disk sentinel" | dd of="$WORK/$drive.img" bs=1 seek=8192 conv=notrunc status=none
  cp "$WORK/$drive.img" "$WORK/$drive.before"
done

# Repackage the exact distributed kernel with the destructive boot token.
# The separate disposable kernel accepts that token; this kernel must not.
mkdir -p "$WORK/injected/boot/grub"
xorriso -osirrox on -indev "$ISO" -extract /boot/kernel.elf "$WORK/injected/boot/kernel.elf" >/dev/null 2>&1
cp "$ROOT/core/boot/grub-x86_64-storage-smoke.cfg" "$WORK/injected/boot/grub/grub.cfg"
grub-mkrescue -o "$WORK/injected.iso" "$WORK/injected" >/dev/null 2>&1

for image in "$ISO" "$WORK/injected.iso"; do
  set +e
  timeout 60s qemu-system-x86_64 \
    -display none -monitor none -serial stdio -net none \
    -boot d -cdrom "$image" \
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
  for marker in "Disposable storage smoke enabled: 0" "Installed root read-only requested: 0" "Block write requests: 0" "Liam_OS x86_64 shell online"; do
    if ! grep -Fx "$marker" "$WORK/serial.log" >/dev/null; then
      # Serial console may include CRLF.
      if ! tr -d '\r' <"$WORK/serial.log" | grep -Fx "$marker" >/dev/null; then
        cat "$WORK/serial.log"
        printf 'Missing normal-boot marker: %s\n' "$marker" >&2
        exit 1
      fi
    fi
  done
  if grep -F 'durable update fixture:' "$WORK/serial.log" >/dev/null; then
    echo "FAIL: standard kernel entered the destructive fixture test" >&2
    exit 1
  fi
  for drive in ahci nvme; do
    if ! cmp -s "$WORK/$drive.img" "$WORK/$drive.before"; then
      printf 'FAIL: normal kernel modified the attached %s disk\n' "$drive" >&2
      exit 1
    fi
  done
done
printf '%s\n' "PASS: standard kernel left both VM disks byte-identical with and without destructive token"
