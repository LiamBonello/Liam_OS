#!/usr/bin/env sh
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-installer-host.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM
mkdir "$WORK/bin" "$WORK/output"
for tool in grub-mkstandalone mcopy mmd; do
  printf '%s\n' '#!/bin/sh' 'exit 0' > "$WORK/bin/$tool"
  chmod +x "$WORK/bin/$tool"
done
# Use independent synthetic GPT and FAT boot sectors, not a bypass of the
# production validator. The mocked filesystem formatter requires the bounded
# standalone partition file and the exact declared sector count.
export LIAM_TEST_FIXTURE="$ROOT/tests/gpt_image_fixture.py"
cat > "$WORK/bin/sgdisk" <<'MOCK'
#!/bin/sh
set -eu
mode=gpt
guid=""
for arg in "$@"; do
  case "$arg" in --typecode=2:*) mode=gpt-installed ;; --partition-guid=2:*) guid="${arg#--partition-guid=2:}" ;; esac
  target="$arg"
done
if [ "$mode" = gpt-installed ]; then
  test -n "$guid"
  exec python3 "$LIAM_TEST_FIXTURE" "$mode" "$target" "$guid"
fi
exec python3 "$LIAM_TEST_FIXTURE" "$mode" "$target"
MOCK
cat > "$WORK/bin/mformat" <<'MOCK'
#!/bin/sh
set -eu
[ "$1" = "-i" ]
target="$2"
shift 2
[ "$1" = "-F" ] && [ "$2" = "-T" ] && [ "$3" = "131072" ]
exec python3 "$LIAM_TEST_FIXTURE" fat "$target"
MOCK
chmod +x "$WORK/bin/sgdisk" "$WORK/bin/mformat"
printf '%s\n' '#!/bin/sh' 'exit 1' > "$WORK/bin/make"
chmod +x "$WORK/bin/make"
export PATH="$WORK/bin:$PATH"

cd "$WORK/output"
printf 'preserve me\n' > existing.img
ln -s existing.img linked.img
ln -s missing.img dangling.img
mkdir directory.img
for target in linked.img dangling.img directory.img /dev/null; do
  if "$ROOT/scripts/install-x86_64-to-disk-image.sh" --yes "$target" >/dev/null 2>&1; then
    echo "Unexpected acceptance of $target" >&2
    exit 1
  fi
done
# Failure while building must preserve the existing image.
if "$ROOT/scripts/install-x86_64-to-disk-image.sh" --yes existing.img >/dev/null 2>&1; then
  echo "Unexpected successful build" >&2; exit 1
fi
test "$(cat existing.img)" = "preserve me"
test -L linked.img
test -L dangling.img
test ! -e missing.img
# Simulate successful image creation; confirm relative output resolves to the invoking directory.
printf '%s\n' '#!/bin/sh' 'exit 0' > "$WORK/bin/make"
LIAM_OS_INSTALL_DISK_SIZE=96M "$ROOT/scripts/install-x86_64-to-disk-image.sh" --yes relative.img >/dev/null
test -f relative.img
test "$(wc -c < relative.img)" -eq 100663296
"$ROOT/scripts/check-gpt-image.sh" relative.img
# Corrupt the image after validation and ensure rejection.
printf '\000' | dd of=relative.img bs=1 seek=512 conv=notrunc status=none
if "$ROOT/scripts/check-gpt-image.sh" relative.img >/dev/null 2>&1; then
  echo "Corrupted GPT accepted" >&2; exit 1
fi
# Dedicated install layout differs from the live USB; root mount is verified
# without exposing the whole disk to filesystem code.
"$ROOT/scripts/install-x86_64-to-disk-image.sh" --yes --installed installed.img >/dev/null
"$ROOT/scripts/check-gpt-image.sh" --installed installed.img
if "$ROOT/scripts/check-gpt-image.sh" installed.img >/dev/null 2>&1; then
  echo "Installed disk incorrectly accepted as live USB" >&2; exit 1
fi
# Compare the entire disk before and after the read-only verification.
cp installed.img before.img
"$ROOT/scripts/check-gpt-image.sh" --installed installed.img >/dev/null
cmp -s installed.img before.img
# Damage the only valid initial update journal without touching the root.
printf '\000' | dd of=installed.img bs=1 seek=$((165888 * 512)) conv=notrunc status=none
if "$ROOT/scripts/check-gpt-image.sh" --installed installed.img >/dev/null 2>&1; then
  echo "Corrupted update journal accepted" >&2; exit 1
fi
cp before.img installed.img
# A fresh image must not contain unexpected bytes in either update slot.
printf 'unexpected' | dd of=installed.img bs=1 seek=$(((165888+2048+65536)*512)) conv=notrunc status=none
if "$ROOT/scripts/check-gpt-image.sh" --installed installed.img >/dev/null 2>&1; then
  echo "Non-empty initial update slot accepted" >&2; exit 1
fi
cp before.img installed.img
# Damage the committed bank, not the GPT partition metadata.
printf '\000' | dd of=installed.img bs=1 seek=$(((133120 + 8 + 64) * 512)) conv=notrunc status=none
if "$ROOT/scripts/check-gpt-image.sh" --installed installed.img >/dev/null 2>&1; then
  echo "Corrupted LiamFS root accepted" >&2; exit 1
fi
# Stage a real file in RAM, commit a second snapshot, reopen and verify.
dd if=before.img of=root-save.img bs=512 skip=133120 count=32768 status=none
"$ROOT/scripts/check-gpt-image.sh" --test-root-save root-save.img
python3 "$ROOT/tests/root_snapshot_image.py" before.img root-save.img
cp before.img installed.img
dd if=root-save.img of=installed.img bs=512 seek=133120 count=32768 conv=notrunc status=none
"$ROOT/scripts/check-gpt-image.sh" --installed installed.img
# Damage the newest committed bank; the original consistent bank survives.
printf '\000' | dd of=installed.img bs=1 seek=$(((133120 + 8 + 128 + 64) * 512)) conv=notrunc status=none
"$ROOT/scripts/check-gpt-image.sh" --installed installed.img
# Formatter rejects data anywhere in the isolated root volume.
truncate -s 16M nonblank-root.img
printf 'preserve me' | dd of=nonblank-root.img bs=1 seek=1000000 conv=notrunc status=none
cp nonblank-root.img before-root.img
if "$ROOT/scripts/check-gpt-image.sh" --format-root nonblank-root.img >/dev/null 2>&1; then
  echo "Nonblank root reformatted" >&2; exit 1
fi
cmp -s nonblank-root.img before-root.img
# Formatter refuses any nonblank isolated update region.
truncate -s 65M nonblank-update.img
printf 'preserve me' | dd of=nonblank-update.img bs=1 seek=66000000 conv=notrunc status=none
cp nonblank-update.img before-update.img
if "$ROOT/scripts/check-gpt-image.sh" --format-update nonblank-update.img >/dev/null 2>&1; then
  echo "Nonblank update region reformatted" >&2; exit 1
fi
cmp -s nonblank-update.img before-update.img
# Mid-build image writer failure must leave the previous file unmodified.
printf '%s\n' '#!/bin/sh' 'exit 1' > "$WORK/bin/mcopy"
if "$ROOT/scripts/install-x86_64-to-disk-image.sh" --yes existing.img >/dev/null 2>&1; then
  echo "Unexpected successful write" >&2; exit 1
fi
test "$(cat existing.img)" = "preserve me"
test -z "$(find . -name '.liam-image.*' -print)"
echo "Installer host safety regression passed"
