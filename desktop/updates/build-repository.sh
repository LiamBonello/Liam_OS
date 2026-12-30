#!/usr/bin/env bash
# Produce a signed, scoped APT repository for GitHub Pages from one versioned package.
set -euo pipefail
[[ $# == 3 ]] || { echo "Usage: $0 PACKAGE.deb PUBLIC_CERT.asc NEW_OUTPUT_DIRECTORY" >&2; exit 2; }
package=$(realpath "$1")
public=$(realpath "$2")
[[ $(dpkg-deb -f "$package" Package) == liam-desktop-support ]]
[[ $(dpkg-deb -f "$package" Architecture) == all ]]
[[ -s $public ]]
grep -qx -- '-----BEGIN PGP PUBLIC KEY BLOCK-----' "$public"
! grep -q 'PRIVATE KEY' "$public"
verification_home=$(mktemp -d)
trap 'rm -rf -- "$verification_home"' EXIT
chmod 700 "$verification_home"
gpg --homedir "$verification_home" --batch --import "$public"
fingerprints=$(gpg --homedir "$verification_home" --batch --with-colons --list-keys |
    awk -F: '$1=="pub"{next_is_primary=1; next} $1=="fpr" && next_is_primary {print $10; next_is_primary=0}')
[[ $fingerprints =~ ^[0-9A-F]{40,64}$ ]] || { echo "Require exactly one committed public certificate" >&2; exit 1; }
mkdir -p "$3"
repo=$(realpath "$3")
[[ -z $(find "$repo" -mindepth 1 -maxdepth 1 -print -quit) ]]
cd "$repo"
mkdir -p pool/main/l/liam-desktop-support dists/trixie/main/binary-amd64
cp -- "$package" pool/main/l/liam-desktop-support/
dpkg-scanpackages --arch amd64 pool /dev/null > dists/trixie/main/binary-amd64/Packages
grep -qx 'Package: liam-desktop-support' dists/trixie/main/binary-amd64/Packages
gzip -n -k dists/trixie/main/binary-amd64/Packages
python3 - <<'PY'
from datetime import datetime, timedelta, timezone
from email.utils import format_datetime
from hashlib import sha256, sha512
from pathlib import Path
root = Path("dists/trixie")
files = sorted(p for p in root.rglob("*") if p.is_file())
now = datetime.now(timezone.utc)
with (root / "Release").open("w") as out:
    print("Origin: Liam OS\nLabel: Liam OS\nSuite: trixie\nCodename: trixie", file=out)
    print("Architectures: amd64\nComponents: main", file=out)
    print("Date:", format_datetime(now, usegmt=True), file=out)
    print("Valid-Until:", format_datetime(now + timedelta(days=30), usegmt=True), file=out)
    for label, digest in (("SHA256", sha256), ("SHA512", sha512)):
        print(label + ":", file=out)
        for path in files:
            data = path.read_bytes()
            print(f" {digest(data).hexdigest()} {len(data)} {path.relative_to(root)}", file=out)
PY
# Sign with the matching private signing key in the caller's isolated GNUPGHOME;
# signature verification uses only the committed public certificate.
gpg --batch --yes --pinentry-mode loopback --passphrase-fd 3 --local-user "$fingerprints" --digest-algo SHA256 --armor --clearsign --output dists/trixie/InRelease dists/trixie/Release 3<<<"${LIAM_APT_SIGNING_PASSPHRASE:-}"
gpg --batch --yes --pinentry-mode loopback --passphrase-fd 3 --local-user "$fingerprints" --digest-algo SHA256 --armor --detach-sign --output dists/trixie/Release.gpg dists/trixie/Release 3<<<"${LIAM_APT_SIGNING_PASSPHRASE:-}"
gpg --homedir "$verification_home" --batch --no-auto-key-retrieve --verify dists/trixie/InRelease
gpg --homedir "$verification_home" --batch --no-auto-key-retrieve --verify dists/trixie/Release.gpg dists/trixie/Release
echo "Signed Liam OS archive verified against $fingerprints"
