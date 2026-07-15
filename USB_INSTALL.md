# Liam_OS x86_64 USB Boot

This repo can produce a pendrive-ready x86_64 boot artifact and a safe disk-image installer path. It is not a destructive physical-disk installer.

## Build A Checked Release

```sh
make x86_64-release
```

That target runs the full x86_64 smoke test before copying release artifacts into `dist/`:

- `dist/liam_os_x86_64.iso`
- `dist/liam_os_x86_64_usb.img`
- `dist/liam_os_x86_64_installed.img`
- `dist/SHA256SUMS`
- `dist/liam_os_x86_64_release.txt`

`liam_os_x86_64_usb.img` is a byte-identical copy of the GRUB hybrid ISO with an image extension for raw USB-writing tools.
`liam_os_x86_64_installed.img` is a non-destructive UEFI installed-disk image for QEMU validation. `scripts/install-x86_64-to-disk-image.sh` can install the same layout to a regular disk-image file after explicit confirmation; it refuses `/dev/*` targets and is not a physical-disk installer.

## Write To A Pendrive

Use your platform's normal image writer, such as GNOME Disks, KDE ISO Image Writer, Raspberry Pi Imager, Rufus, or Balena Etcher. Select `dist/liam_os_x86_64_usb.img` as the source image.

On Linux, a manual raw write looks like this after you identify the correct device:

```sh
lsblk
sudo dd if=dist/liam_os_x86_64_usb.img of=/dev/sdX bs=4M status=progress conv=fsync
sync
```

Replace `/dev/sdX` with the whole USB device, not a partition such as `/dev/sdX1`. This will overwrite that device.

## Current Hardware Scope

- Boot modes: BIOS/CSM GRUB multiboot2 and UEFI GRUB multiboot2.
- Storage: embedded read-only VFS, volatile session storage, AHCI/NVMe smoke-level hardware coverage, and LiamFS with fsck plus backup-superblock repair for persistent configuration.
- Input: PS/2 keyboard/mouse path plus xHCI PCI/MMIO register probing; full USB HID descriptor/report handling is not complete.
- Scheduling: cooperative checkpoint diagnostics exist; saved user context, resumable services, and timer-driven preemption are still active kernel milestones.
- Power: ACPI RSDP discovery is present; shutdown/reboot, battery, lid, thermal, sleep, and CPU idle are not complete.

For QEMU validation, `make check`, `make check-x86_64-uefi`, and `make check-x86_64-installed-disk` are the canonical boot gates.
Use `make check-x86_64-installer` to prove the safe installer can create and boot a fresh blank disk image.
