#!/usr/bin/env python3
"""Boot the exact hybrid ISO in an isolated Secure Boot UEFI VM.

Only ordinary files created in a fresh temporary directory are ever attached as
writable disks. The source ISO is attached as a read-only xHCI USB device.
"""
from pathlib import Path
import argparse
import hashlib
import json
import os
import shutil
import socket
import stat
import sys
import subprocess
import tempfile
import time


def digest(path: Path) -> str:
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def wait_until(predicate, seconds: int, failure: str):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        value = predicate()
        if value:
            return value
        time.sleep(1)
    raise RuntimeError(failure)


def qmp_command(path: Path, command: str, arguments=None):
    """Use a fresh private QMP connection and ignore asynchronous events."""
    with socket.socket(socket.AF_UNIX) as sock:
        sock.settimeout(10)
        sock.connect(str(path))
        with sock.makefile("rwb") as stream:
            def receive():
                line = stream.readline()
                if not line:
                    raise RuntimeError("QMP closed its connection")
                return json.loads(line)

            if "QMP" not in receive():
                raise RuntimeError("Invalid QMP handshake")
            for name, args in (("qmp_capabilities", {}), (command, arguments or {})):
                stream.write((json.dumps({"execute": name, "arguments": args}) + "\n").encode())
                stream.flush()
                while True:
                    message = receive()
                    if "error" in message:
                        raise RuntimeError(f"QMP {name}: {message['error']}")
                    if "return" in message:
                        result = message["return"]
                        break
            return result


def capture_screen(monitor: Path, destination: Path):
    """Preserve the visible firmware/GRUB/desktop state without altering it."""
    try:
        qmp_command(monitor, "screendump", {"filename": str(destination)})
    except (OSError, RuntimeError, ValueError) as error:
        print(f"VM screenshot unavailable: {error}", file=sys.stderr)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("--report-dir", required=True, type=Path)
    args = parser.parse_args()
    iso = args.iso.resolve(strict=True)
    if args.iso.is_symlink() or not stat.S_ISREG(iso.stat().st_mode):
        raise SystemExit("ISO must be a regular, non-symlink file")
    report = args.report_dir.resolve()
    report.mkdir(parents=True, exist_ok=True)
    serial = report / "vm-serial.log"
    qemu_log = report / "vm-qemu.log"
    code = Path("/usr/share/OVMF/OVMF_CODE_4M.secboot.fd")
    vars_template = Path("/usr/share/OVMF/OVMF_VARS_4M.ms.fd")
    if not code.is_file() or not vars_template.is_file():
        raise SystemExit("Install OVMF with matched Secure Boot code and Microsoft-enrolled VARS")
    with tempfile.TemporaryDirectory(prefix="liam-desktop-test-") as directory:
        work = Path(directory)
        sata, nvme = work / "sata.img", work / "nvme.img"
        # Filesystem and swap signatures make the untouched-disk test meaningful.
        for path in (sata, nvme):
            with path.open("xb") as disk:
                # Allocate real zeros so the swap signature is not written into a
                # sparse host file. The guest still sees a disposable block device.
                path.chmod(0o600)
                chunk = b"\0" * (1024 * 1024)
                for _ in range(128):
                    disk.write(chunk)
        subprocess.run(["mkfs.ext4", "-F", "-q", "-L", "LIAM_SENTINEL", str(sata)], check=True)
        subprocess.run(["mkswap", "-L", "LIAM_SWAP", str(nvme)], check=True)
        before = {path.name: digest(path) for path in (sata, nvme)}
        variables = work / "OVMF_VARS.fd"
        shutil.copyfile(vars_template, variables)
        monitor = work / "monitor.sock"
        iso_before = digest(iso)
        # Commas in QEMU option values are separators; reject unusual paths.
        if any("," in str(path) for path in (iso, report, work)):
            raise SystemExit("QEMU paths containing commas are unsupported")
        accel = "kvm" if os.access("/dev/kvm", os.R_OK | os.W_OK) else "tcg"
        command = [
            "qemu-system-x86_64", "-machine", f"q35,smm=on,accel={accel}",
            "-cpu", "host" if accel == "kvm" else "max",
            "-m", "4096", "-smp", "2",
            "-global", "driver=cfi.pflash01,property=secure,value=on",
            "-drive", f"if=pflash,format=raw,readonly=on,file={code}",
            "-drive", f"if=pflash,format=raw,file={variables}",
            "-smbios", "type=1,product=Liam Desktop CI",
            "-device", "qemu-xhci,id=xhci",
            "-drive", f"if=none,id=live,format=raw,readonly=on,file={iso}",
            "-device", "usb-storage,bus=xhci.0,drive=live,bootindex=1",
            "-device", "usb-kbd,bus=xhci.0",
            "-device", "usb-tablet,bus=xhci.0",
            "-drive", f"if=none,id=sata,format=raw,file={sata}",
            "-device", "ich9-ahci,id=ahci",
            "-device", "ide-hd,drive=sata,bus=ahci.0",
            "-drive", f"if=none,id=nvme,format=raw,file={nvme}",
            "-device", "nvme,drive=nvme,serial=LIAMVM",
            "-netdev", "user,id=net,restrict=on",
            "-device", "e1000e,netdev=net",
            "-vga", "virtio", "-display", "none",
            "-serial", f"file:{serial}",
            "-qmp", f"unix:{monitor},server=on,wait=off",
            "-no-reboot", "-monitor", "none",
        ]
        serial.write_text("")
        try:
            with qemu_log.open("wb") as log:
                process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT)
                started = time.monotonic()
                screenshots = iter((15, 60, 180))
                next_screen = next(screenshots, None)
                try:
                    def marker(token):
                        nonlocal next_screen
                        elapsed = time.monotonic() - started
                        if next_screen is not None and elapsed >= next_screen:
                            capture_screen(monitor, report / f"vm-screen-{next_screen:03d}s.ppm")
                            next_screen = next(screenshots, None)
                        output = serial.read_text(errors="replace")
                        if process.poll() is not None:
                            raise RuntimeError(f"QEMU exited early ({process.returncode})")
                        if "LIAM_DESKTOP_SMOKE_FAILED" in output:
                            raise RuntimeError("Guest reported a failed smoke test")
                        return token in output

                    wait_until(lambda: marker("LIAM_DESKTOP_INPUT_READY"), 900, "Guest did not reach desktop/input readiness")
                    qmp_command(monitor, "send-key", {"keys": [{"type": "qcode", "data": "f8"}]})
                    wait_until(lambda: marker("LIAM_DESKTOP_SMOKE_OK"), 90, "No successful guest smoke marker")
                    capture_screen(monitor, report / "vm-screen-desktop.ppm")
                    # Give background desktop services time to trigger accidental disk writes.
                    time.sleep(10)
                    qmp_command(monitor, "quit")
                    process.wait(timeout=30)
                except Exception:
                    if process.poll() is None:
                        capture_screen(monitor, report / "vm-screen-failure.ppm")
                    print("Last VM serial output:", file=sys.stderr)
                    print(serial.read_text(errors="replace")[-12000:], file=sys.stderr)
                    raise
                finally:
                    if process.poll() is None:
                        process.terminate()
                        try:
                            process.wait(timeout=15)
                        except subprocess.TimeoutExpired:
                            process.kill()
                            process.wait()
        finally:
            after = {path.name: digest(path) for path in (sata, nvme)}
            if before != after:
                raise RuntimeError("Live boot changed an attached writable sentinel disk")
            if digest(iso) != iso_before:
                raise RuntimeError("Source ISO changed")
        if process.returncode:
            raise RuntimeError(f"Nonzero QEMU exit: {process.returncode}")
        evidence = {
            "iso_sha256": iso_before,
            "secure_boot": "guest verified enabled",
            "desktop": "Plasma process and Firefox headless render verified",
            "keyboard": "USB enumeration and evdev F8 event verified",
            "network": "isolated virtual Ethernet DHCP verified",
            "unchanged_sentinel_sha256": before,
            "limitations": "Live VM only; no installed-system, physical hardware or game certification",
        }
        (report / "VM-RESULT.json").write_text(json.dumps(evidence, indent=2) + "\n")
        print(json.dumps(evidence, indent=2))


if __name__ == "__main__":
    main()
