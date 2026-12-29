# Liam OS

Liam OS now has two deliberately separate operating-system development tracks.

| Track | Purpose | Status |
| --- | --- | --- |
| [Liam OS Desktop](desktop/README.md) | Daily-use Linux desktop with a browser, application installer, gaming ecosystem and broad PC hardware driver coverage | Candidate build pipeline; not yet certified for physical installation |
| [Liam OS Native](docs/architecture-and-readiness-audit.md) | Original x86_64 kernel and operating-system research | Experimental; its current USB images are live/test-only |

## Desktop

The Desktop edition uses Debian 13 (trixie), the upstream Linux kernel and KDE Plasma.
It adds an interactive graphical installer, local hardware diagnostics, Firefox, Discover
and security-update configuration. It does **not** make the original kernel binary-compatible
with Linux or Windows. The native source, tests and build targets remain unchanged.

Build and validation instructions: [Desktop developer guide](desktop/README.md).
The [Desktop candidate workflow](.github/workflows/desktop-candidate.yml) uploads an ISO
only after successful live-VM checks. It is not a general availability release.
Always verify the checksum and complete the physical live-session checks before
considering installation.

## Native

The obsolete 32-bit i386 implementation and build targets have been removed from the current source tree. Historical revisions remain in Git. The 32-bit Multiboot2 entry stub needed to enter x86_64 long mode is retained.

Use the root Makefile for the original kernel. See the [native USB and installation
readiness guide](docs/usb-and-installation.md). Do not use any experimental native
installed-disk image on a real laptop.
