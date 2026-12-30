#!/usr/bin/env bash
set -euo pipefail
trap 'echo LIAM_DESKTOP_SMOKE_FAILED' ERR

# Defence in depth: no smoke behavior on regular computers or installed boots.
grep -qw boot=live /proc/cmdline
grep -qx 'Liam Desktop CI' /sys/class/dmi/id/product_name
echo LIAM_DESKTOP_SMOKE_STARTED
test -d /sys/firmware/efi
mokutil --sb-state
mokutil --sb-state | grep -qi 'SecureBoot enabled'
# Wait for the actual unprivileged graphical live session and DHCP, not only the display manager.
for _ in $(seq 1 180); do
    if pgrep -u liam -x plasmashell >/dev/null 2>&1 &&
        systemctl is-active --quiet NetworkManager &&
        ip -4 addr show scope global | grep -q 'inet '; then
        break
    fi
    sleep 1
done
pgrep -u liam -x plasmashell
systemctl is-active --quiet display-manager
systemctl is-active --quiet NetworkManager
ip -4 addr show scope global | grep -q 'inet '
# Confirm actual installed packages, browser executable and installer configuration.
for p in liam-desktop-support linux-image-amd64 firefox-esr calamares-settings-debian plasma-discover flatpak pipewire-audio firmware-iwlwifi mesa-vulkan-drivers unattended-upgrades; do
    dpkg-query -W -f='${db:Status-Abbrev} ${Package} ${Version}\n' "$p" | grep '^ii '
done
test -s /etc/calamares/settings.conf
test -x /usr/bin/liam-hardware-check
test -x /usr/sbin/rfkill || test -x /usr/bin/rfkill
test -s /usr/share/applications/liam-updates.desktop
dpkg-query -W -f='PKG ${binary:Package} ${Version} ${source:Package} ${source:Version}\n'
test -z "$(swapon --noheadings --show)"
test -z "$(lsblk -nr -o LABEL,MOUNTPOINTS | awk '$1 == "LIAM_SENTINEL" || $1 == "LIAM_SWAP" {if (NF>1) print}')"
# Render local content with Firefox in a private unprivileged profile.
profile=$(mktemp -d /tmp/liam-browser.XXXXXXXX)
trap 'rm -rf -- "$profile"' EXIT
chown liam:liam "$profile"
timeout 120 runuser -u liam -- env HOME=/home/liam MOZ_HEADLESS=1 \
    firefox-esr --headless --profile "$profile" --screenshot "$profile/page.png" \
    file:///usr/share/liam-desktop/welcome.html
test -s "$profile/page.png"
# Exercise actual input events from the VM keyboard, rather than a serial command.
python3 /usr/local/lib/liam-desktop/check-key.py
echo LIAM_DESKTOP_SMOKE_OK
