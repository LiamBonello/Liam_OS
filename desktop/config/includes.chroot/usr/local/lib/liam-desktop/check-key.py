"""CI-only: confirm injected keyboard events actually reach Linux evdev."""
import glob
import os
from pathlib import Path
import selectors
import struct
import time

event = struct.Struct("llHHi")  # Linux input_event on amd64
selector = selectors.DefaultSelector()
devices = []
try:
    for sysdev in sorted(glob.glob("/sys/class/input/event*")):
        name = (Path(sysdev) / "device/name").read_text().strip()
        if "keyboard" not in name.lower():
            continue
        path = "/dev/input/" + Path(sysdev).name
        fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK)
        devices.append((fd, name))
        selector.register(fd, selectors.EVENT_READ, name)
    if not devices or not any("usb" in name.lower() for _, name in devices):
        raise SystemExit("VM USB keyboard not enumerated")
    print("LIAM_DESKTOP_INPUT_READY", flush=True)
    deadline = time.monotonic() + 60
    while time.monotonic() < deadline:
        for key, _ in selector.select(max(0, deadline - time.monotonic())):
            try:
                payload = os.read(key.fd, event.size * 32)
            except BlockingIOError:
                continue
            for _, _, kind, code, value in event.iter_unpack(payload):
                if (kind, code, value) == (1, 66, 1):  # EV_KEY, KEY_F8, press
                    print(f"LIAM_DESKTOP_KEY_OK: {key.data}", flush=True)
                    raise SystemExit(0)
    raise SystemExit("No actual keyboard press reached evdev")
finally:
    selector.close()
    for fd, _ in devices:
        os.close(fd)
