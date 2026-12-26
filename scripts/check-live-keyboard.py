#!/usr/bin/env python3
"""Inject PS/2 keyboard events into the exact raw live USB VM, not serial input."""
import json
from pathlib import Path
import socket
import sys
import time


def wait_for_log(path, marker, deadline, offset=0):
    while time.monotonic() < deadline:
        try:
            contents = path.read_bytes()
        except FileNotFoundError:
            contents = b""
        if marker in contents[offset:]:
            return len(contents)
        time.sleep(0.1)
    raise RuntimeError(f"serial log never showed {marker!r}")


def connect_qmp(path, deadline):
    while time.monotonic() < deadline:
        connection = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        connection.settimeout(min(5.0, max(0.1, deadline - time.monotonic())))
        try:
            connection.connect(str(path))
            return connection
        except (FileNotFoundError, ConnectionRefusedError):
            connection.close()
            time.sleep(0.1)
    raise RuntimeError("QMP socket not available")


def receive(stream):
    line = stream.readline()
    if not line:
        raise RuntimeError("QMP disconnected")
    return json.loads(line)


def execute(connection, stream, command, arguments=None):
    request = {"execute": command}
    if arguments is not None:
        request["arguments"] = arguments
    connection.sendall(json.dumps(request).encode() + b"\n")
    while True:
        response = receive(stream)
        if "error" in response:
            raise RuntimeError(f"QMP {command} failed: {response['error']}")
        if "return" in response:
            return response["return"]
        if "event" not in response:
            raise RuntimeError(f"unexpected QMP response: {response}")


def check_keyboard(qmp_path, log_path, timeout=60):
    deadline = time.monotonic() + timeout
    with connect_qmp(qmp_path, deadline) as connection:
        with connection.makefile("rb") as stream:
            if "QMP" not in receive(stream):
                raise RuntimeError("missing QMP greeting")
            execute(connection, stream, "qmp_capabilities")
            offset = wait_for_log(log_path, b"boot-pipeline: init ready", deadline)
            # No serial input is connected in this VM; each QMP command presses
            # and releases one key on the default PC PS/2 keyboard.
            for key in ["v", "e", "r", "s", "i", "o", "n", "ret"]:
                if time.monotonic() >= deadline:
                    raise RuntimeError("keyboard injection deadline exceeded")
                execute(connection, stream, "send-key", {
                    "keys": [{"type": "qcode", "data": key}],
                    "hold-time": 50,
                })
                time.sleep(0.15)
            # Detect the command's actual response, not an echo or boot marker.
            wait_for_log(log_path, b"Liam_OS Core x86_64 ", deadline, offset)
    print("PASS: live USB PS/2 keyboard delivered version command to shell")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: check-live-keyboard.py QMP_SOCKET SERIAL_LOG")
    try:
        check_keyboard(Path(sys.argv[1]), Path(sys.argv[2]))
    except (OSError, RuntimeError, ValueError) as error:
        sys.exit(f"FAIL: live USB keyboard: {error}")
