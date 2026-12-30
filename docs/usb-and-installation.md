# Liam OS — live USB and installation readiness

**Status: experimental live environment, not yet suitable for installation on a real laptop.** 
The Production branch is the authoritative source. Live USB and ordinary ISO boots keep internal disk storage offline. The dedicated installed VM image requests its unique LiamFS partition in read-only mode; the separate destructive storage-smoke image must never be written to a real device.

## GitHub workflow

Every push to Production runs the single **Liam OS Production - native boot and laptop live qualification** workflow. It builds from source,
runs the host, disposable BIOS, UEFI, negative disk-write, installed-image and raw
UEFI USB boot tests, computes SHA-256 checksums, and uploads an experimental
artifacts only when the checks pass. The artifact name identifies the exact SHA.
For the laptop, download only the archive named
`liam-os-LIVE-USB-HARDWARE-TEST-x86_64-<commit>`, extract it, verify its
`SHA256SUMS`, and write its `liam_os_x86_64_usb.img` to a dedicated spare USB.
Do not flash the VM-only or unsigned update artifacts. The separately linked
disposable kernel is never uploaded. The standard kernel refuses its destructive
boot token; CI checks that both normal and token-injected boots preserve the
complete bytes of attached virtual disks.
No production-certified GitHub release is automatically published.

On a Linux host with the dependencies listed in the workflow, run:

```sh
make check-storage-safety-host check-memory-safety-host check-installer-safety-host check-gpt-safety-host
make x86_64-release
cd dist
sha256sum -c SHA256SUMS
```

The builder creates the FAT32 filesystem inside a separate 64 MiB file and places it within the GPT ESP, then checks the completed image before replacing any existing artifact.

The build produces:
- `liam_os_x86_64_usb.img`: raw 96 MiB GPT/FAT UEFI live image by default; UEFI removable-media executable at EFI/BOOT/BOOTX64.EFI.
- `liam_os_x86_64.iso`: GRUB BIOS/UEFI optical/VM image.
- `liam_os_x86_64_installed.img`: host-generated 160 MiB UEFI VM disk with a separate, pre-provisioned 16 MiB experimental LiamFS root partition and a 65 MiB native update reservation (two empty 32 MiB slots and journal control area). The installed GRUB entry passes its unique partition GUID to the native kernel; this opts into a read-only mount of the exact root, with no format, repair or write callback.
- `SHA256SUMS` and the manifest: integrity against accidental corruption, not signed update authenticity.

For a VM test of the exact raw image run `make check-x86_64-usb`. This uses a
read-only emulated xHCI USB disk and 2 GiB RAM. It does not certify physical
USB controllers, firmware or laptop graphics/input. Do not write a USB drive
until the exact commit's CI succeeds and a dedicated spare test machine or VM
is available; an image writer erases the selected USB stick. Secure Boot
verification is not implemented. Do not change the security configuration
of a primary machine to accommodate an experimental OS.

## Before installation is enabled

1. Read-only GPT validation and bounded partition reads are implemented and host tested. Both GPT copies, their CRCs, array bounds, overlap and partition GUIDs are checked; the supported subset is GPT 1.0, 512-byte sectors and 128 standard entries. USB and installed-image checks use this validator. AHCI now obtains its capacity from ATA IDENTIFY and NVMe validates namespace geometry; host tests exercise those parsers and block-layer bounds. Safe read-only enumeration and real hardware driver verification remain necessary before the validator can be used on laptop disks. No physical partition write API is enabled. The installed read-only boot probes supported AHCI/NVMe controllers and accepts exactly one matching root GUID among read-only devices. The live image does not opt into this path. Physical hardware controller initialization is not certified. A private regular-file formatter creates a fresh root partition, and the same kernel LiamFS parser validates it read-only through GPT bounds before image publication. Reference: [UEFI GPT layout](https://uefi.org/specs/UEFI/2.10/05_GUID_Partition_Table_Format.html).
2. The dedicated-install VM image has separate ESP, LiamFS and native update partitions. It initializes an empty update journal and reserves both system slots; the kernel only inspects the journal, and GRUB still boots the kernel in the ESP. A real installer still needs explicit disk identity, non-destructive defaults, separate confirmation of any erase, hardware I/O verification, writable kernel mount support, scalable crash-safe storage, verification, power-loss recovery and rollback. The current LiamFS v1 is a fixed educational prototype (16 inodes, 512 bytes per file), not a production filesystem.
3. Secure Boot trust chain, protected kernel/user memory, credentials, application
   permissions, recoverable user faults, driver isolation and entropy.
4. Real laptop test matrix for cold/warm boot, UEFI, NVMe/SATA, USB keyboard and
   mouse, GPU display, audio, thermal/power and suspend/resume. Test on a spare
   drive before supporting existing operating systems or dual boot.
5. Measure boot time, idle RAM, CPU, frame latency and disk footprint with
   reproducible baselines. Do not mistake small fixed limits for efficiency.

## Installed-volume test

The installed-disk VM test exercises NVMe, and the installer VM test exercises AHCI. Both boot the exact generated image, require the root and update-journal read-only success markers and zero guest block write requests, and compare the disk bytes before/after. An unsuccessful root mount falls back to the shell without formatting anything. On a real device this remains experimental.

## Settings update system: experimental native foundations

See [the update system design and test instructions](system-updates.md). Production CI
runs signed update safety tests and, only after the actual boot and disk-integrity
gates succeed, produces a separate **unsigned** kernel update candidate. No signing
key is configured and the native Settings application reports updates unavailable.
The host lab simulates an inactive-slot transaction; the native kernel has a tested journal and transaction engine on disposable RAM/regular-file backends, plus read-only installed-image inspection. The same transaction lifecycle now exercises AHCI and NVMe write/flush/readback in explicitly marked VM fixtures, not the live or installed image. Actual boot selection and physical writes are disabled. Neither installs to a real disk.

The first physical installation must reserve update slots and preserve user data
from the outset. Native write safety, protected boot state, actual boot-health
confirmation, network transport, and release signing are still blockers. Do not
flash the installed VM image to a physical disk or replace the live USB with an
update bundle. The already tested live USB remains a separate safe boot path.
