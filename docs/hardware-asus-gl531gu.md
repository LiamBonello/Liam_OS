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
