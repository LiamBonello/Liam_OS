# Native laptop qualification

First requested physical target: ASUS ROG Strix G531GU (DMI reported
ROG Strix G531GU_G531GU). A retired Linux-based diagnostic build enumerated:

| Hardware | Observed inventory | Native qualification |
| --- | --- | --- |
| CPU | Intel Core i7-9750H, 6 cores / 12 threads | Pending native real-hardware tests |
| RAM | ~15 GiB available to the system | Pending |
| Internal graphics | Intel UHD 630 (8086:3e9b) | Framebuffer and native acceleration tests pending |
| Discrete graphics | NVIDIA GTX 1660 Ti Mobile (10de:2191) | Driver and hybrid GPU tests pending |
| Network | Intel Wireless-AC 9560; Realtek PCIe GbE | Native networking pending |
| Storage | Kingston A1000 238.5 GiB NVMe; 931.5 GiB SATA | Native read-only detection pending real-hardware validation |
| Input | AT keyboard, ASUS N-key USB device, ELAN1405 I2C touchpad | Native built-in keyboard regression, HID, hotkeys and touchpad pending |

The inventory does not imply native driver compatibility. The earlier native
physical session reached the shell but keyboard input was not usable; retest the
native PS/2 fix before any installation. The Linux diagnostic session's working
OpenGL and Vulkan are not native graphics-driver results.

The owner chose the Kingston 256 GB NVMe as the eventual installation target and
asked to preserve the 1 TB SATA drive. Both showed BitLocker partitions: do not
assume either is empty or erase it. Before any destructive action, re-identify
the physical drive by model, serial and capacity, obtain explicit confirmation
and back up all necessary data/recovery keys. Use live/test-only images and
read-only diagnostics until native installed boot, recovery, storage writes,
updates and real hardware qualification are complete.

Test in order: UEFI boot and keyboard (built-in and external); framebuffer and
touchpad; CPU/RAM; read-only disk identification; Ethernet/Wi-Fi and audio;
power management; accelerated graphics; disposable VM install/update/rollback;
then dedicated hardware installation with recovery. No claim of support for
every peripheral, GPU, Windows application or game is made.


## First native live retest

Only use the live hardware-test artifact of the exact successful Production
workflow, on a dedicated spare test machine or with valuable disks disconnected.
Do not flash the installed VM image. Record whether the default UEFI shell
appears, whether the built-in keyboard can type `version` and Enter, and whether
the compatibility display menu starts if the default display does not.
A successful live shell is a hardware bring-up milestone, not approval to erase
the NVMe or an assertion that Windows/Linux applications work.
