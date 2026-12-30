#!/usr/bin/env sh
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-gpt-image.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM
ARCH="$ROOT/core/kernel/arch/x86_64"
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -I"$ARCH" \
  "$ROOT/tests/gpt_image_check.c" "$ARCH/gpt.c" "$ARCH/block.c" "$ARCH/liamfs.c" "$ARCH/root_volume.c" "$ARCH/update_journal.c" -o "$WORK/gpt-image"
"$WORK/gpt-image" "$@"
