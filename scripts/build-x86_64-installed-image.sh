#!/usr/bin/env sh
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DIST="$ROOT/dist"
IMAGE="$DIST/liam_os_x86_64_installed.img"

mkdir -p "$DIST"

exec "$ROOT/scripts/install-x86_64-to-disk-image.sh" --yes --installed "$IMAGE"
