#!/usr/bin/env sh
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CORE="$ROOT/core"
LOG="${TMPDIR:-/tmp}/liam_os_x86_64_smoke.log"
DISK="${TMPDIR:-/tmp}/liam_os_x86_64_smoke_disk.img"

cd "$CORE"
make clean
make x86_64-iso

rm -f "$LOG" "$DISK"
truncate -s 64M "$DISK"
export DISK

printf '%s\n' 'Running x86_64 QEMU smoke test...'
printf 'Smoke log: %s\n' "$LOG"

set +e
timeout 220s sh -c '
  {
    sleep 4
    printf "version\n"
    sleep 1
    printf "pid\n"
    sleep 1
    printf "ps\n"
    sleep 1
    printf "exec /bin/datatest\n"
    sleep 2
    printf "wait\n"
    sleep 2
    printf "exec /bin/windowd\n"
    sleep 3
    printf "wait\n"
    sleep 2
    printf "deskcheck\n"
    sleep 10
    printf "exec /bin/storaged\n"
    sleep 6
    printf "wait\n"
    sleep 4
    printf "exec /bin/terminal\n"
    sleep 7
    printf "/bin/terminal\n"
    sleep 7
    printf "wait\n"
    sleep 5
    printf "exec /bin/file-manager\n"
    sleep 7
    printf "/bin/file-manager\n"
    sleep 7
    printf "wait\n"
    sleep 5
    printf "exec /bin/settings\n"
    sleep 6
    printf "wait\n"
    sleep 5
    printf "exec /bin/system-monitor\n"
    sleep 6
    printf "wait\n"
    sleep 5
    printf "exec /bin/text-editor\n"
    sleep 6
    printf "wait\n"
    sleep 5
    printf "exec /bin/sessiond\n"
    sleep 8
  } | qemu-system-x86_64 \
    -display none \
    -monitor none \
    -serial stdio \
    -boot d \
    -cdrom build/x86_64/liam_os_x86_64.iso \
    -device qemu-xhci,id=xhci \
    -device usb-kbd,bus=xhci.0 \
    -device usb-mouse,bus=xhci.0 \
    -netdev user,id=net0 \
    -device e1000,netdev=net0 \
    -device ich9-ahci,id=ahci \
    -drive if=none,id=liamdisk,file="$DISK",format=raw \
    -device ide-hd,drive=liamdisk,bus=ahci.0
' >"$LOG" 2>&1
status=$?
set -e

if [ "$status" -ne 0 ] && [ "$status" -ne 124 ]; then
  cat "$LOG"
  exit "$status"
fi

require_marker() {
  marker="$1"
  if ! grep -F "$marker" "$LOG" >/dev/null 2>&1; then
    printf 'Missing x86_64 smoke marker: %s\n' "$marker"
    printf '%s\n' '--- serial log ---'
    cat "$LOG"
    exit 1
  fi
}

require_marker "Liam_OS x86_64 shell online"
require_marker "boot-pipeline: GRUB ready"
require_marker "boot-pipeline: Kernel ready"
require_marker "boot-pipeline: init ready"
require_marker "Framebuffer found: 1"
require_marker "Framebuffer width: 1024"
require_marker "Framebuffer height: 768"
require_marker "Framebuffer bpp: 32"
require_marker "Framebuffer type: 1"
require_marker "Framebuffer RGB format ok: 1"
require_marker "Framebuffer virtual address: 0xFFFF900000000000"
require_marker "Framebuffer huge pages: 2"
require_marker "Framebuffer mapping ready: 1"
require_marker "Framebuffer surface ready: 1"
require_marker "Framebuffer smoke ok: 1"
require_marker "Desktop scheduler ticks ready: 1"
require_marker "Desktop input ready: 1"
require_marker "Desktop input events ready: 1"
require_marker "Desktop input event capacity: 64"
require_marker "Input registry initialized: 1"
require_marker "Keyboard device registered: 1"
require_marker "Mouse device registered: 1"
require_marker "Cursor initialized: 1"
require_marker "Cursor bounds set: 1"
require_marker "Mouse packet decoder ready: 1"
require_marker "Desktop input stack ready: 1"
require_marker "Desktop storage readonly VFS ready: 1"
require_marker "Desktop session storage ready: 1"
require_marker "Desktop persistent storage ready: 1"
require_marker "x86_64 PCI bus discovery online"
require_marker "PCI config I/O ready: 1"
require_marker "PCI devices found: "
require_marker "PCI storage controllers: "
require_marker "PCI AHCI controllers: 1"
require_marker "PCI NVMe controllers: "
require_marker "x86_64 network foundation online"
require_marker "Network PCI ready: 1"
require_marker "Network controllers: "
require_marker "Network ethernet controllers: "
require_marker "Network e1000 controllers: 1"
require_marker "Network controller found: 1"
require_marker "Network ethernet found: 1"
require_marker "Network e1000 ready: 1"
require_marker "Network BAR0 raw: 0x"
require_marker "Network BAR1 raw: 0x"
require_marker "Network e1000 PCI command: 0x"
require_marker "Network e1000 PCI status: 0x"
require_marker "Network e1000 BAR0 base: 0x"
require_marker "Network e1000 BAR0 memory: 1"
require_marker "Network e1000 BAR0 IO: 0"
require_marker "Network e1000 BAR0 64-bit: 0"
require_marker "Network e1000 BAR0 prefetchable: 0"
require_marker "Network MMIO BAR ready: 1"
require_marker "Network e1000 memory space enabled: 1"
require_marker "Network e1000 bus master enabled: 1"
require_marker "Network e1000 interrupt line: "
require_marker "Network e1000 interrupt pin: "
require_marker "Network e1000 PCI transport ready: 1"
require_marker "Network MAC register read ready: 0"
require_marker "Network link register read ready: 0"
require_marker "Network driver foundation ready: 1"
require_marker "x86_64 USB HID foundation online"
require_marker "USB HID PCI ready: 1"
require_marker "USB HID controllers: "
require_marker "USB HID xHCI controllers: 1"
require_marker "USB HID controller found: 1"
require_marker "USB HID xHCI ready: 1"
require_marker "USB HID boot keyboard path ready: 1"
require_marker "USB HID boot mouse path ready: 1"
require_marker "USB HID driver foundation ready: 1"
require_marker "x86_64 storage hardware inventory online"
require_marker "Storage hardware initialized: 1"
require_marker "Storage PCI ready: 1"
require_marker "Storage AHCI controllers: 1"
require_marker "Storage AHCI controller found: 1"
require_marker "Storage AHCI BAR5 raw: 0x"
require_marker "Storage AHCI MMIO base: 0x"
require_marker "Storage AHCI MMIO virtual: 0x"
require_marker "Storage AHCI MMIO BAR ready: 1"
require_marker "Storage AHCI MMIO mapped: 1"
require_marker "x86_64 AHCI probe online"
require_marker "AHCI initialized: 1"
require_marker "AHCI controller found: 1"
require_marker "AHCI BAR ready: 1"
require_marker "AHCI MMIO mapped: 1"
require_marker "AHCI HBA probe safe: 1"
require_marker "AHCI HBA registers read: 1"
require_marker "AHCI ports implemented: "
require_marker "AHCI command slots: "
require_marker "AHCI ports scanned: "
require_marker "AHCI device ports: 0x"
require_marker "AHCI SATA device ports: 0x"
require_marker "AHCI ATAPI device ports: 0x"
require_marker "AHCI first device port: "
require_marker "AHCI first device signature: 0x"
require_marker "AHCI first device status: 0x"
require_marker "AHCI command buffers allocated: "
require_marker "AHCI command list page: 0x"
require_marker "AHCI received FIS page: 0x"
require_marker "AHCI command table page: 0x"
require_marker "AHCI DMA buffer page: 0x"
require_marker "AHCI command port programmed: "
require_marker "AHCI command list bound: "
require_marker "AHCI received FIS bound: "
require_marker "AHCI command engine stopped: "
require_marker "AHCI command engine started: "
require_marker "AHCI command engine ready: "
require_marker "AHCI read slot ready: 1"
require_marker "AHCI read command prepared: 1"
require_marker "AHCI read command issued: 1"
require_marker "AHCI read command completed: 1"
require_marker "AHCI read sector ready: 1"
require_marker "AHCI read sector zeroed: 1"
require_marker "AHCI read error: 0"
require_marker "AHCI write smoke LBA: 8"
require_marker "AHCI write slot ready: 1"
require_marker "AHCI write command prepared: 1"
require_marker "AHCI write command issued: 1"
require_marker "AHCI write command completed: 1"
require_marker "AHCI write sector ready: 1"
require_marker "AHCI write error: 0"
require_marker "AHCI write readback ready: 1"
require_marker "AHCI write pattern ok: 1"
require_marker "AHCI driver ready: 1"
require_marker "Storage block driver ready: 1"
require_marker "Storage persistent ready: 1"
require_marker "x86_64 block layer online"
require_marker "Block devices registered: 1"
require_marker "Block boot device id: 0"
require_marker "Block sector size: 512"
require_marker "Block read requests: 2"
require_marker "Block read sectors: 2"
require_marker "Block read ok: 1"
require_marker "Block write supported: 1"
require_marker "Block write requests: 0"
require_marker "Block write sectors: 0"
require_marker "Block write ok: 0"
require_marker "Block write unsupported: 0"
require_marker "Block cache entries: 4"
require_marker "Block cache valid entries: 1"
require_marker "Block cache dirty entries: 0"
require_marker "Block cache read hits: 1"
require_marker "Block cache read misses: 1"
require_marker "Block cache write updates: 0"
require_marker "Block cache dirty tracking: 1"
require_marker "Block driver ready: 1"
require_marker "x86_64 LiamFS foundation online"
require_marker "LiamFS initialized: 1"
require_marker "LiamFS block ready: 1"
require_marker "LiamFS formatted: 1"
require_marker "LiamFS mounted: 1"
require_marker "LiamFS superblock valid: 1"
require_marker "LiamFS version: 1"
require_marker "LiamFS block size: 512"
require_marker "LiamFS inode count: 16"
require_marker "LiamFS root inode ready: 1"
require_marker "LiamFS directory create ok: 1"
require_marker "LiamFS directory list ok: 1"
require_marker "LiamFS file create ok: 1"
require_marker "LiamFS file write ok: 1"
require_marker "LiamFS file read ok: 1"
require_marker "LiamFS file delete ok: 1"
require_marker "LiamFS smoke ok: 1"
require_marker "x86_64 PS/2 mouse service"
require_marker "PS2 mouse initialized: 1"
require_marker "PS2 mouse controller ready: 1"
require_marker "PS2 mouse IRQ12 unmasked: 1"
require_marker "PS2 mouse packet size: 3"
require_marker "PS2 mouse driver ready: 1"
require_marker "PS2 mouse device detected: "
require_marker "Desktop graphics ready: 1"
require_marker "Desktop window service ready: 1"
require_marker "Desktop services smoke ok: 1"
require_marker "Liam_OS Core x86_64 0.8.69-dev"
require_marker "pid: 1"
require_marker "PID STATE MODE NAME"
require_marker "init: service pid "
require_marker "/bin/windowd-service"
require_marker "created 2 user-created 1 user-exited 0 user-reaped 0"
require_marker "selfcheck: writable data segment ok"
require_marker "wait: pid "
require_marker "wait: exit 0"
require_marker "kernel-sched "
require_marker "user-sched "
require_marker "kernel-cursor "
require_marker "user-cursor "
require_marker "Liam_OS window service"
require_marker "storage-session 1"
require_marker "window-service-ready 1"
require_marker "window-present ok"
require_marker "Liam_OS desktop readiness check"
require_marker "Liam_OS timer service"
require_marker "sleep-ticks ok"
require_marker "Liam_OS input service"
require_marker "keyboard-ready 1"
require_marker "capacity 128"
require_marker "event-capacity 64"
require_marker "event-oldest 0"
require_marker "event-latest 0"
require_marker "Liam_OS input event service"
require_marker "events read 0"
require_marker "Liam_OS storage service"
require_marker "session storage ok"
require_marker "storage-write ok"
require_marker "storage-mkdir ok"
require_marker "storage-create ok"
require_marker "ramfs userland ok"
require_marker "storage-read ok"
require_marker "storage-delete ok"
require_marker "storage-ramfs ok"
require_marker "storage-persistent ok"
require_marker "storage-persistent-home-mkdir ok"
require_marker "storage-persistent-config-create ok"
require_marker "storage-persistent-nonempty-dir ok"
require_marker "desktop.theme=system"
require_marker "storage-persistent-config-read ok"
require_marker "storage-persistent-config-delete ok"
require_marker "storage-persistent-vfs ok"
require_marker "Liam_OS Terminal"
require_marker "terminal: ready"
require_marker "Liam_OS File Manager"
require_marker "file-manager: ready"
require_marker "Liam_OS Settings"
require_marker "settings: ready"
require_marker "Liam_OS System Monitor"
require_marker "system-monitor: ready"
require_marker "Liam_OS Text Editor"
require_marker "text-editor: ready"
require_marker "exec /bin/sessiond"
require_marker "Liam_OS desktop session"
require_marker "boot-pipeline: sessiond ready"
require_marker "sessiond: starting desktop compositor/window service"
require_marker "sessiond: desktop compositor/window service started"
require_marker "sessiond: system window presented"
require_marker "boot-pipeline: desktop ready"
require_marker "sessiond: ready"

printf '%s\n' 'x86_64 smoke test passed'
printf 'x86_64 smoke log: %s\n' "$LOG"