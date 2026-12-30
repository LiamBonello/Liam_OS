#!/usr/bin/env python3
"""Host-only checks of the build inputs. These are not ISO/boot tests."""
from pathlib import Path
import ast
import re
import subprocess

root = Path(__file__).resolve().parent
config = root / "config"
packages = (config / "package-lists/desktop.list.chroot").read_text().splitlines()
packages = [line.strip() for line in packages if line.strip() and not line.startswith("#")]
assert len(set(packages)) == len(packages), "Duplicate desktop packages"
assert all(re.fullmatch(r"[a-z0-9][a-z0-9+.-]*", pkg) for pkg in packages)
required = {
    "live-task-kde", "linux-image-amd64", "calamares-settings-debian",
    "firefox-esr", "flatpak", "plasma-discover", "network-manager",
    "mesa-vulkan-drivers", "firmware-iwlwifi", "firmware-realtek",
    "bluez", "pipewire-audio", "unattended-upgrades",
}
assert required <= set(packages), f"Missing packages: {required - set(packages)}"
assert "openssh-server" not in packages, "Never enable a remote login on the live image"
for path in root.rglob("*"):
    if not path.is_file():
        continue
    if path.suffix == ".py":
        ast.parse(path.read_text())
    elif path.suffix == ".sh" or path.name.endswith(".hook.chroot") or path.name == "liam-hardware-check":
        subprocess.run(["bash", "-n", str(path)], check=True)
        assert path.stat().st_mode & 0o111, f"Executable bit missing: {path}"
build = (root / "build.sh").read_text()
assert "--apt-secure true" in build and "--uefi-secure-boot enable" in build
assert "nopersistence noresume systemd.gpt_auto=0" in build
grub = (root / "configure-grub.py").read_text()
assert "set timeout=10" in grub and "set timeout_style=menu" in grub
assert "console=ttyS0,115200n8 console=tty0 systemd.mask=serial-getty@ttyS0.service" in build
assert "--debian-installer none" in build  # interactive desktop installer, not an unattended boot-menu installer
unit = (config / "includes.chroot/etc/systemd/system/liam-desktop-smoke.service").read_text()
assert "ConditionKernelCommandLine=boot=live" in unit
assert "ExecCondition=/usr/bin/grep -qx 'Liam Desktop CI'" in unit
assert (root / "support/root/etc/xdg/kded_device_automounterrc").read_text().find("AutomountEnabled=false") >= 0
print(f"PASS: {len(packages)} distinct packages, shell/Python syntax and build safety configuration")
