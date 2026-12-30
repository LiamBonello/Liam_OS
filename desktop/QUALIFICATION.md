# Desktop release qualification

Initial status: **NOT CERTIFIED — RELEASE BLOCKED**. An automated live test is necessary
but insufficient. Record the exact source SHA, ISO SHA-256, date, tester, and result for
each item. Do not mark anything passed without running it. Do not publish a stable release
or recommend a physical installation until the applicable rows have pass evidence.

## 1. Automated exact-artifact checks

- [ ] Debian packages resolve and signed archive metadata validates.
- [ ] BIOS and UEFI boot entries and live filesystem verified on the exact ISO.
- [ ] Secure Boot UEFI USB boot in QEMU; guest reports Secure Boot enabled.
- [ ] Live Plasma user session, local Firefox page render, working virtual Ethernet
      and delivered keyboard event.
- [ ] SATA filesystem and NVMe swap sentinel disks remain unchanged.
- [ ] Record exact package/source versions, ISO hash and source commit.

## 2. Installed VM — disposable blank virtual disk ONLY

Test the same ISO under UEFI Secure Boot with OVMF VARS copied into a writable temporary
file. Virtual disks must be newly created ordinary files, never passed-through drives.
Attach an additional sentinel disk as well. Choose the installer's erase option **only**
for the identified blank virtual disk; verify model/size and confirmation screen.

- [ ] Cancel installer on the first attempt; compare both disks byte-for-byte unchanged.
- [ ] Install to a blank at least 64 GiB virtual disk using explicit disk selection.
- [ ] Verify the untouched sentinel disk hash (after cancel, install and reboot).
- [ ] Power off, detach ISO, boot from installed disk with Secure Boot still enabled.
- [ ] Verify root filesystem is persistent and writable; create a test file, cold boot,
      and verify it persists. Confirm correct EFI partition and root partition.
- [ ] Log in with explicitly created user/password; no live-account password,
      automatic login, remote login listener, or passwordless sudo on installed OS.
- [ ] Verify the installed Liam support package, its GRUB configuration and that Discover shows Debian updates; authenticate the Liam archive when configured and upgrade the support package without the USB.
- [ ] Install and remove a small signed Debian package, perform a security update,
      reboot and verify persistence. Confirm official Debian security/updates sources.
- [ ] Confirm Firefox network TLS and Discover install/removal; test audio and
      desktop input, reboot, recovery boot and clean shutdown.
- [ ] Test installation on both SATA and NVMe, and optional encryption if advertised.
- [ ] Check the installed system no longer exposes live-only installers/diagnostics
      that can write disks automatically. The CI smoke service must never run installed.

## 3. Physical laptop (LIVE ONLY initially)

**2026-12-30 evidence (prior candidate commit 4170639428927a0f20b41fd7ad2220b612356f5d):**
User reported working keyboard, touchpad, Wi-Fi, browser and audio. Inventory showed
i7-9750H (12 threads), 16 GB RAM, Kingston 256 GB NVMe, 1 TB SATA, Intel UHD 630
and GTX 1660 Ti Mobile. On DMI `ROG Strix G531GU_G531GU`, ordinary boot was
unstable; `nomodeset` booted with software-only rendering. Reboot with
`module_blacklist=nouveau` gave accelerated Intel OpenGL 4.6 and Vulkan;
user video showed the Intel-selected vkcube rotating. Secure Boot was disabled
on this machine. NVIDIA acceleration remains untested. Both internal disks still
have BitLocker signatures: the owner selected the 256 GB Kingston NVMe as the
intended install target, preserve the 1 TB SATA drive. This is not permission
to erase any disk without the final confirmation and backup checks. Re-test
with the new candidate; this is not evidence of installed-system qualification.


Target ASUS ROG Strix GL531GU-AL038T (expected i7-9750H, GTX 1660 Ti, Intel 9560 Wi-Fi,
16 GB RAM; inventory may differ). Test an Intel and AMD desktop/laptop before advertising
generic amd64 compatibility. Record actual PCI/USB IDs, not serial numbers.

| Feature | Evidence required |
| --- | --- |
| Boot | Cold and warm UEFI boot, Secure Boot, recovery behavior |
| CPU/RAM | All cores/threads and expected RAM visible; idle and load stable |
| Input | Built-in PS/2 or I²C keyboard, USB wired/wireless keyboard, touchpad, mouse, hotplug; Bluetooth keyboard/controller after pairing |
| Drives | Actual SATA/NVMe models, correct capacity and read-only discovery; no auto mount/swap |
| Display | Native panel resolution, external display, brightness; Intel/AMD/NVIDIA drivers as applicable |
| Graphics | Hardware (not software-only) OpenGL/Vulkan renderer, stable driver and correct GPU; test gaming temperatures |
| Networking | Connect Wi-Fi and Ethernet; reconnect following suspend; Bluetooth pairing |
| Audio | Speakers, headphones, microphone, volume controls |
| Laptop power | Battery readings, charging, lid, suspend/resume, shutdown, thermal/fan behavior |
| Peripherals | Webcam, USB storage (only spare media), game controller, printer as available |
| Apps/games | Firefox HTTPS, Discover, chosen Steam game including Proton where supported |

A single laptop passing does not certify every possible device. For hardware that
fails, document the device ID, kernel/driver version and a safe workaround or mark
it unsupported. No routine BIOS/firmware flashing is required to pass this checklist.

## 4. Physical install (only after 1–3)

Use only a specifically identified empty intended drive, preferably disconnect all
other drives. Back up anything important. Confirm disk model/capacity in Calamares
before the final explicit erase action. Then repeat the installed-VM checklist on the
target, test sleep/wake on battery and AC, and verify updates, graphics drivers and
games. Establish a recovery USB and documented reinstall/backup path.

## 5. Stable publication
- [ ] Security review and patch/update cadence established.
- [ ] Source package/license and firmware redistribution review complete; required sources available.
- [ ] Immutable release artifact with exact hash, source commit, verified test evidence,
      signed manifest and verifiable public key.
- [ ] Compatibility limitations, installation and recovery instructions published.
- [ ] Explicit owner approval after the physical qualification.
