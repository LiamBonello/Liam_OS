#!/usr/bin/env sh
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-gpt-test.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM
ARCH="$ROOT/core/kernel/arch/x86_64"
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -I"$ARCH" \
  "$ROOT/tests/gpt_safety.c" "$ARCH/gpt.c" -o "$WORK/gpt"
"$WORK/gpt"
