#!/usr/bin/env sh
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-memory-host.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM
ARCH="$ROOT/core/kernel/arch/x86_64"
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -I"$ARCH" \
  "$ROOT/tests/memory_safety.c" "$ARCH/pmm.c" -o "$WORK/memory-safety"
"$WORK/memory-safety"
PYTHONDONTWRITEBYTECODE=1 python3 "$ROOT/tests/vm_diagnostics.py"
