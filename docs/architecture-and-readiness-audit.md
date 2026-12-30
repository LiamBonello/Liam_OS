# Liam OS architecture and readiness audit

**Reviewed snapshots:** Production `1b99847b71f535096453a1a397e58e18b381b52e`; development `e51c8ed3e79bd9e23f3b37299a8de382ecc6f0ae`.

**Status: experimental native x86_64 OS, not production-ready.** Boot only in a VM with disposable disk-image files. Never pass physical disks through to the guest. The normal image in the consolidated Production branch has persistent storage deliberately offline pending a partition-aware storage implementation. The destructive storage-smoke image is not a distributable OS.

## Architecture

- At the time of this historical audit, a legacy i386 GRUB Multiboot target remained as a reference. It has since been retired from the current source tree. Both root and core Makefiles now target native x86_64 GRUB Multiboot2. The x86_64 bootstrap remains intact.
- The x86_64 path initializes paging, GDT/TSS/IDT, physical-page allocator, early heap, process/address-space handling, ELF64 loading, a bespoke syscall ABI, embedded VFS and user applications.
- Development adds PCI/device discovery, ACPI, AHCI/NVMe and a tiny LiamFS, USB HID and HDA foundations, e1000 diagnostic ring work, service processes, framebuffer rectangles and a serial shell. This is substantial native OS engineering, but device diagnostics and app readiness messages are not general-purpose drivers or fully functional desktop applications.
- Host scripts build ISO/USB and a GPT/EFI bootable disk-image candidate, and exercise BIOS/UEFI QEMU boot, a host-built installer and interactive serial-shell smoke scenarios.

## Critical risks and recommended sequence

| Priority | Finding | Direction |
| --- | --- | --- |
| P0 | AHCI/NVMe writes a fixed diagnostic LBA at boot; LiamFS auto-formats fixed whole-disk LBAs when metadata is missing, and filesystem smoke probes delete/recreate paths. | This PR isolates destructive diagnostics to explicitly opted-in VM tests; replace with a bounded partition block device, GPT validation, explicit disk identity and installer confirmation, read-only recovery, transactional metadata, and tests for disks containing existing data. |
| P0 | x86_64 syscall pointer checks validate a broad numerical user range rather than present/user/writable mappings. Kernel dereferences can fault or access supervisor mappings. | Introduce per-process page-table-aware copy_from_user/copy_to_user, recoverable fault handling, bounded string copying, and malicious-pointer regression tests. |
| P0 | x86_64 boot checks NX availability but does not enable EFER.NXE or mark writable user data/stack NX; CR0.WP is not explicitly enabled. | Establish W^X, CR0.WP, no writable executable mappings (including aliases), guard pages, proper executable segment flags, safe syscall return, and later SMEP/SMAP and supported mitigation features. |
| P0 | Global syscall stack/saved user RSP and polling routines are not a multicore-safe runtime. | Per-CPU kernel stacks and synchronization, APIC/SMP, FPU/SSE/XSAVE context isolation, bounded interrupts and preemption. |
| P0 | Release readiness previously grepped test-script marker text instead of executing tests. Current branch tips have no associated Actions runs at review time. Secure Boot-capable and TPM-capable hardware are target requirements, not implemented trusted boot. | CI on each exact commit, actual serial test results and negative disk-write regression, immutable signed release manifest, verified boot and recovery. No release certification until the production gate can genuinely pass. |
| P1 | 65,536 tracked 4 KiB physical pages cap the current allocator at 256 MiB, and freeing a page linearly searches free entries. Only 64 process records, 4 image pages (16 KiB), 8 open files per VFS state, 512-byte RAM file buffers, 16 LiamFS inodes. | Scalable physical and virtual allocators, reclaim/page cache, larger demand-backed stacks/heaps/files, storage capacity and fault stress tests. Low limits are not demonstrated memory efficiency. |
| P1 | Kernel compiles at -O0; sleep uses a PAUSE polling loop; framebuffer fills individual pixels. | Benchmark optimized release builds separately from debug, event-driven waits, proper interrupt scheduling, dirty-region rendering, real GPU acceleration. |
| P1 | Filesystem and userland lack general desktop permissions, production authentication, robust package/update trust and a full developer runtime. | Credentials/access control, service privileges, entropy and cryptography, signed updates, SDK/ABI documentation, libc/POSIX subset, native compiler/toolchain port. |
| P2 | No accelerated GPU stack/Vulkan, broad game compatibility layer, full network protocol stack, or full application/audio ecosystem demonstrated. | Build hardware abstraction, DRM-like GPU interfaces and a supported userspace graphics implementation; TCP/IP, sockets, audio mixer and device support before games. |

## Validation evidence and reproduction

Host checks at review time: all 55 Production C translation units and all 63 development C translation units compiled using GCC with freestanding architecture flags and no warnings. This was an independent compile check, **not** the repository's Clang/NASM linked build. Shell syntax checks passed. The storage-safety mock-disk host regression passes, including exact opt-in tokens, default refusal, nonblank/read-error rejection, successful disposable formatting, and refusal on a subsequent ordinary boot.

The environment lacked NASM, Clang/LLD, GRUB tooling, QEMU and OVMF, so build/link/boot, physical hardware, actual performance and complete runtime regression remain unverified. The draft must not be merged as a certified release solely on host checks.

On a Linux host with toolchain, QEMU, OVMF, GRUB BIOS/EFI modules, xorriso, mtools and gdisk:

```sh
make check-storage-safety-host
make check
make check-x86_64-uefi
make check-x86_64-disk-safety
make check-x86_64-installed-disk
make check-x86_64-installer
make production-check
```

The storage smoke suite builds a separate destructive-test ISO and disposable disks. The normal-boot safety suite exercises both AHCI and NVMe images and compares them byte for byte afterwards. The production gate intentionally fails until a partition-aware writable installed system exists.

## Resource goals (proposals, not measurements)

Use a reproducible 4-core x86_64 QEMU configuration, then physical Intel and AMD systems. Record compressed/uncompressed ISO sizes, installed allocated bytes, idle resident memory and reclaimable cache separately, CPU idle residency, boot time, frame-time percentiles and audio underruns. First aim for a minimal shell/base system below 128 MiB idle and a usable accelerated desktop below 512 MiB idle; keep developer and game runtimes optional. Do not remove security protections or degrade functionality to meet a size target. Establish 4 GiB minimum as a compatibility target only once the allocator and device matrix actually support it.

Start with stable native shell, safe install and recovery; then a native SDK and POSIX subset, networking, graphics and audio; finally a game compatibility strategy. Windows and Linux gaming/application compatibility is a separate, large undertaking, not implied by x86_64 or ELF support.

## Consolidated Production follow-up

The former development and storage-safety histories have been fast-forwarded into Production. Production is the sole intended long-lived branch; no release should be promoted solely because the branch is named Production.

- The physical allocator now tracks only currently mapped RAM (first 1 GiB), excludes the boot-info and replaced identity aperture, rejects reserved and duplicate frees, and uses 64 KiB of bitmaps in place of a 512 KiB stack of page addresses. RAM beyond the window is still not usable by the kernel.
- The syscall boundary now walks active page tables, checks effective user/read-write permissions, and rejects unmapped and noncanonical ranges. The checks assume the current single-core address-space lifetime; recoverable fault handling and SMP-safe copying remain necessary.
- NX and CR0.WP are enabled before replacement page tables, and user stack/writable ELF pages and the direct map are non-executable. W+X ELF segments and overlapping writable/executable pages are rejected. Kernel identity aliases and non-writable non-executable ELF segments still require a complete W^X design.
- The regular-file image builder refuses symlinks, stages its output and replaces it only after successful creation. The raw USB image uses a GPT/FAT EFI system partition with removable-media BOOTX64.EFI. It is not a partitioning installer or a persistent OS.
- CI on Production builds and tests the actual USB artifact in a 2 GiB UEFI VM before uploading it with hashes and source commit. Physical laptop boot, USB input, secure boot, power management, GPU acceleration and installation are not certified.

See [USB and installation readiness](usb-and-installation.md) for reproduction and the remaining install gate.

Follow-up: removed two writes beyond the syscall stack top, expanded the syscall stack to 16 KiB, made blocking shell reads halt between interrupts when safe, and made timer waits wrap-safe. Idle CPU usage still requires measurement; timer and other driver polling remain.

## Native update layout follow-up

Native integrity manifest parsing and SHA-256, A/B journal serialization and
policy, and a dedicated installed-image update partition are now implemented.
The installed VM image reserves an empty 65 MiB update region, separate from
the read-only 16 MiB LiamFS root. Journal inspection in native installed boot
does not enable disk writes or verified boot. Power-cut record tests are
host simulations; native durable writes and trial boot/recovery still block
installation and OTA. See [system updates](system-updates.md).

Follow-up: an allocation-free streaming SHA-256 and bounded A/B transaction
engine now stage, verify and commit records on private RAM and regular-file
test backends. Simulated volatile-cache loss and interrupted callbacks exercise
recovery; native boot runs the private RAM lifecycle. Physical AHCI/NVMe
write/flush integration, verified boot and authenticity remain release gates.


## Disposable-device transaction follow-up

The storage diagnostic kernel and standard kernel are now linked separately.
The standard kernel refuses the destructive storage token. A single Production
workflow gates boot/test artifacts and includes a marked VM-only transaction
against AHCI and NVMe with actual command-level flush and software-cache bypass.
The test verifies the exact final journal and payload bytes and untouched
sectors independently on the host. This extends the RAM and regular-file
test coverage, not the supported physical installation surface.
Native secure boot, authenticated OTA transport and real desktop hardware
drivers remain release blockers.

## Installed persistence follow-up

An experimental COW snapshot envelope now protects the small LiamFS root
inside its existing GPT partition, with two independently checksummed records
and two 64 KiB banks. Host-staged filesystem changes are validated before
publication; the native boot selects a complete verified bank and mounts a
read-only RAM copy. The host simulator exhaustively injects callback failures
and torn commit records. The consolidated VM gate adds saved-file and recovery
boots without removable media. The large-file and writable native filesystem,
real hardware qualification, disk identity/erase/install safeguards, native
verified trial boot and network update trust remain mandatory release blockers.
