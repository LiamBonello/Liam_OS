#!/usr/bin/env sh
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-installer-host.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM
mkdir "$WORK/bin" "$WORK/output"
for tool in grub-mkstandalone mcopy mformat mmd sgdisk; do
  printf '%s\n' '#!/bin/sh' 'exit 0' > "$WORK/bin/$tool"
  chmod +x "$WORK/bin/$tool"
done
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
# Mid-build image writer failure must leave the previous file unmodified.
printf '%s\n' '#!/bin/sh' 'exit 1' > "$WORK/bin/mcopy"
if "$ROOT/scripts/install-x86_64-to-disk-image.sh" --yes existing.img >/dev/null 2>&1; then
  echo "Unexpected successful write" >&2; exit 1
fi
test "$(cat existing.img)" = "preserve me"
test -z "$(find . -name '.liam-image.*' -print)"
echo "Installer host safety regression passed"
