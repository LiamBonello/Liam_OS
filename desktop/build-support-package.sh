#!/usr/bin/env bash
# Build the versioned Liam-specific integration package, without network or root.
set -euo pipefail
src="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
[[ $# == 1 ]] || { echo "Usage: $0 OUTPUT_DIRECTORY" >&2; exit 2; }
version=$(cat "$src/support/version")
dpkg --validate-version "$version"
mkdir -p -- "$1"
out="$(cd -- "$1" && pwd -P)"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cp -a "$src/support/root/." "$work/"
mkdir -p "$work/DEBIAN"
cp -a "$src/support/DEBIAN/." "$work/DEBIAN/"
printf 'Version: %s\n' "$version" >> "$work/DEBIAN/control"
# The public key, and only the public key, is committed by the owner after
# verifying its fingerprint. No unsigned or globally trusted archive.
key="$src/updates/archive-key.asc"
if [[ -f "$key" ]]; then
    grep -qx -- '-----BEGIN PGP PUBLIC KEY BLOCK-----' "$key"
    if grep -q 'PRIVATE KEY' "$key"; then echo 'Refusing private key in source' >&2; exit 1; fi
    install -Dm644 "$key" "$work/usr/share/keyrings/liam-os-archive.asc"
    install -Dm644 "$src/updates/liam-os.sources" "$work/etc/apt/sources.list.d/liam-os.sources"
    install -Dm644 "$src/updates/liam-os.pref" "$work/etc/apt/preferences.d/liam-os"
fi
mkdir -p "$work/usr/share/doc/liam-desktop-support"
cp "$src/updates/README.md" "$work/usr/share/doc/liam-desktop-support/updates.md"
(
    cd "$work"
    find ./etc -type f -print | sed 's#^\.##' | LC_ALL=C sort > DEBIAN/conffiles
)
dpkg-deb --root-owner-group --build "$work" "$out/liam-desktop-support_${version}_all.deb"
