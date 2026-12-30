#!/usr/bin/env sh
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-root-snapshot.XXXXXXXX")"
trap 'rm -rf "$WORK"' EXIT
trap 'exit 1' INT TERM
ARCH="$ROOT/core/kernel/arch/x86_64"
"${CC:-cc}" -O2 -std=c11 -Wall -Wextra -Werror -I"$ARCH" \
  "$ROOT/tests/root_snapshot.c" "$ARCH/root_snapshot.c" "$ARCH/update_manifest.c" -o "$WORK/root-snapshot"
"$WORK/root-snapshot"
