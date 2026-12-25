#!/usr/bin/env sh
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DIST="$ROOT/dist"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-update-candidate.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM

# Extract the exact kernel from both validated raw images, not a separately
# recompiled binary. The existing GPT checker verifies the fixed ESP geometry.
for kind in usb installed; do
  image="$DIST/liam_os_x86_64_$kind.img"
  if [ "$kind" = installed ]; then
    "$ROOT/scripts/check-gpt-image.sh" --installed "$image"
  else
    "$ROOT/scripts/check-gpt-image.sh" "$image"
  fi
  dd if="$image" of="$WORK/esp.img" bs=512 skip=2048 count=131072 status=none
  test "$(wc -c < "$WORK/esp.img")" -eq 67108864
  mcopy -i "$WORK/esp.img" ::/liam_os/kernel.elf "$WORK/$kind.elf"
done
cmp "$WORK/usb.elf" "$WORK/installed.elf"
cmp "$WORK/usb.elf" "$ROOT/core/build/x86_64/kernel.elf"
commit="$(git -C "$ROOT" rev-parse --verify HEAD)"
if [ -n "${GITHUB_SHA:-}" ] && [ "$commit" != "$GITHUB_SHA" ]; then
  echo "Source commit does not match workflow" >&2
  exit 1
fi
# This deliberately outputs NO signature. Only an offline release authority
# can turn it into a signed experimental lab bundle. Never inject signing
# secrets into an ordinary push workflow.
python3 "$ROOT/scripts/liam-update-lab.py" candidate "$WORK/usb.elf" "$commit" "$DIST/update-candidate"
