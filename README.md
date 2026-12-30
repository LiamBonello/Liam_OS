# Liam OS

Liam OS develops its own independent x86-64 kernel, drivers, system services,
userland and desktop. It is not a Linux distribution and does not use a Linux
kernel or Debian userland. Production is the authoritative development branch.

**Status: experimental, live/test-only.** The current native kernel is not an
everyday desktop OS yet. Hardware compatibility, writable installation, native
networking, graphics acceleration, third-party applications and safe automatic
updates are still development milestones, not release claims.

- [Architecture and readiness audit](docs/architecture-and-readiness-audit.md)
- [Live USB and installation readiness](docs/usb-and-installation.md)
- [Native signed update architecture and development gates](docs/system-updates.md)
- [Physical laptop qualification plan](docs/laptop-qualification.md)

Use the root Makefile for native development. Host build tools (such as Clang,
NASM, GRUB, Python, OpenSSL and QEMU) do not make the shipped kernel Linux-based.
The obsolete 32-bit i386 implementation and the separate Debian desktop
experiment are no longer part of the current source; Git history is retained.
The 32-bit Multiboot2 entry stub needed to enter x86-64 long mode is retained.

`make check-update-safety-host` exercises the signed host update lab and native
metadata/integrity code, A/B journal policy and native transaction engine
on disposable RAM and regular-file backends. The installed VM image reserves
two empty system slots separate from the root, with read-only journal inspection.
The root now uses a bounded copy-on-write snapshot envelope: two 64 KiB banks
and independent checksummed commit records. Host tests save and reopen files,
exercise power-loss recovery, and qualify disk-only boot and fallback in VMs.
The native runtime still cannot save to physical storage.
GitHub Actions runs one Production qualification workflow. It also checks
the actual native boot and a separate, destructive VM-only kernel with marked
AHCI/NVMe fixtures, flush and cache-bypassing reads and exact disk-byte checks.
The normal distributed kernel cannot enable destructive diagnostics by a
boot command-line option. The sole laptop test artifact is the live USB.
A passing experimental build is not permission to install onto a real laptop.
