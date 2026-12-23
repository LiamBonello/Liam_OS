#!/usr/bin/env sh
set -eu

cat <<'PROFILE'
Liam_OS x86_64 hardware compatibility profile
==============================================

Target class:
- Modern x86_64 laptop or desktop PC designed for UEFI boot.
- Intended baseline is similar in shape to mainstream Windows 11-era hardware, but validated by Liam_OS drivers and boot paths rather than Windows driver compatibility.

Processor:
- 64-bit x86_64 CPU.
- 1 GHz or faster.
- 2 or more cores recommended.
- Required CPU features: long mode, CPUID, MSR, SYSCALL/SYSRET, NX.

Memory:
- 4 GiB RAM minimum target.
- More memory is recommended for future graphical applications and larger persistent volumes.

Storage:
- 64 GiB or larger disk minimum target for installation.
- Supported boot/storage controller targets: AHCI SATA and NVMe.
- Persistent LiamFS system volume with fsck/repair readiness is a future production requirement.
- Normal boots deliberately leave physical storage offline. Writable storage diagnostics require the dedicated disposable-VM test ISO.

Firmware and boot:
- UEFI x86_64 boot capable firmware.
- UEFI GOP framebuffer support required for graphics output.
- UEFI Secure Boot capable hardware is part of the target baseline.
- BIOS/CSM GRUB multiboot2 remains supported for development and virtual machines.
- Secure Boot must be disabled for unsigned local builds. Secure Boot can become supported when Liam_OS boot artifacts are signed.

Security:
- TPM 2.0 capable hardware is part of the target baseline and reserved for future measured/trusted boot work.
- TPM is not required by the current boot path.

Graphics:
- UEFI GOP linear framebuffer required.
- DirectX 12/WDDM is a Windows driver model, not a Liam_OS kernel interface; the comparable target is a modern GPU that exposes UEFI GOP today and can support native drivers later.
- Native accelerated Intel/AMD/NVIDIA GPU drivers are future hardware-enablement work.

Input:
- USB xHCI keyboard and pointer boot paths required.
- PS/2 keyboard and mouse remain supported as fallback where firmware/hardware exposes them.

Power and ACPI:
- ACPI RSDP plus RSDT or XSDT required.
- FADT required for power-management foundation.
- PM1 event/control blocks and fixed power-button reporting are expected.
- Battery, lid, thermal zones, suspend/resume, and vendor-specific ACPI namespace behavior require per-hardware validation.

Audio:
- Intel HDA-compatible controller target.

Network:
- Intel e1000-compatible Ethernet is the current validated network target.
- Wi-Fi and Bluetooth chipsets require future drivers.

Installation media:
- The USB artifact is intended for VM testing; do not boot on a computer with valuable disks.
- Installed UEFI disk image validation is supported through liam_os_x86_64_installed.img.

Current validation scope:
- QEMU x86_64 BIOS/CSM smoke.
- QEMU x86_64 UEFI smoke using OVMF.
- QEMU installed-disk UEFI smoke.
- Development validation checks artifacts and runs VM smoke tests; these do not certify physical-hardware safety or production readiness.
- Normal-boot disk safety test verifies attached throwaway AHCI/NVMe images are unchanged.
- Production is blocked until partition-aware storage and a safe installed writable system are implemented.
PROFILE
