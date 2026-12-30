#!/usr/bin/env python3
"""Exercise the actual C fixture transaction and independent disk verifier."""
import ctypes as C
import importlib.util
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
ARCH = ROOT / "core/kernel/arch/x86_64"
spec = importlib.util.spec_from_file_location("fixture", ROOT / "scripts/vm-update-fixture.py")
fixture = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fixture)
IO = C.CFUNCTYPE(C.c_uint32, C.c_void_p, C.c_uint64, C.c_void_p)
FLUSH = C.CFUNCTYPE(C.c_uint32, C.c_void_p)


class Backend(C.Structure):
    _fields_ = [("context", C.c_void_p), ("sector_count", C.c_uint64),
                ("read", IO), ("write", IO), ("flush", FLUSH)]


class FixtureTests(unittest.TestCase):
    def test_exact_native_fixture(self):
        with tempfile.TemporaryDirectory() as work:
            library = Path(work) / "fixture.so"
            subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-Wall",
                            "-Wextra", "-Werror", "-shared", "-fPIC",
                            *(str(ARCH / f"{name}.c") for name in
                              ("update_store", "update_journal", "update_manifest", "gpt")),
                            "-o", str(library)], check=True)
            test = C.CDLL(str(library)).x86_64_update_store_fixture_test
            test.argtypes = [C.POINTER(Backend)]
            test.restype = C.c_uint32
            path = Path(work) / "vm.img"
            fixture.create(path)
            allowed = {0, 1, 2048, 2048 + 65536}
            with path.open("r+b", buffering=0) as disk:
                writes = []

                @IO
                def read(_, lba, buf):
                    if lba not in allowed:
                        return 0
                    disk.seek((fixture.BASE + lba) * fixture.SECTOR)
                    C.memmove(buf, disk.read(fixture.SECTOR), fixture.SECTOR)
                    return 1

                @IO
                def write(_, lba, buf):
                    if lba not in allowed:
                        return 0
                    writes.append(lba)
                    disk.seek((fixture.BASE + lba) * fixture.SECTOR)
                    return int(disk.write(C.string_at(buf, fixture.SECTOR)) == fixture.SECTOR)

                @FLUSH
                def flush(_):
                    os.fsync(disk.fileno())
                    return 1

                backend = Backend(None, 2048 + 2 * 65536, read, write, flush)
                # Refuse nonblank target, before any writes.
                disk.seek(fixture.SLOT_B * fixture.SECTOR)
                disk.write(b"X")
                self.assertEqual(test(C.byref(backend)), 0)
                self.assertEqual(writes, [])
                disk.seek(fixture.SLOT_B * fixture.SECTOR)
                disk.write(b"\0")
                self.assertEqual(test(C.byref(backend)), 1)
                before = writes.copy()
                self.assertEqual(test(C.byref(backend)), 0)
                self.assertEqual(writes, before)
                disk.seek(8 * fixture.SECTOR)
                disk.write(bytes((i ^ 0xA7) & 255 for i in range(fixture.SECTOR)))
                os.fsync(disk.fileno())
            fixture.verify(path, False)
            # Corrupt an untouched sector and require independent rejection.
            with path.open("r+b") as disk:
                disk.seek(200 * fixture.SECTOR)
                disk.write(b"X")
            with self.assertRaises(ValueError):
                fixture.verify(path, False)


if __name__ == "__main__":
    unittest.main()
