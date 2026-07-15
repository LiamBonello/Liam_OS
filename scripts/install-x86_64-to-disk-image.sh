#!/usr/bin/env sh
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CORE="$ROOT/core"
WORK="${TMPDIR:-/tmp}/liam_os_disk_image_install.$$"
ESP_OFFSET_BYTES=1048576
ESP_SIZE_SECTORS=131072
DISK_SIZE="${LIAM_OS_INSTALL_DISK_SIZE:-96M}"
CONFIRM_TEXT="INSTALL LIAM_OS"
ASSUME_YES=0

usage() {
  printf '%s\n' "Usage: $0 [--yes] TARGET_IMAGE" >&2
}

require_tool() {
  if ! command -v "$1" >/dev/null 2>&1; then
    printf '%s\n' "Missing tool: $1" >&2
    exit 1
  fi
}

cleanup() {
  rm -rf "$WORK"
}

confirm_target() {
  target="$1"

  if [ "$ASSUME_YES" -ne 0 ]; then
    return 0
  fi

  printf 'This will overwrite the disk image: %s\n' "$target" >&2
  printf 'Type "%s" to continue: ' "$CONFIRM_TEXT" >&2
  IFS= read -r reply
  if [ "$reply" != "$CONFIRM_TEXT" ]; then
    printf '%s\n' "Installer cancelled." >&2
    exit 1
  fi
}

validate_target() {
  target="$1"
  parent="$(dirname "$target")"

  case "$target" in
    /dev/*)
      printf '%s\n' "Refusing to install to a physical block device: $target" >&2
      exit 1
      ;;
  esac

  if [ ! -d "$parent" ]; then
    printf '%s\n' "Target directory does not exist: $parent" >&2
    exit 1
  fi

  if [ -e "$target" ] && [ ! -f "$target" ]; then
    printf '%s\n' "Target must be a regular disk image file: $target" >&2
    exit 1
  fi
}

TARGET=""
while [ "$#" -gt 0 ]; do
  case "$1" in
    --yes)
      ASSUME_YES=1
      shift
      ;;
    --help|-h)
      usage
      exit 0
      ;;
    -*)
      usage
      exit 1
      ;;
    *)
      if [ -n "$TARGET" ]; then
        usage
        exit 1
      fi
      TARGET="$1"
      shift
      ;;
  esac
done

if [ -z "$TARGET" ]; then
  usage
  exit 1
fi

trap cleanup EXIT INT TERM

require_tool grub-mkstandalone
require_tool mcopy
require_tool mformat
require_tool mmd
require_tool sgdisk
require_tool truncate

validate_target "$TARGET"
confirm_target "$TARGET"

cd "$CORE"
make x86_64-iso

rm -rf "$WORK"
mkdir -p "$WORK"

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

rm -f "$TARGET"
truncate -s "$DISK_SIZE" "$TARGET"
sgdisk --clear \
  --new=1:2048:+64M \
  --typecode=1:EF00 \
  --change-name=1:LIAM_OS_ESP \
  "$TARGET" >/dev/null

mformat -i "$TARGET@@$ESP_OFFSET_BYTES" -F -h 64 -s 32 -n 64 -c 1 ::
mmd -i "$TARGET@@$ESP_OFFSET_BYTES" ::/EFI ::/EFI/BOOT ::/boot ::/boot/grub
mcopy -i "$TARGET@@$ESP_OFFSET_BYTES" "$WORK/BOOTX64.EFI" ::/EFI/BOOT/BOOTX64.EFI
mcopy -i "$TARGET@@$ESP_OFFSET_BYTES" "$CORE/build/x86_64/kernel.elf" ::/boot/kernel.elf
mcopy -i "$TARGET@@$ESP_OFFSET_BYTES" "$WORK/grub.cfg" ::/boot/grub/grub.cfg

printf '%s\n' "$TARGET"
