# Liam OS Desktop — amd64 release candidate

## Why a separate edition?

The original Liam kernel has its own ABI, filesystem, boot flow and drivers. It cannot
run Firefox, Steam, Windows executables or Linux graphics/wireless drivers merely by
adding a GUI. Its native production gate deliberately fails. This edition uses the
upstream Linux hardware and software ecosystem while preserving all native development
in the same repository.

We use the supported Debian 13 (trixie) suite and the official Debian KDE live-task and
Calamares settings packages. Upstream package signatures stay enabled. KDE and the
installer retain their upstream appearance and identity; the Liam welcome page and
hardware tool are additions, not an imitation of Windows.

## Included in the candidate recipe

- KDE Plasma desktop, taskbar, launcher, settings, Dolphin, Konsole and office tools
  through Debian's KDE task.
- Firefox ESR for the web and Discover for Debian package management; Flatpak backend
  for optional Flatpak applications.
- Calamares graphical installer configured by Debian; no unattended physical installer.
- Kernel drivers for mainstream amd64 PCs, USB HID, PS/2, I²C HID, PCI/PCIe, SATA/AHCI,
  NVMe, ACPI, SMP, memory management, standard displays and network adapters.
- Intel, AMD and NVIDIA graphics firmware, Mesa OpenGL/Vulkan userspace, common Intel,
  Realtek, Broadcom, Atheros and MediaTek Wi-Fi firmware, CPU microcode.
- NetworkManager, Bluetooth, PipeWire/WirePlumber and firmware update tooling.
- Automatic Debian security checks and unattended security upgrades, with no automatic
  reboot. Discover exposes regular updates as well.
- Liam Hardware Check (local, read-only inventory), the Liam welcome page and a Liam OS Updates launcher. These are maintained in the versioned `liam-desktop-support` package.

Driver/firmware inclusion is not a guarantee of functionality. Linux is not Windows;
Windows-only drivers, ARM laptops, specialty peripherals, newer/proprietary devices and
some games may not work. The NVIDIA proprietary driver is deliberately not installed
in the base candidate: it requires hardware-specific selection and Secure Boot module
signing validation. No automatic third-party app or gaming account setup is performed.

## Build in a disposable Debian 13 amd64 VM

Do **not** build as root directly on your daily-use laptop. The live-build tool mounts
filesystems and chroots. Use an isolated build VM with network access and enough free
disk (recommend 35 GB). For example:

```sh
sudo apt-get update
sudo apt-get install live-build debootstrap ca-certificates xorriso squashfs-tools grub-pc-bin grub-efi-amd64-bin mtools dosfstools python3
make desktop-check
sudo make desktop-build
```

The output directory must be new or empty (default when building via Make: dist/desktop). The builder never accepts a block-device
target. It uses ordinary files, preserves build logs and refuses unsigned Debian APT
metadata. The codename is fixed; versions follow Debian security updates, so rebuilds
are not necessarily bit-for-bit reproducible. The exact build's ISO hash and package
versions are recorded. The upstream bootloader shim and signed kernel support are
requested explicitly. The live GRUB menu offers normal, Intel hybrid and basic graphics recovery entries; on the tested ROG Strix G531GU_G531GU it attempts to select Intel hybrid by SMBIOS, otherwise normal boots after 10 seconds. All custom entries retain the live disk-safety flags. If SMBIOS is unavailable, choose the Intel hybrid entry manually. Serial kernel logs are enabled, but the live serial login service is masked. A custom ISO as a whole is not authenticated by Secure Boot.

On GitHub the workflow uses a privileged Debian build container only on a disposable
hosted runner, with a read-only source mount and no repository write token or secrets.
It runs a real ISO-level verification; failed builds do not yield a candidate ISO.

The candidate artifact is `liam-os-desktop-LIVE-CANDIDATE-amd64-<commit-sha>`. It must
contain `liam-os-desktop-amd64.iso`, `SHA256SUMS`, `VM-RESULT.json`, and the source
commit in `CANDIDATE.txt`. Do not use an artifact labelled native, experimental or
installed image as this desktop edition.

## Automated live verification

On an isolated Linux test machine with QEMU and OVMF Secure Boot firmware:

```sh
sudo apt-get install qemu-system-x86 ovmf e2fsprogs util-linux
(cd dist/desktop && sha256sum -c SHA256SUMS)
python3 desktop/check-vm.py dist/desktop/liam-os-desktop-amd64.iso --report-dir dist/desktop
```

The VM boots the exact ISO as a read-only emulated xHCI USB device, with Secure Boot
enabled, no real disk passthrough, and restricted virtual networking. It validates
a Plasma process under the live user, actual DHCP, Firefox rendering a local page,
Calamares configuration, package presence, USB keyboard detection and an actual
injected evdev F8 press. Two newly-created writable SATA/NVMe sentinel files hold
filesystem/swap signatures and their hashes must remain byte-identical.
The test saves serial output, exact ISO GRUB configuration, and screenshots of the firmware/GRUB/desktop or failure state. The test records what passed; it does not certify physical drivers, installation,
internet access, game performance, input on all devices or long-term disk integrity.

## Laptop live-test sequence

See [qualification checklist](QUALIFICATION.md) before installation. The existing
ASUS hardware notes remain in [hardware-asus-gl531gu.md](../docs/hardware-asus-gl531gu.md).

1. Wait for the desktop candidate workflow to pass for the exact commit. Extract
   its archive and verify SHA-256 against the job's recorded value. Do not treat
   an unsigned hash as publisher authentication.
2. On another computer, flash the **desktop ISO** using a reputable raw image
   writer to an expendable USB stick (16 GB recommended). The selected USB is
   overwritten. Never select one of your laptop's internal drives.
3. On the ASUS ROG Strix GL531GU, use the UEFI boot menu and select the USB.
   Retain Secure Boot enabled for the first attempt; do not clear keys or
   alter storage controller settings. If it does not boot, collect the error.
4. Choose the live session first. Open Liam Hardware Check from the application
   launcher. Test both built-in and external input, Wi-Fi, Bluetooth, display,
   sound, CPU/RAM, storage discovery, battery, thermals and sleep/wake. Do not
   mount or write to internal disks. Live mode is nonpersistent by default. On the tested ASUS laptop, boot the Intel hybrid entry (which blacklists only nouveau) if the normal entry fails. We confirmed accelerated Intel OpenGL and Vulkan using that workaround on the physical laptop.
5. The graphical installer is Debian Calamares. Do not start it on a physical
   machine until the installed-VM and hardware checks in QUALIFICATION.md have
   passed. Select the intended disk by model and capacity; disconnect other
   drives if possible. Formatting a drive previously does not imply consent to
   erase the wrong drive. Back up anything of value.

## Applications and gaming (installed system)

Use the Liam OS Updates launcher (Discover) to update and install Debian applications. For the Liam-specific package, see [signed update archive setup](updates/README.md). Until the owner has configured the signing key and published the archive, only Debian updates work. Once installed and the authenticated archive is enabled, later Liam package updates do not need an ISO reflash. Optional per-user Steam
installation via Flathub after testing working graphics and networking:

```sh
flatpak remote-add --user --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo
flatpak install --user flathub com.valvesoftware.Steam
```

Then launch Steam from the application menu, sign in personally, and check individual
game compatibility. Native Linux games need not use Proton; supported Windows titles
can use Steam Play/Proton. Windows kernel anti-cheat, DirectX features, DRM and device
drivers are not universally compatible. Test games individually. Do not install
untrusted scripts or disable Secure Boot to load an unsigned driver.

If the ASUS GTX 1660 Ti is detected but not accelerated, review the currently supported
Debian NVIDIA packages for the exact GPU and kernel first. Confirm version support,
security update status and module signing/MOK enrollment. The installed GRUB configuration applies the tested nouveau blacklist only when the exact G531GU DMI product and both tested PCI IDs match. The blacklist does not disable the proprietary NVIDIA driver. Install and test the correct Debian driver after the installation and applicable Secure Boot review; use `nvidia-detect` to identify a recommendation. Do not blindly install a
downloaded NVIDIA .run file. Test acceleration and system temperatures before gaming.

## Upstream references

- [Debian Live install media](https://www.debian.org/CD/live/)
- [Debian live-build options](https://manpages.debian.org/trixie/live-build/lb_config.1.en.html)
- [Debian KDE live task](https://packages.debian.org/trixie/live-task-kde)
- [Calamares Debian settings](https://packages.debian.org/trixie/calamares-settings-debian)
- [Debian NVIDIA guidance](https://wiki.debian.org/NvidiaGraphicsDrivers)
- [Flathub Debian setup](https://flathub.org/setup/Debian)

## Release status and distribution

No production release is created automatically. The image may contain packages under
multiple free and redistributable firmware licenses; package copyright notices must
remain present. Before general distribution, review all included package licenses,
provide corresponding sources where required (including exact versions from the
package manifest), and publish a signed release manifest with a trusted public key.
GitHub workflow SHA-256 proves integrity against its recorded bytes, not a fully signed
Liam release. Installed-system and real hardware qualification are mandatory.
