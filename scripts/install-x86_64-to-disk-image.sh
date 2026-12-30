#!/usr/bin/env sh
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CORE="$ROOT/core"
WORK=""
STAGED=""
ESP_START_LBA=2048
ESP_SIZE_SECTORS=131072
ESP_SIZE_BYTES=$((ESP_SIZE_SECTORS * 512))
ROOT_START_LBA=$((ESP_START_LBA + ESP_SIZE_SECTORS))
ROOT_SIZE_SECTORS=32768
ROOT_SIZE_BYTES=$((ROOT_SIZE_SECTORS * 512))
LIAMFS_TYPE_GUID=fa96ba3a-1410-4fb9-a3f0-3845ab23a796
UPDATE_START_LBA=$((ROOT_START_LBA + ROOT_SIZE_SECTORS))
UPDATE_SIZE_SECTORS=133120
UPDATE_SIZE_BYTES=$((UPDATE_SIZE_SECTORS * 512))
UPDATE_TYPE_GUID=90f3c598-5029-4c9f-b224-8acae25006ce
INSTALLED=0
ROOT_GUID=""
BOOT_ROOT_ARG=""
DISK_SIZE="${LIAM_OS_INSTALL_DISK_SIZE:-}"
CONFIRM_TEXT="INSTALL LIAM_OS"
ASSUME_YES=0

usage() {
  printf '%s\n' "Usage: $0 [--yes] [--installed] TARGET_IMAGE" >&2
}

require_tool() {
  if ! command -v "$1" >/dev/null 2>&1; then
    printf '%s\n' "Missing tool: $1" >&2
    exit 1
  fi
}

cleanup() {
  [ -z "$WORK" ] || rm -rf -- "$WORK"
  [ -z "$STAGED" ] || rm -f -- "$STAGED"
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

  if [ -L "$target" ] || { [ -e "$target" ] && [ ! -f "$target" ]; }; then
    printf '%s\n' "Target must be a regular disk image file: $target" >&2
    exit 1
  fi
}

TARGET=""
while [ "$#" -gt 0 ]; do
  case "$1" in
    --installed)
      INSTALLED=1
      shift
      ;;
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

trap cleanup EXIT
trap 'exit 1' INT TERM

# Resolve the parent before changing directory; check the final path without
# following a symlink. Output is always a new regular file, never a device.
PARENT="$(cd -P -- "$(dirname -- "$TARGET")" && pwd -P)"
TARGET="$PARENT/$(basename -- "$TARGET")"
validate_target "$TARGET"

require_tool grub-mkstandalone
require_tool mcopy
require_tool mformat
require_tool mmd
require_tool sgdisk
require_tool truncate
require_tool mktemp
require_tool mv
require_tool dd
require_tool wc
require_tool "${CC:-cc}"
confirm_target "$TARGET"

cd "$CORE"
make x86_64-iso

WORK="$(mktemp -d "${TMPDIR:-/tmp}/liam-image.XXXXXXXX")"
STAGED="$(mktemp "$PARENT/.liam-image.XXXXXXXX")"

if [ "$INSTALLED" -eq 1 ]; then
  # The root selector is unique to this installation, not merely a type GUID.
  ROOT_GUID="$(cat /proc/sys/kernel/random/uuid)"
  BOOT_ROOT_ARG="liam.x86_64.root=$ROOT_GUID"
fi

cat > "$WORK/grub.cfg" <<GRUBCFG
set timeout=5
set default=0
insmod efi_gop
insmod all_video
set gfxpayload=auto

menuentry "Liam_OS x86_64 (experimental)" {
    search --file --no-floppy --set=root /liam_os/kernel.elf
    multiboot2 /liam_os/kernel.elf liam.x86_64.shell=interactive $BOOT_ROOT_ARG
    boot
}

menuentry "Liam_OS x86_64 (compatibility display)" {
    set gfxpayload=800x600x32,1024x768x32,auto
    search --file --no-floppy --set=root /liam_os/kernel.elf
    multiboot2 /liam_os/kernel.elf liam.x86_64.shell=interactive $BOOT_ROOT_ARG
    boot
}
GRUBCFG

grub-mkstandalone \
  -O x86_64-efi \
  --modules="part_gpt fat search search_fs_file multiboot2 normal efi_gop all_video videoinfo" \
  -o "$WORK/BOOTX64.EFI" \
  "boot/grub/grub.cfg=$WORK/grub.cfg"

if [ -z "$DISK_SIZE" ]; then
  if [ "$INSTALLED" -eq 1 ]; then DISK_SIZE=160M; else DISK_SIZE=96M; fi
fi
truncate -s "$DISK_SIZE" "$STAGED"
set -- --clear --new="1:$ESP_START_LBA:+64M" --typecode=1:EF00 --change-name=1:LIAM_OS_ESP
if [ "$INSTALLED" -eq 1 ]; then
  set -- "$@" --new="2:$ROOT_START_LBA:+16M" --typecode="2:$LIAMFS_TYPE_GUID" --change-name=2:LIAM_OS_ROOT --partition-guid="2:$ROOT_GUID" \
    --new="3:$UPDATE_START_LBA:+65M" --typecode="3:$UPDATE_TYPE_GUID" --change-name=3:LIAM_OS_UPDATE
fi
sgdisk "$@" "$STAGED" >/dev/null

# Build the filesystem in an isolated file of exactly the partition size.
# Formatting or copying FAT files must never reach either GPT copy.
ESP="$WORK/esp.img"
truncate -s "$ESP_SIZE_BYTES" "$ESP"
mformat -i "$ESP" -F -T "$ESP_SIZE_SECTORS" -h 64 -s 32 -c 1 -H "$ESP_START_LBA" ::
mmd -i "$ESP" ::/EFI ::/EFI/BOOT ::/boot ::/boot/grub ::/liam_os
mcopy -i "$ESP" "$WORK/BOOTX64.EFI" ::/EFI/BOOT/BOOTX64.EFI
mcopy -i "$ESP" "$CORE/build/x86_64/kernel.elf" ::/liam_os/kernel.elf
mcopy -i "$ESP" "$WORK/grub.cfg" ::/boot/grub/grub.cfg
if [ "$(wc -c < "$ESP")" -ne "$ESP_SIZE_BYTES" ]; then
  printf '%s\n' "Unexpected EFI filesystem size" >&2
  exit 1
fi
dd if="$ESP" of="$STAGED" bs=512 seek="$ESP_START_LBA" count="$ESP_SIZE_SECTORS" conv=notrunc status=none

# Independently verify the actual completed disk; refuse to publish malformed images.
if [ "$INSTALLED" -eq 1 ]; then
  ROOT_IMAGE="$WORK/root.img"
  truncate -s "$ROOT_SIZE_BYTES" "$ROOT_IMAGE"
  "$ROOT/scripts/check-gpt-image.sh" --format-root "$ROOT_IMAGE"
  [ "$(wc -c < "$ROOT_IMAGE")" -eq "$ROOT_SIZE_BYTES" ]
  dd if="$ROOT_IMAGE" of="$STAGED" bs=512 seek="$ROOT_START_LBA" count="$ROOT_SIZE_SECTORS" conv=notrunc status=none
  # Dedicated, newly allocated isolated update region; no writes to the
  # running kernel, EFI partition, filesystem, or any physical device.
  UPDATE_IMAGE="$WORK/update.img"
  truncate -s "$UPDATE_SIZE_BYTES" "$UPDATE_IMAGE"
  "$ROOT/scripts/check-gpt-image.sh" --format-update "$UPDATE_IMAGE"
  [ "$(wc -c < "$UPDATE_IMAGE")" -eq "$UPDATE_SIZE_BYTES" ]
  dd if="$UPDATE_IMAGE" of="$STAGED" bs=512 seek="$UPDATE_START_LBA" count="$UPDATE_SIZE_SECTORS" conv=notrunc status=none
  "$ROOT/scripts/check-gpt-image.sh" --installed "$STAGED"
else
  "$ROOT/scripts/check-gpt-image.sh" "$STAGED"
fi

# Replace an existing image atomically only after the new image is complete.
# -T also prevents accidentally moving the new file into a directory.
validate_target "$TARGET"
mv -fT -- "$STAGED" "$TARGET"
STAGED=""

printf '%s\n' "$TARGET"
