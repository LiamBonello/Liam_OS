# Liam OS — live USB and installation readiness

**Status: experimental live environment, not yet suitable for installation on a real laptop.** 
The Production branch is the authoritative source. All normal boots keep internal disk storage offline; the separate destructive storage-smoke image must never be written to a real device.

## GitHub workflow

Every push to Production runs Core x86_64 safety and boot. It builds from source,
runs the host, disposable BIOS, UEFI, negative disk-write, installed-image and raw
UEFI USB boot tests, computes SHA-256 checksums, and uploads an experimental
artifact only when the checks pass. The artifact name identifies the exact SHA.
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
- `liam_os_x86_64_installed.img`: host-generated UEFI VM disk with a separate, pre-provisioned 16 MiB experimental LiamFS root partition. The kernel does not mount it on ordinary boots yet.
- `SHA256SUMS` and the manifest: integrity against accidental corruption, not signed update authenticity.

For a VM test of the exact raw image run `make check-x86_64-usb`. This uses a
read-only emulated xHCI USB disk and 2 GiB RAM. It does not certify physical
USB controllers, firmware or laptop graphics/input. Do not write a USB drive
until the exact commit's CI succeeds and a dedicated spare test machine or VM
is available; an image writer erases the selected USB stick. Secure Boot
verification is not implemented. Do not change the security configuration
of a primary machine to accommodate an experimental OS.

## Before installation is enabled

1. Read-only GPT validation and bounded partition reads are implemented and host tested. Both GPT copies, their CRCs, array bounds, overlap and partition GUIDs are checked; the supported subset is GPT 1.0, 512-byte sectors and 128 standard entries. USB and installed-image checks use this validator. AHCI now obtains its capacity from ATA IDENTIFY and NVMe validates namespace geometry; host tests exercise those parsers and block-layer bounds. Safe read-only enumeration and real hardware driver verification remain necessary before the validator can be used on laptop disks. No physical partition write API is enabled. A private regular-file formatter creates a fresh root partition, and the same kernel LiamFS parser validates it read-only through GPT bounds before image publication. Reference: [UEFI GPT layout](https://uefi.org/specs/UEFI/2.10/05_GUID_Partition_Table_Format.html).
2. The dedicated-install VM image has separate ESP and LiamFS partitions. A real installer still needs explicit disk identity, non-destructive defaults, separate confirmation of any erase, hardware I/O and persistent kernel mount support, scalable crash-safe storage, verification, power-loss recovery and rollback. The current LiamFS v1 is a fixed educational prototype (16 inodes, 512 bytes per file), not a production filesystem.
3. Secure Boot trust chain, protected kernel/user memory, credentials, application
   permissions, recoverable user faults, driver isolation and entropy.
4. Real laptop test matrix for cold/warm boot, UEFI, NVMe/SATA, USB keyboard and
   mouse, GPU display, audio, thermal/power and suspend/resume. Test on a spare
   drive before supporting existing operating systems or dual boot.
5. Measure boot time, idle RAM, CPU, frame latency and disk footprint with
   reproducible baselines. Do not mistake small fixed limits for efficiency.

## Future Settings update system

After safe installation and persistence exist, design a signed, versioned
manifest from immutable release tags on Production. Use pinned update trust,
anti-rollback metadata, resumable downloads, integrity checks before staging,
A/B system slots or transactional snapshots, health-confirmed reboot, and
automatic rollback. Provide Settings UI with check, download, install, reboot,
pause and change history. The current checksum file alone is not a secure
update mechanism. Keep release tags, not competing long-lived branches.
