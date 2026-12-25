#!/usr/bin/env sh
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-display-host.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM
ARCH="$ROOT/core/kernel/arch/x86_64"
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -I"$ARCH" \
  "$ROOT/tests/display_safety.c" "$ARCH/framebuffer.c" "$ARCH/fb_terminal.c" -o "$WORK/test"
"$WORK/test"
