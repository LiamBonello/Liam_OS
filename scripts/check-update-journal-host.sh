#!/usr/bin/env sh
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-update-journal.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM
ARCH="$ROOT/core/kernel/arch/x86_64"
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -I"$ARCH" \
  "$ROOT/tests/update_journal.c" "$ARCH/update_journal.c" "$ARCH/gpt.c" -o "$WORK/update"
"$WORK/update"
