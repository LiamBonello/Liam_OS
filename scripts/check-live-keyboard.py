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


def send_version(connection, stream, deadline):
    # Serial is output-only. Each QMP command presses and releases a PS/2 key.
    for key in ["v", "e", "r", "s", "i", "o", "n", "ret"]:
        if time.monotonic() >= deadline:
            raise RuntimeError("keyboard injection deadline exceeded")
        execute(connection, stream, "send-key", {
            "keys": [{"type": "qcode", "data": key}],
            "hold-time": 50,
        })
        time.sleep(0.15)


def mask_legacy_irqs(connection, stream):
    for port in (0x21, 0xA1):
        execute(connection, stream, "human-monitor-command", {
            "command-line": f"o/b {port:#x} 0xff",
        })
        if read_io_byte(connection, stream, port) != 0xff:
            raise RuntimeError(f"failed to mask PIC port {port:#x}")


def read_io_byte(connection, stream, port):
    reply = execute(connection, stream, "human-monitor-command", {
        "command-line": f"i/b {port:#x}",
    }).strip()
    prefix = f"portb[0x{port:04x}] = "
    if not reply.startswith(prefix):
        raise RuntimeError(f"could not read I/O port {port:#x}: {reply!r}")
    return int(reply[len(prefix):], 16)


def queue_aux_byte(connection, stream):
    # D3 puts an AUX byte in the i8042 output buffer. 0x30 would type 'b'
    # if sent to the keyboard decoder. Its mouse packet sync bit is clear.
    execute(connection, stream, "stop")
    try:
        for command in ("o/b 0x64 0xd3", "o/b 0x60 0x30"):
            execute(connection, stream, "human-monitor-command", {"command-line": command})
        if (read_io_byte(connection, stream, 0x64) & 0x21) != 0x21:
            raise RuntimeError("could not queue AUX output while the VM was stopped")
    finally:
        execute(connection, stream, "cont")


def check_keyboard(qmp_path, log_path, timeout=60):
    deadline = time.monotonic() + timeout
    with connect_qmp(qmp_path, deadline) as connection:
        with connection.makefile("rb") as stream:
            if "QMP" not in receive(stream):
                raise RuntimeError("missing QMP greeting")
            execute(connection, stream, "qmp_capabilities")
            offset = wait_for_log(log_path, b"boot-pipeline: init ready", deadline)
            send_version(connection, stream, deadline)
            offset = wait_for_log(log_path, b"Liam_OS Core x86_64 ", deadline, offset)
            print("PASS: live USB PS/2 keyboard delivered version command to shell", flush=True)

            # Reproduce unavailable IRQ1 and PIT IRQ0 after the shell is ready.
            # Read the masks back, then let stdin settle before sending a key.
            mask_legacy_irqs(connection, stream)
            time.sleep(0.25)
            queue_aux_byte(connection, stream)
            time.sleep(0.25)
            if (read_io_byte(connection, stream, 0x64) & 0x21) == 0x21:
                raise RuntimeError("unserviced AUX byte blocks the i8042 output buffer")
            send_version(connection, stream, deadline)
            wait_for_log(log_path, b"x86_64 keyboard polled scancode received", deadline, offset)
            wait_for_log(log_path, b"Liam_OS Core x86_64 ", deadline, offset)
    print("PASS: live USB PS/2 keyboard delivered version with legacy IRQs masked")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: check-live-keyboard.py QMP_SOCKET SERIAL_LOG")
    try:
        check_keyboard(Path(sys.argv[1]), Path(sys.argv[2]))
    except (OSError, RuntimeError, ValueError) as error:
        sys.exit(f"FAIL: live USB keyboard: {error}")
