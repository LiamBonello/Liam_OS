#!/usr/bin/env sh
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CORE="$ROOT/core"
DIST="$ROOT/dist"
ISO_SRC="$CORE/build/x86_64/liam_os_x86_64.iso"
ISO_OUT="$DIST/liam_os_x86_64.iso"
USB_OUT="$DIST/liam_os_x86_64_usb.img"
INSTALLED_OUT="$DIST/liam_os_x86_64_installed.img"
CHECKSUMS="$DIST/SHA256SUMS"
MANIFEST="$DIST/liam_os_x86_64_release.txt"
HARDWARE_PROFILE="$DIST/liam_os_x86_64_hardware_profile.txt"

hash_file() {
  if command -v sha256sum >/dev/null 2>&1; then
    sha256sum "$1"
  elif command -v shasum >/dev/null 2>&1; then
    shasum -a 256 "$1"
  else
    printf '%s\n' "Missing sha256sum or shasum" >&2
    exit 1
  fi
}

require_tool() {
  if ! command -v "$1" >/dev/null 2>&1; then
    printf '%s\n' "Missing tool: $1" >&2
    exit 1
  fi
}

require_tool cp
require_tool mkdir
require_tool wc

cd "$ROOT"
# Fail early if the installed disk can no longer boot and mount its root.
make check-x86_64-installed-disk
make check-x86_64-installer
make check
make check-x86_64-uefi
make check-x86_64-disk-safety

mkdir -p "$DIST"
cp "$ISO_SRC" "$ISO_OUT"
make x86_64-usb-image
make check-x86_64-usb
sh "$ROOT/scripts/print-x86_64-hardware-profile.sh" > "$HARDWARE_PROFILE"

(
  cd "$DIST"
  {
    hash_file "liam_os_x86_64.iso"
    hash_file "liam_os_x86_64_usb.img"
    hash_file "liam_os_x86_64_installed.img"
    hash_file "liam_os_x86_64_hardware_profile.txt"
  }
) > "$CHECKSUMS"

{
  printf '%s\n' "Liam_OS x86_64 release artifacts"
  printf '%s\n' "================================"
  printf '%s\n' ""
  printf '%s\n' "Artifacts:"
  printf '%s\n' "- liam_os_x86_64.iso: GRUB rescue ISO for optical/VM boot and USB writing tools"
  printf '%s\n' "- liam_os_x86_64_usb.img: raw GPT/FAT UEFI live image (not a physical-disk installer)"
  printf '%s\n' "- liam_os_x86_64_installed.img: QEMU-validated UEFI installed-disk image, with a verified read-only experimental LiamFS snapshot root and empty native A/B update reservation"
  printf '%s\n' "- liam_os_x86_64_hardware_profile.txt: target laptop/desktop compatibility profile"
  printf '%s\n' "- SHA256SUMS: checksum file for boot artifacts"
  printf '%s\n' ""
  printf '%s\n' "Sizes:"
  (cd "$DIST" && wc -c liam_os_x86_64.iso liam_os_x86_64_usb.img liam_os_x86_64_installed.img)
  printf '%s\n' ""
  printf '%s\n' "Validation:"
  printf '%s\n' "- make check passed before these artifacts were copied"
  printf '%s\n' "- make check-x86_64-uefi passed before these artifacts were copied"
  printf '%s\n' "- make check-x86_64-installed-disk passed before these artifacts were copied"
  printf '%s\n' "- make check-x86_64-disk-safety and make check-x86_64-installer (saved-file and previous-generation recovery boots) passed"
  printf '%s\n' "- make check-x86_64-usb passed in a 2 GiB UEFI VM; GPT and ESP geometry validated"
  printf 'Source commit: %s\n' "$(git -C "$ROOT" rev-parse HEAD 2>/dev/null || echo unknown)"
  printf '%s\n' "- Experimental VM images only: live boot holds storage offline; installed test root is read-only. Not a production release."
  printf '%s\n' "- The current boot paths are BIOS/CSM GRUB multiboot2 and UEFI GRUB multiboot2"
  printf '%s\n' ""
  printf '%s\n' "Hardware profile:"
  sh "$ROOT/scripts/print-x86_64-hardware-profile.sh"
} > "$MANIFEST"

printf '%s\n' "$MANIFEST"
printf '%s\n' "$CHECKSUMS"
printf '%s\n' "$ISO_OUT"
printf '%s\n' "$USB_OUT"
printf '%s\n' "$INSTALLED_OUT"
printf '%s\n' "$HARDWARE_PROFILE"
