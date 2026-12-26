#!/usr/bin/env sh
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-keyboard-host.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM
ARCH="$ROOT/core/kernel/arch/x86_64"
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -I"$ARCH" \
  "$ROOT/tests/ps2_keyboard.c" "$ARCH/ps2_keyboard.c" -o "$WORK/test"
"$WORK/test"
