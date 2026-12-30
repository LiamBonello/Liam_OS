#!/usr/bin/env sh
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-storage-host.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM
ARCH="$ROOT/core/kernel/arch/x86_64"

# Non-PIE keeps the synthetic Multiboot2 info buffer below 4 GiB, like the boot ABI.
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -fno-pie -no-pie \
  -I"$ARCH" "$ROOT/tests/storage_safety.c" \
  "$ARCH/boot_info.c" "$ARCH/block.c" "$ARCH/liamfs.c" "$ARCH/gpt.c" \
  -o "$WORK/storage-safety"
# Compile the production parser and the explicitly isolated test parser.
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -fno-pie -no-pie \
  -DLIAM_ALLOW_DISPOSABLE_STORAGE_SMOKE -I"$ARCH" "$ROOT/tests/storage_safety.c" \
  "$ARCH/boot_info.c" "$ARCH/block.c" "$ARCH/liamfs.c" "$ARCH/gpt.c" \
  -o "$WORK/storage-smoke-safety"
"$WORK/storage-smoke-safety"
"$WORK/storage-safety"
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -I"$ARCH" \
  "$ROOT/tests/storage_geometry.c" "$ARCH/storage_geometry.c" -o "$WORK/storage-geometry"
"$WORK/storage-geometry"
