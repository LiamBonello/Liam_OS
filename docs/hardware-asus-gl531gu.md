# Physical hardware reference: ASUS ROG Strix GL531GU-AL038T

This is the owner's intended first laptop test target, not a hardware certification. The owner has chosen dedicated installation instead of dual boot. This does not authorize automatically writing to any disk; a specific drive must still be identified and explicitly confirmed at installation time.
The case label establishes the model, manufacturing date (2019-09) and Intel 9560NGW wireless module. Do not retain or publish the laptop serial number.

## Expected original configuration

- Intel Core i7-9750H (Coffee Lake Refresh-H, 6 cores / 12 threads).
- NVIDIA GeForce GTX 1660 Ti (Turing, 6 GB); Intel integrated graphics may also
  be present. Confirm which GPU owns the internal panel and firmware framebuffer.
- 16 GB DDR4 RAM, 15.6-inch 1920x1080 display.
- Original storage: 256 GB SSD plus 1 TB hard drive. Confirm actual drives,
  controller modes and logical sector sizes; parts may have been replaced.
- Intel Wireless-AC 9560 CNVi Wi-Fi/Bluetooth; ASUS support also lists Intel
  Serial IO and Realtek audio. Exact PCI/USB device IDs are still required.
- UEFI firmware. Secure Boot signing and measured boot are not implemented.

Sources: [ASUS GL531GU support](https://www.asus.com/supportonly/gl531gu/helpdesk_download/)
and [exact SKU specifications](https://tweakers.net/pricewatch/1425496/asus-rog-strix-gl531gu-al038t.html).

## Hardware enablement order

1. Validate the latest exact raw USB artifact in CI; verify hashes and use an
   isolated VM before a live test. In the first live USB test, do not overwrite or repartition either
   physical disk. Live USB boots leave storage offline. The installed test image requests a strictly read-only mount by unique GPT ID; no native physical installation is enabled.
2. Confirm cold boot, firmware GOP, framebuffer geometry and visible shell,
   then keyboard input (internal PS/2 or USB HID), external USB keyboard,
   pointer and external display. The firmware GOP is not accelerated graphics.
3. Validate ACPI, interrupt routing, APIC/SMP, PCI IDs, NVMe and AHCI geometry,
   and read-only hardware discovery. Confirm actual storage capacity, thermal
   reporting, fan behavior, power/lid events and battery before lengthy loads.
4. Implement safe partition-relative persistent storage, a verified installer
   and rollback; test only on a dedicated empty drive. Do not change RAID/AHCI
   settings or Secure Boot settings of the owner's existing Windows install.
5. Native Intel and NVIDIA graphics acceleration, wireless networking,
   Bluetooth, HDA codec, touchpad, gaming and developer compatibility require
   more work. For Turing: official NVIDIA Windows/Linux binaries cannot be
   assumed compatible with this custom kernel. Graphics enablement must account
   for firmware, driver interfaces, memory management, display outputs, and
   the actual graphics topology.

## Collect current hardware inventory from Windows

In PowerShell (read-only commands):

```powershell
Get-CimInstance Win32_Processor | Select-Object Name,NumberOfCores,NumberOfLogicalProcessors
Get-CimInstance Win32_ComputerSystem | Select-Object Model,TotalPhysicalMemory
Get-CimInstance Win32_VideoController | Select-Object Name,PNPDeviceID
Get-Disk | Select-Object FriendlyName,BusType,PartitionStyle,Size,LogicalSectorSize
Get-PnpDevice -PresentOnly -Class Net,Display,HDC,SCSIAdapter,USB,MEDIA,Mouse,Keyboard | Select-Object Class,FriendlyName,InstanceId
```

Check BIOS Mode and Secure Boot State via System Information (msinfo32). Do not
share serial numbers, BitLocker recovery keys, or other credentials.

## Benchmark targets (not measurements)

Record boot-to-shell and boot-to-desktop time, available/used memory, idle CPU
and power, CPU scheduling behavior, framebuffer latency and eventually GPU
frame latency. The current kernel only allocates within the first GiB and has
no supported accelerated NVIDIA graphics or Wi-Fi driver. Do not run sustained
gaming loads before thermal/power behavior is validated.

## First physical USB boot feedback (25 December 2026)

The unsigned experimental image reached the laptop firmware, which correctly rejected
its unsigned UEFI loader with Secure Boot enabled. With Secure Boot temporarily disabled
on the dedicated test laptop, the next observable error was GRUB's `no suitable video
mode found`. This does not establish a successful kernel boot. The old USB hard-coded a
1024x768 framebuffer preference and did not explicitly preload GOP video modules.
The new build requests any firmware-supported resolution, includes EFI GOP and all_video,
provides a compatibility display menu, and renders interactive stdout on a bounded
framebuffer terminal rather than requiring a serial port. No GPU acceleration is claimed.
The old image must be replaced only after the new live-only CI succeeds. Re-enable Secure
Boot after testing. No other BIOS changes or key resets are needed.

A separate live-only GitHub workflow verifies the exact USB image, visible framebuffer
terminal and byte-identical writable attached SATA/NVMe sentinel images before uploading
it. It does NOT certify persistent installation or update support. The installed-boot
whole-disk integrity gate remains strict; previous traces showed writes to the EFI
partition before native kernel readiness, requiring separate investigation.

## Second physical USB test (26 December 2026)

The experimental live image reached the visible `Liam_OS x86_64 shell online`
and `boot-pipeline: init ready` prompt on the laptop, but the built-in keyboard
was unresponsive. Windows Device Manager reports a PC/AT Enhanced PS/2
Keyboard (101/102-Key), a HID Keyboard Device and ASUS Number Pad.
The previous driver relied on firmware leaving the first i8042 channel
enabled; its readiness only reflected interrupt-mask state. The targeted
candidate explicitly configures the PS/2 controller, acknowledges scan-set
selection and enables scanning, with bounded keyboard-only polling as a
fallback for legacy IRQ delivery differences. The live USB gate now requires
a real QEMU PS/2 keystroke sequence to execute a shell command without serial
input, in addition to the existing storage sentinels and checksums. Physical
keyboard functionality still requires a repeat test on the laptop. Native
USB HID input, touchpad support, physical disk installation and native OTA
remain separate work.

## Built-in keyboard investigation after `57c9586`

The kernel remaps the 8259 PIC and unmasks IRQ0 and IRQ1. It relies on the
interrupt route left by firmware and GRUB for delivery to the CPU. The PIT
boot check waits for three actual IRQ0 ticks within a bounded loop. A failed
check still allows the shell to start. The old blocking stdin syscall then
polled i8042 once and executed `hlt` whenever IF was set. If both keyboard
and timer delivery were unavailable, a scan code could sit in i8042 with
the CPU halted. Setting IF alone does not establish a working interrupt route.
ACPI also allows the APIC-mode PIT input to differ from its legacy IRQ number.
[Intel APIC programming guide](https://cdrdv2-public.intel.com/835754/253668-sdm-vol-3a.pdf),
[ACPI interrupt source overrides](https://uefi.org/specs/ACPI/6.6/05_ACPI_Software_Programming_Model.html#interrupt-source-override-structure).

The original raw USB image executed `version` in QEMU with normal IRQ
delivery and stalled when the test masked both PICs after boot. Blocking
stdin now uses `pause` between polls, so input can advance with both PICs
masked. This can keep one core busy while waiting for input. The USB gate
exercises both paths with actual QEMU key events and file-only serial output.
It also queues an AUX byte while the PICs are masked. The poll drains that
byte through the mouse decoder so it cannot block later keyboard data.

For a cold LIVE USB boot on the GL531GU, the screen shows the last PS/2
initialization stage, the controller configuration byte (`CCB`) and last
keyboard reply. `FF` is the diagnostic value for an unavailable sample. The
readback verifies keyboard clock and translation before scanning starts.
The PIC masks and local APIC mode show configuration at boot. The status
row shows hexadecimal counters for delivered PIT ticks (`PIT`), IRQ1 entries
(`IRQ1`), accepted scan codes (`SCAN`), polled scan codes (`POLL`), translated
characters (`CHAR`) and keyboard reads (`READ`). `ST` shows i8042 port `0x64`.

On the laptop, wait at the shell, type `version` with the built-in keyboard
and press Enter. If input still fails, capture the boot lines and the status
row before and after a keypress. A changing `READ` with a flat `PIT` confirms
that polling continues without PIT delivery. `SCAN` and `CHAR` show whether
bytes reach the decoder and become shell input. The measured interrupt route
and the physical keypress result still require this laptop test.

Use the LIVE USB hardware-test artifact only after both Production workflows
succeed for the same commit, and verify its `SHA256SUMS` before writing the USB.
