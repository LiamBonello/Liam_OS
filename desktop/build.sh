#!/usr/bin/env bash
# Build a desktop ISO from signed Debian archives; never touch a physical disk.
set -euo pipefail

src="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
if [[ $# != 1 ]]; then
    echo "Usage: $0 NEW_OR_EMPTY_OUTPUT_DIRECTORY" >&2
    exit 2
fi
if [[ $EUID != 0 ]]; then
    echo "Use a disposable Debian 13 build VM/container with root privileges." >&2
    exit 2
fi
. /etc/os-release
if [[ "${ID:-}" != debian || "${VERSION_CODENAME:-}" != trixie || $(dpkg --print-architecture) != amd64 ]]; then
    echo "Build requires Debian 13 (trixie) amd64." >&2
    exit 2
fi
for command in lb xorriso sha256sum python3 dpkg-deb; do
    command -v "$command" >/dev/null || { echo "Missing $command" >&2; exit 2; }
done
mkdir -p -- "$1"
out="$(cd -- "$1" && pwd -P)"
# Never overwrite an existing build or its evidence.
if [[ -n $(find "$out" -mindepth 1 -maxdepth 1 -print -quit) ]]; then
    echo "Refusing non-empty output: $out" >&2
    exit 2
fi
umask 022
work="$(mktemp -d "$out/.build.XXXXXXXX")"
echo "Build workspace: $work"
cd "$work"
live_args="boot=live components username=liam hostname=liam-live nopersistence noresume systemd.gpt_auto=0 console=ttyS0,115200n8 console=tty0 systemd.mask=serial-getty@ttyS0.service"
lb config \
    --mode debian --distribution trixie --architecture amd64 \
    --binary-image iso-hybrid --image-name liam-os-desktop \
    --bootloaders "grub-pc grub-efi" --uefi-secure-boot enable \
    --debian-installer none --archive-areas "main contrib non-free non-free-firmware" \
    --apt-secure true --apt-recommends true --security true --updates true \
    --firmware-binary true --firmware-chroot true \
    --bootappend-live "$live_args" --bootappend-live-failsafe "$live_args nomodeset" \
    --iso-application "Liam OS Desktop" --iso-publisher "Liam OS" --iso-volume "LIAM_DESKTOP"
cp -a -- "$src/config/." config/
mkdir -p config/packages.chroot
"$src/build-support-package.sh" config/packages.chroot
# Keep the installed live-build GRUB template and its menu substitutions.
# An unset GRUB timeout waits indefinitely, preventing unattended VM boot.
grub_template=/usr/share/live/build/bootloaders/grub-pc/grub.cfg
if [[ ! -s "$grub_template" ]]; then
    echo "Missing live-build GRUB template: $grub_template" >&2
    exit 1
fi
mkdir -p config/bootloaders/grub-pc
python3 "$src/configure-grub.py" "$grub_template" config/bootloaders/grub-pc/grub.cfg
lb build 2>&1 | tee "$out/build.log"
shopt -s nullglob
images=("$work"/*.iso)
if [[ ${#images[@]} != 1 || ! -s "${images[0]}" ]]; then
    echo "Expected exactly one nonempty ISO" >&2
    exit 1
fi
# Check the actual finished image, both boot entries and its live filesystem.
xorriso -indev "${images[0]}" -report_el_torito plain > "$out/boot-layout.txt"
grep -Eq 'El Torito boot img.*BIOS' "$out/boot-layout.txt"
grep -Eq 'El Torito boot img.*UEFI' "$out/boot-layout.txt"
xorriso -indev "${images[0]}" -ls /live > "$out/live-files.txt"
grep -q 'filesystem.squashfs' "$out/live-files.txt"
# Verify the generated ISO, not just the input GRUB template.
xorriso -indev "${images[0]}" -osirrox on -extract /boot/grub/grub.cfg "$out/iso-grub.cfg"
grep -Fxq 'set default=0' "$out/iso-grub.cfg"
grep -Fxq 'set timeout_style=menu' "$out/iso-grub.cfg"
grep -Fxq 'set timeout=10' "$out/iso-grub.cfg"
python3 "$src/check-grub.py" "$out/iso-grub.cfg"
grep -Fq 'console=ttyS0,115200n8 console=tty0 systemd.mask=serial-getty@ttyS0.service' "$out/iso-grub.cfg"
mv -- "${images[0]}" "$out/liam-os-desktop-amd64.iso"
# Preserve the package manifest where live-build emits one.
for manifest in "$work"/*.packages "$work"/*.contents; do
    cp -- "$manifest" "$out/"
done
(
    cd "$out"
    sha256sum liam-os-desktop-amd64.iso > SHA256SUMS
    sha256sum -c SHA256SUMS
)
echo "Build complete; VM and physical validation are separate requirements."
