#!/usr/bin/env sh
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CORE="$ROOT/core"
DIST="$ROOT/dist"
IMAGE="$DIST/liam_os_x86_64_installed.img"
WORK="${TMPDIR:-/tmp}/liam_os_installed_image.$$"
ESP_OFFSET_BYTES=1048576
ESP_SIZE_SECTORS=131072
DISK_SIZE=96M

require_tool() {
  if ! command -v "$1" >/dev/null 2>&1; then
    printf '%s\n' "Missing tool: $1" >&2
    exit 1
  fi
}

cleanup() {
  rm -rf "$WORK"
}

trap cleanup EXIT INT TERM

require_tool grub-mkstandalone
require_tool mcopy
require_tool mformat
require_tool mmd
require_tool sgdisk
require_tool truncate

cd "$CORE"
make x86_64-iso

rm -rf "$WORK"
mkdir -p "$WORK"
mkdir -p "$DIST"

cat > "$WORK/grub.cfg" <<'GRUBCFG'
set timeout=0
set default=0

menuentry "Liam_OS x86_64 installed" {
    search --file --no-floppy --set=root /boot/kernel.elf
    multiboot2 /boot/kernel.elf liam.x86_64.shell=interactive
    boot
}
GRUBCFG

grub-mkstandalone \
  -O x86_64-efi \
  --modules="part_gpt fat search search_fs_file multiboot2 normal" \
  -o "$WORK/BOOTX64.EFI" \
  "boot/grub/grub.cfg=$WORK/grub.cfg"

rm -f "$IMAGE"
truncate -s "$DISK_SIZE" "$IMAGE"
sgdisk --clear \
  --new=1:2048:+64M \
  --typecode=1:EF00 \
  --change-name=1:LIAM_OS_ESP \
  "$IMAGE" >/dev/null

mformat -i "$IMAGE@@$ESP_OFFSET_BYTES" -F -h 64 -s 32 -n 64 -c 1 ::
mmd -i "$IMAGE@@$ESP_OFFSET_BYTES" ::/EFI ::/EFI/BOOT ::/boot ::/boot/grub
mcopy -i "$IMAGE@@$ESP_OFFSET_BYTES" "$WORK/BOOTX64.EFI" ::/EFI/BOOT/BOOTX64.EFI
mcopy -i "$IMAGE@@$ESP_OFFSET_BYTES" "$CORE/build/x86_64/kernel.elf" ::/boot/kernel.elf
mcopy -i "$IMAGE@@$ESP_OFFSET_BYTES" "$WORK/grub.cfg" ::/boot/grub/grub.cfg

printf '%s\n' "$IMAGE"
