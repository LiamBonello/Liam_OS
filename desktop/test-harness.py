#!/usr/bin/env python3
"""Unit-test host harness behavior without starting QEMU or touching devices."""
from pathlib import Path
import hashlib
import importlib.util
import json
import io
from unittest.mock import patch
import tempfile
import unittest

spec = importlib.util.spec_from_file_location("check_vm", Path(__file__).with_name("check-vm.py"))
vm = importlib.util.module_from_spec(spec)
spec.loader.exec_module(vm)


class HostHarnessTests(unittest.TestCase):
    def test_digest_detects_changes(self):
        with tempfile.TemporaryDirectory() as path:
            file = Path(path) / "disk.img"
            file.write_bytes(b"untouched")
            initial = vm.digest(file)
            self.assertEqual(initial, hashlib.sha256(b"untouched").hexdigest())
            file.write_bytes(b"changed")
            self.assertNotEqual(initial, vm.digest(file))

    def test_wait_times_out(self):
        with self.assertRaisesRegex(RuntimeError, "test deadline"):
            vm.wait_until(lambda: False, 0, "test deadline")

    def test_wait_accepts_actual_value(self):
        self.assertEqual(vm.wait_until(lambda: "actual result", 2, "deadline"), "actual result")

    def test_capture_screen_is_diagnostic_not_a_release_gate(self):
        with patch.object(vm, "qmp_command", side_effect=RuntimeError("test screen error")):
            vm.capture_screen(Path("/tmp/example-qmp.sock"), Path("/tmp/screen.ppm"))
        with patch.object(vm, "qmp_command") as command:
            vm.capture_screen(Path("/tmp/example-qmp.sock"), Path("/tmp/screen.ppm"))
            command.assert_called_once_with(Path("/tmp/example-qmp.sock"), "screendump",
                                            {"filename": "/tmp/screen.ppm"})

    def test_qmp_handshake_command_and_event(self):
        class Stream:
            def __init__(self):
                self.incoming = io.BytesIO(
                    b'{"QMP":{"version":{},"capabilities":[]}}\n'
                    b'{"return":{}}\n{"event":"DEVICE_TRAY_MOVED"}\n{"return":{}}\n'
                )
                self.outgoing = []
            def __enter__(self):
                return self
            def __exit__(self, *_):
                pass
            def readline(self):
                return self.incoming.readline()
            def write(self, data):
                self.outgoing.append(json.loads(data))
            def flush(self):
                pass

        stream = Stream()
        with patch.object(vm.socket, "socket") as socket_factory:
            peer = socket_factory.return_value.__enter__.return_value
            peer.makefile.return_value = stream
            vm.qmp_command(Path("/tmp/example-qmp.sock"), "send-key",
                           {"keys": [{"type": "qcode", "data": "f8"}]})
            peer.connect.assert_called_once_with("/tmp/example-qmp.sock")
        self.assertEqual(stream.outgoing, [
            {"execute": "qmp_capabilities", "arguments": {}},
            {"execute": "send-key", "arguments": {"keys": [{"type": "qcode", "data": "f8"}]}},
        ])


if __name__ == "__main__":
    unittest.main()
