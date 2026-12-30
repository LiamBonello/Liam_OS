#!/usr/bin/env python3
"""Exercise the actual freestanding kernel parser against the host lab protocol."""
import ctypes as C
import hashlib
import importlib.util
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
ARCH = ROOT / "core/kernel/arch/x86_64"
SPEC = importlib.util.spec_from_file_location("update_lab", ROOT / "scripts/liam-update-lab.py")
lab = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(lab)


class Manifest(C.Structure):
    _fields_ = [(name, C.c_uint64) for name in ("sequence", "issued_at", "expires_at", "size")] + [
        ("sha256", C.c_ubyte * 32), ("source_commit", C.c_ubyte * 20)]


class Hash(C.Structure):
    _fields_ = [("h", C.c_uint32 * 8), ("length", C.c_uint64),
                ("tail", C.c_ubyte * 64), ("finished", C.c_uint32)]


class NativeUpdateTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.work.cleanup)
        library = Path(cls.work.name) / "manifest.so"
        subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra", "-Werror",
                        "-ffreestanding", "-fno-builtin", "-shared", "-fPIC",
                        str(ARCH / "update_manifest.c"), "-o", str(library)], check=True)
        cls.lib = C.CDLL(str(library))
        cls.parse = cls.lib.x86_64_update_parse_manifest
        cls.parse.argtypes = [C.c_char_p, C.c_uint64, C.POINTER(Manifest)]
        cls.fresh = cls.lib.x86_64_update_freshness
        cls.fresh.argtypes = [C.POINTER(Manifest), C.c_uint64, C.c_uint64]
        cls.matches = cls.lib.x86_64_update_payload_matches
        cls.matches.argtypes = [C.POINTER(Manifest), C.c_char_p, C.c_uint64]
        cls.hash_init = cls.lib.x86_64_update_hash_init
        cls.hash_init.argtypes = [C.POINTER(Hash)]
        cls.hash_init.restype = None
        cls.hash_append = cls.lib.x86_64_update_hash_append
        cls.hash_append.argtypes = [C.POINTER(Hash), C.c_char_p, C.c_uint64]
        cls.hash_finish = cls.lib.x86_64_update_hash_finish
        cls.hash_finish.argtypes = [C.POINTER(Hash), C.POINTER(C.c_ubyte)]
        for function in (cls.hash_append, cls.hash_finish):
            function.restype = C.c_uint32
        for function in (cls.parse, cls.fresh, cls.matches, cls.lib.x86_64_update_selftest):
            function.restype = C.c_uint32

    def metadata(self, payload=b"abc", **changes):
        value = {"schema": 1, "product": "Liam_OS", "architecture": "x86_64",
                 "channel": "experimental", "kind": "kernel-elf",
                 "source_commit": "0123456789abcdef" * 2 + "01234567",
                 "sequence": 2, "issued_at": 100, "expires_at": 200,
                 "size": len(payload), "sha256": hashlib.sha256(payload).hexdigest()}
        value.update(changes)
        return lab.canonical(value)

    def decode(self, raw):
        m = Manifest()
        self.assertEqual(self.parse(raw, len(raw), C.byref(m)), 1)
        return m

    def test_boot_selftest(self):
        self.assertEqual(self.lib.x86_64_update_selftest(), 1)

    def test_host_protocol_and_digest_boundaries(self):
        for size in (1, 3, 55, 56, 57, 63, 64, 65, 119, 120, 127, 128, 129, 4096, 65537, lab.MAX_PAYLOAD):
            with self.subTest(size=size):
                payload = (bytes(range(256)) * ((size + 255)//256))[:size]
                raw = self.metadata(payload)
                lab.validate_manifest(lab.parse_json(raw), signed=True)
                m = self.decode(raw)
                self.assertEqual(m.size, size)
                self.assertEqual(bytes(m.sha256), hashlib.sha256(payload).digest())
                self.assertEqual(bytes(m.source_commit).hex(), "0123456789abcdef"*2+"01234567")
                self.assertEqual(self.matches(C.byref(m), payload, size), 1)
                self.assertEqual(self.matches(C.byref(m), payload, size-1), 0)
                bad = payload[:-1] + bytes([payload[-1] ^ 1])
                self.assertEqual(self.matches(C.byref(m), bad, size), 0)

    def test_incremental_hash(self):
        for size in (1, 55, 56, 63, 64, 65, 119, 120, 127, 128, 129, 511, 512, 513, 8193):
            payload = (bytes(range(256)) * ((size + 255)//256))[:size]
            for chunk_size in (1, 7, 63, 64, 65, 127, 512, 1024):
                with self.subTest(size=size, chunk=chunk_size):
                    h = Hash()
                    digest = (C.c_ubyte * 32)()
                    self.hash_init(C.byref(h))
                    for offset in range(0, size, chunk_size):
                        chunk = payload[offset:offset+chunk_size]
                        self.assertEqual(self.hash_append(C.byref(h), chunk, len(chunk)), 1)
                        self.assertEqual(self.hash_append(C.byref(h), None, 0), 1)
                    self.assertEqual(self.hash_finish(C.byref(h), digest), 1)
                    self.assertEqual(bytes(digest), hashlib.sha256(payload).digest())
                    self.assertEqual(self.hash_finish(C.byref(h), digest), 0)
                    self.assertEqual(self.hash_append(C.byref(h), b"x", 1), 0)
        h = Hash()
        self.hash_init(C.byref(h))
        self.assertEqual(self.hash_append(C.byref(h), b"x", lab.MAX_PAYLOAD+1), 0)
        self.assertEqual(self.hash_append(C.byref(h), None, 1), 0)
        self.assertEqual(h.length, 0)
        self.assertEqual(self.hash_finish(C.byref(h), (C.c_ubyte*32)()), 0)

    def test_freshness_and_limits(self):
        m = self.decode(self.metadata(sequence=lab.MAX_SEQUENCE,
                                      issued_at=lab.MAX_SEQUENCE-lab.MAX_VALIDITY,
                                      expires_at=lab.MAX_SEQUENCE))
        self.assertEqual(self.fresh(C.byref(m), m.issued_at, m.sequence-1), 1)
        self.assertEqual(self.fresh(C.byref(m), m.issued_at-1, 0), 0)
        self.assertEqual(self.fresh(C.byref(m), m.expires_at, 0), 0)
        self.assertEqual(self.fresh(C.byref(m), m.issued_at, m.sequence), 0)
        self.assertEqual(self.fresh(None, m.issued_at, 0), 0)
        self.assertEqual(self.matches(C.byref(m), None, m.size), 0)

    def test_reject_invalid_and_noncanonical(self):
        valid = self.metadata()
        invalid = [b"", valid + b"\n", valid[:-1], b" " + valid, valid.replace(b':2,', b':02,'),
                   valid.replace(b':2,', b':2.0,'), valid.replace(b'"schema":1', b'"schema":1,"schema":1'),
                   valid.replace(b'"schema":1', b'"schema": 1'), b"x" * (lab.MAX_METADATA + 1)]
        for changes in ({"schema": 2}, {"sequence": 0}, {"sequence": lab.MAX_SEQUENCE+1},
                        {"sequence": True}, {"issued_at": 0}, {"expires_at": 100},
                        {"expires_at": 101+lab.MAX_VALIDITY}, {"size": 0},
                        {"size": lab.MAX_PAYLOAD+1}, {"sha256": "A"*64}, {"sha256": "a"*63},
                        {"source_commit": "z"*40}, {"architecture": "i386"}, {"product": "other"},
                        {"channel": "stable"}, {"kind": "script"}, {"extra": 1}):
            invalid.append(self.metadata(**changes))
        # Exercise every truncated prefix, including partial numeric/hex fields.
        invalid.extend(valid[:i] for i in range(len(valid)))
        for raw in invalid:
            m = Manifest()
            m.sequence = 42
            self.assertEqual(self.parse(raw, len(raw), C.byref(m)), 0, repr(raw[:100]))
            self.assertEqual(m.sequence, 42, "failed parsing modified output")
        self.assertEqual(self.parse(None, len(valid), C.byref(Manifest())), 0)
        self.assertEqual(self.parse(valid, len(valid), None), 0)


if __name__ == "__main__":
    unittest.main()
