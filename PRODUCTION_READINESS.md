# Liam_OS Production Readiness

This file is the hard gate for turning Liam_OS from a bootable research OS into something a person could install instead of Windows or macOS and use on a laptop.

## Current Release Level

**Status: live USB and QEMU installed-disk developer preview.**

The project can build and validate BIOS/CSM and UEFI x86_64 GRUB boot paths plus a non-destructive UEFI installed-disk image. It is not yet a safe replacement OS for a laptop's internal disk.

## Required Gates

| Gate | Status | Required Before Daily Use |
| --- | --- | --- |
| BIOS/CSM USB boot | Passing | Keep covered by `make x86_64-release` |
| Native UEFI boot | Passing | Keep covered by `make check-x86_64-uefi` |
| UEFI installed-disk image | Passing | Keep covered by `make check-x86_64-installed-disk`; this is not a physical installer |
| Safe installer | Partial | Non-destructive regular-file disk-image installer is covered; a physical-disk installer still needs hardware safeguards, confirmation UX, and recovery notes |
| Persistent system volume | Passing | LiamFS mounts, writes, fscks, and keeps a backup-superblock repair path covered by `make check` |
| Keyboard and mouse | Partial | xHCI PCI/MMIO probing is covered; complete USB HID descriptor/report parsing and event delivery |
| Scheduler | Partial | Saved user context/resume smoke is covered; timer-driven preemption must pass smoke tests |
| Graphics | Partial | Framebuffer works; mode setting, acceleration, multi-display, and power handling are not complete |
| Storage drivers | Partial | AHCI/NVMe smoke coverage exists; production needs broader hardware handling and error recovery |
| Network | Partial | e1000 foundation exists; production needs real device coverage and network stack behavior |
| Audio | Partial | HDA probing exists; production needs stable output/input device handling |
| Power management | Missing | ACPI RSDP discovery is covered; shutdown/reboot/sleep, battery, lid, thermal, and CPU idle states are not complete |
| User apps | Partial | Current apps are first-class executables, but not enough for normal daily work |
| Security model | Missing | Users, permissions, process isolation policy, update trust, and secure boot story |

## Ordered Implementation Path

1. Full USB keyboard and pointer input: xHCI register probing is present; next is command/event rings, port/device enumeration, HID descriptor parsing, interrupt transfers, and event delivery.
2. Saved user context and resumable services. Covered for cooperative syscall checkpoints.
3. Timer-driven preemption.
4. Persistent boot volume and recovery checks. Covered for LiamFS; broader filesystem capacity and recovery tooling can continue after the remaining kernel blockers.
5. Interactive installer that can target a blank disk image in QEMU. Covered for regular-file disk images; physical whole-disk installation remains blocked until the kernel/userland stack is ready.
6. Installer that can target a physical disk only with explicit destructive confirmation.
7. Laptop basics: ACPI table walking, power, battery, shutdown/reboot, storage error handling, and broader input devices.
8. Daily-use shell and app layer.

## Release Commands

- `make x86_64-release`: builds the checked BIOS/CSM live USB, UEFI live USB, and QEMU installed-disk release artifacts.
- `make check-x86_64-uefi`: validates the UEFI GRUB boot path under OVMF.
- `make check-x86_64-installed-disk`: validates the non-destructive UEFI installed-disk image under OVMF.
- `make check-x86_64-installer`: installs to a fresh regular-file disk image and boots it under OVMF.
- `make production-check`: reports the current replacement-OS blockers.

No release should be described as a Windows/macOS replacement until `make production-check` passes.

## UEFI Tooling

The UEFI boot path depends on GRUB's `x86_64-efi` platform modules and OVMF for QEMU validation. On Ubuntu/Debian, install:

```sh
sudo apt-get install grub-efi-amd64-bin
```

With those modules installed, `grub-mkrescue` emits a UEFI El Torito image and `make check-x86_64-uefi` boots it under OVMF.
