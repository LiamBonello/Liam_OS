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
# Commit a file to the inactive root bank in a disposable isolated partition.
# Then attach only the installed disk to a new VM (no USB or ISO).
dd if="$IMAGE" of="$WORK/root.img" bs=512 skip=133120 count=32768 status=none
"$ROOT/scripts/check-gpt-image.sh" --test-root-save "$WORK/root.img"
python3 "$ROOT/tests/root_snapshot_image.py" "$IMAGE" "$WORK/root.img"
dd if="$WORK/root.img" of="$IMAGE" bs=512 seek=133120 count=32768 conv=notrunc status=none
"$ROOT/scripts/check-gpt-image.sh" --installed "$IMAGE"
cp "$IMAGE" "$WORK/before.img"

. "$ROOT/scripts/ovmf-pair.sh"
boot_and_check() {
  expected_saved="$1"
  expected_generation="$2"
  prepare_ovmf_pair "$WORK"
  printf 'Running installed AHCI boot (snapshot generation %s)...\n' "$expected_generation"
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
  require_marker "Installed root saved file ready: $expected_saved"
  require_marker "Installed update journal read-only ready: 1"
  require_marker "Installed root block writes: 0"
  require_marker "LiamFS read only: 1"
  # Compare parsed generation as a whole value, independent of hex padding.
  python3 - "$LOG" "$expected_generation" <<'PYTHON'
import re,sys
log=open(sys.argv[1]).read()
values=re.findall(r"^Installed root snapshot generation: (0x[0-9a-fA-F]+)\s*$",log,re.M)
assert len(values)==1 and int(values[0],16)==int(sys.argv[2]), values
PYTHON
  if ! cmp -s "$WORK/before.img" "$IMAGE"; then
    echo "FAIL: AHCI installed boot modified disk (whole disk invariant retained)"
    cmp -l "$WORK/before.img" "$IMAGE" | head -20 || true
    grep -Ei 'Installed root|AHCI write|LiamFS read only|Disposable storage smoke' "$LOG" || true
    exit 1
  fi
}

boot_and_check 1 2
# Simulate damage to the newest bank while leaving the earlier bank and
# record byte-identical. Boot again from the same internal disk, no USB.
printf '\000' | dd of="$IMAGE" bs=1 seek=$(((133120+8+128+64)*512)) conv=notrunc status=none
"$ROOT/scripts/check-gpt-image.sh" --installed "$IMAGE"
cp "$IMAGE" "$WORK/before.img"
boot_and_check 0 1
printf '%s\n' "x86_64 installer AHCI saved-file and previous-generation recovery boots passed; no guest disk writes"
printf 'x86_64 installer log: %s\n' "$LOG"
