#!/usr/bin/env bash
# Test packaging and a real signature-verified APT update with a disposable key.
# No production secrets, network, root, package installation or physical disks.
set -euo pipefail
src="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cp -a "$src" "$work/source"
rm -f "$work/source/updates/archive-key.asc"
bash "$work/source/build-support-package.sh" "$work/unsigned" >/dev/null
dpkg-deb -x "$work/unsigned/"*.deb "$work/unconfigured"
test ! -e "$work/unconfigured/etc/apt/sources.list.d/liam-os.sources"
test -x "$work/unconfigured/usr/bin/liam-hardware-check"
test -x "$work/unconfigured/usr/bin/liam-enable-updates"
test -s "$work/unconfigured/etc/default/grub.d/60-liam-graphics.cfg"
unset LIAM_APT_SIGNING_PASSPHRASE
export GNUPGHOME="$work/gnupg"
mkdir -m 700 "$GNUPGHOME"
gpg --batch --passphrase '' --quick-generate-key 'Liam CI disposable signing key <ci@invalid.example>' ed25519 sign 1d
gpg --batch --armor --export > "$work/source/updates/archive-key.asc"
bash "$work/source/build-support-package.sh" "$work/signed" >/dev/null
dpkg-deb -x "$work/signed/"*.deb "$work/configured"
cmp "$work/source/updates/archive-key.asc" "$work/configured/usr/share/keyrings/liam-os-archive.asc"
grep -qx 'Enabled: no' "$work/configured/etc/apt/sources.list.d/liam-os.sources"
bash "$src/updates/build-repository.sh" "$work/signed/"*.deb "$work/source/updates/archive-key.asc" "$work/repo"
# Verify with actual APT using a temporary local source, state and cache.
# Run non-privileged (when a runner executes as root, drop APT sandbox to its user).
chmod 755 "$work"
mkdir -p "$work/state/lists/partial" "$work/cache/archives/partial"
touch "$work/state/status"
source_list="$work/test.list"
printf 'deb [signed-by=%s] file:%s trixie main\n' "$work/source/updates/archive-key.asc" "$work/repo" > "$source_list"
opts=(
    -o "Dir::Etc::sourcelist=$source_list" -o Dir::Etc::sourceparts=-
    -o "Dir::State=$work/state" -o "Dir::State::status=$work/state/status"
    -o "Dir::Cache=$work/cache" -o APT::Update::Error-Mode=any
    -o Acquire::Languages=none -o Acquire::AllowInsecureRepositories=false
    -o APT::Sandbox::User="$(id -un)"
)
apt-get "${opts[@]}" update > "$work/apt.log" 2>&1 || { cat "$work/apt.log"; exit 1; }
apt-cache "${opts[@]}" policy liam-desktop-support | tee "$work/policy"
grep -Fq "Candidate: $(cat "$src/support/version")" "$work/policy"
mkdir "$work/download"
(cd "$work/download" && apt-get "${opts[@]}" download liam-desktop-support)
cmp "$work/signed/"*.deb "$work/download/"*.deb
# Revoke the integrity of the signed Release and force APT to refetch it.
sed -i 's/^Origin: Liam OS$/Origin: Tampered/' "$work/repo/dists/trixie/InRelease"
rm -rf "$work/state/lists"
mkdir -p "$work/state/lists/partial"
if apt-get "${opts[@]}" update > "$work/tampered.log" 2>&1; then
    cat "$work/tampered.log"
    echo "ERROR: APT accepted a modified signed repository" >&2
    exit 1
fi
echo "PASS: package builds, the real APT client accepts the signed archive and rejects tampering"
