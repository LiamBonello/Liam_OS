#!/usr/bin/env python3
"""Host integration tests: real Ed25519 signatures; only disposable files."""
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import time
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("update_lab", ROOT / "scripts/liam-update-lab.py")
update = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(update)


def openssl(*args):
    return subprocess.check_output(["openssl", *map(str, args)], stderr=subprocess.PIPE)


class UpdateLabTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.keydir = tempfile.TemporaryDirectory()
        cls.keys = Path(cls.keydir.name)
        for name in ("trusted", "untrusted"):
            openssl("genpkey", "-algorithm", "ED25519", "-out", cls.keys / (name + ".pem"))
            (cls.keys / (name + ".pem")).chmod(0o600)
            openssl("pkey", "-in", cls.keys / (name + ".pem"), "-pubout", "-outform", "DER", "-out", cls.keys / (name + ".der"))

    @classmethod
    def tearDownClass(cls):
        cls.keydir.cleanup()

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.old = self.root / "factory.elf"
        self.old.write_bytes(b"factory-kernel\x00" * 1024)
        self.new = self.root / "new.elf"
        self.new.write_bytes(b"new-kernel\x00" * 10000)
        self.lab = self.root / "lab"
        self.candidate = self.root / "candidate"
        update.initialize(self.lab, self.old, self.keys / "trusted.der", 10)
        update.candidate(self.new, "a" * 40, self.candidate)
        self.user_data = self.root / "user-data"
        self.user_data.write_bytes(b"user projects and files remain intact")
        self.original = self.snapshot()

    def bundle(self, sequence=11, key="trusted", name="bundle"):
        result = self.root / name
        update.sign_candidate(self.candidate, result, self.keys / (key + ".pem"), sequence, 7)
        return result

    def snapshot(self):
        return (self.lab / "state.json").read_bytes(), (self.lab / "slot-A.elf").read_bytes(), self.user_data.read_bytes()

    def assert_rejected(self, bundle):
        with self.assertRaises((update.UpdateError, OSError)):
            update.stage(self.lab, bundle)
        self.assertEqual(self.original, self.snapshot())
        self.assertFalse((self.lab / "slot-B.elf").exists())

    def resign(self, bundle, raw):
        (bundle / "manifest.json").write_bytes(raw)
        (bundle / "manifest.sig").write_bytes(openssl("pkeyutl", "-sign", "-inkey", self.keys / "trusted.pem", "-rawin", "-in", bundle / "manifest.json"))

    def test_confirm_then_next_release_reuses_only_inactive_slot(self):
        bundle = self.bundle()
        staged = update.stage(self.lab, bundle)
        self.assertEqual(staged["active"]["slot"], "A")
        self.assertEqual(staged["pending"]["record"]["slot"], "B")
        self.assertEqual((self.lab / "slot-A.elf").read_bytes(), self.old.read_bytes())
        self.assertEqual(self.user_data.read_bytes(), self.original[2])
        trial = update.select_boot(self.lab)
        with self.assertRaises(update.UpdateError):
            update.confirm(self.lab, "A", trial["sequence"], trial["sha256"])
        with self.assertRaises(update.UpdateError):
            update.confirm(self.lab, "B", trial["sequence"], "0" * 64)
        state = update.confirm(self.lab, trial["slot"], trial["sequence"], trial["sha256"])
        self.assertEqual(state["active"], trial)
        self.assertEqual(update.select_boot(self.lab), trial)
        next_bundle = self.bundle(12, name="next")
        state = update.stage(self.lab, next_bundle)
        self.assertEqual(state["pending"]["record"]["slot"], "A")
        self.assertEqual((self.lab / "slot-B.elf").read_bytes(), self.new.read_bytes())
        self.assertEqual(self.user_data.read_bytes(), self.original[2])

    def test_unconfirmed_trial_rolls_back_and_cannot_replay(self):
        bundle = self.bundle()
        update.stage(self.lab, bundle)
        self.assertEqual(update.select_boot(self.lab)["slot"], "B")
        self.assertEqual(update.select_boot(self.lab)["slot"], "A")
        state = update.status(self.lab)
        self.assertIsNone(state["pending"])
        self.assertEqual(state["last_result"], "rolled_back")
        self.assertEqual(state["highest_sequence"], 11)
        with self.assertRaises(update.UpdateError):
            update.stage(self.lab, bundle)
        with self.assertRaises(update.UpdateError):
            update.confirm(self.lab, "B", 11, "0" * 64)
        self.assertEqual(update.select_boot(self.lab)["slot"], "A")
        self.assertEqual(self.original[1:], self.snapshot()[1:])

    def test_pending_trial_prevents_stage_and_confirm_before_boot(self):
        state = update.stage(self.lab, self.bundle())
        trial = state["pending"]["record"]
        with self.assertRaises(update.UpdateError):
            update.confirm(self.lab, "B", trial["sequence"], trial["sha256"])
        with self.assertRaises(update.UpdateError):
            update.stage(self.lab, self.bundle(12, name="next"))
        self.assertEqual(update.status(self.lab), state)

    def test_unknown_signing_key(self):
        self.assert_rejected(self.bundle(key="untrusted"))

    def test_unsigned_candidate_is_not_installable(self):
        self.assert_rejected(self.candidate)

    def test_modified_manifest(self):
        bundle = self.bundle()
        raw = (bundle / "manifest.json").read_bytes()
        (bundle / "manifest.json").write_bytes(raw.replace(b'"sequence":11', b'"sequence":12'))
        self.assert_rejected(bundle)

    def test_bad_signature(self):
        bundle = self.bundle()
        (bundle / "manifest.sig").write_bytes(b"\x00" * 64)
        self.assert_rejected(bundle)

    def test_modified_payload(self):
        bundle = self.bundle()
        data = (bundle / "kernel.elf").read_bytes()
        (bundle / "kernel.elf").write_bytes(b"!" + data[1:])
        self.assert_rejected(bundle)

    def test_truncated_payload(self):
        bundle = self.bundle()
        (bundle / "kernel.elf").write_bytes(b"truncated")
        self.assert_rejected(bundle)

    def test_oversized_payload(self):
        bundle = self.bundle()
        with (bundle / "kernel.elf").open("ab") as stream:
            stream.write(b"extra")
        self.assert_rejected(bundle)

    def test_old_release(self):
        self.assert_rejected(self.bundle(9))

    def test_same_release(self):
        self.assert_rejected(self.bundle(10))

    def test_expired_release_even_if_correctly_signed(self):
        bundle = self.bundle()
        manifest = json.loads((bundle / "manifest.json").read_text())
        manifest.update(issued_at=int(time.time()) - 100, expires_at=int(time.time()) - 1)
        self.resign(bundle, update.canonical(manifest))
        self.assert_rejected(bundle)

    def test_future_release_even_if_correctly_signed(self):
        bundle = self.bundle()
        manifest = json.loads((bundle / "manifest.json").read_text())
        manifest.update(issued_at=int(time.time()) + 100, expires_at=int(time.time()) + 200)
        self.resign(bundle, update.canonical(manifest))
        self.assert_rejected(bundle)

    def test_wrong_channel_arch_schema_and_unbounded_size(self):
        for index, replacement in enumerate(({"channel": "stable"}, {"architecture": "arm64"}, {"schema": True}, {"size": update.MAX_PAYLOAD + 1}, {"path": "../../other"}, {"sequence": True})):
            with self.subTest(replacement=replacement):
                bundle = self.bundle(name=f"bundle-{index}")
                manifest = json.loads((bundle / "manifest.json").read_text())
                manifest.update(replacement)
                self.resign(bundle, update.canonical(manifest))
                self.assert_rejected(bundle)

    def test_duplicate_json_keys(self):
        bundle = self.bundle()
        raw = (bundle / "manifest.json").read_bytes()
        self.resign(bundle, raw.replace(b'"sequence":11', b'"sequence":11,"sequence":12'))
        self.assert_rejected(bundle)

    def test_symlink_payload_and_fifo_rejected(self):
        bundle = self.bundle()
        payload = bundle / "kernel.elf"
        payload.unlink()
        payload.symlink_to(self.new)
        self.assert_rejected(bundle)
        payload.unlink()
        import os
        os.mkfifo(payload)
        self.assert_rejected(bundle)

    def test_symlink_lab_refused(self):
        other = self.root / "alias"
        other.symlink_to(self.lab, target_is_directory=True)
        with self.assertRaises(update.UpdateError):
            update.status(other)

    def test_corrupt_pending_payload_falls_back(self):
        update.stage(self.lab, self.bundle())
        (self.lab / "slot-B.elf").write_bytes(b"bad")
        self.assertEqual(update.select_boot(self.lab)["slot"], "A")
        self.assertEqual(update.status(self.lab)["last_result"], "rejected")
        self.assertEqual(self.original[1:], self.snapshot()[1:])

    def test_active_damage_is_fail_closed(self):
        (self.lab / "slot-A.elf").write_bytes(b"bad")
        with self.assertRaises(update.UpdateError):
            update.stage(self.lab, self.bundle())
        with self.assertRaises(update.UpdateError):
            update.select_boot(self.lab)
        self.assertEqual(update.status(self.lab)["highest_sequence"], 10)

    def test_interruption_after_payload_but_before_state_commit(self):
        bundle = self.bundle()
        with patch.object(update, "save_state", side_effect=OSError("injected interruption")):
            with self.assertRaises(OSError):
                update.stage(self.lab, bundle)
        self.assertEqual(self.original, self.snapshot())
        self.assertTrue((self.lab / "slot-B.elf").exists())
        self.assertEqual(update.select_boot(self.lab)["slot"], "A")
        update.stage(self.lab, bundle)
        self.assertEqual(update.select_boot(self.lab)["slot"], "B")

    def test_interruption_before_health_commit_rolls_back(self):
        update.stage(self.lab, self.bundle())
        trial = update.select_boot(self.lab)
        with patch.object(update, "save_state", side_effect=OSError("injected interruption")):
            with self.assertRaises(OSError):
                update.confirm(self.lab, "B", trial["sequence"], trial["sha256"])
        self.assertEqual(update.select_boot(self.lab)["slot"], "A")
        self.assertEqual(update.status(self.lab)["highest_sequence"], 11)

    def test_existing_lab_and_candidate_cannot_be_overwritten(self):
        with self.assertRaises(FileExistsError):
            update.initialize(self.lab, self.new, self.keys / "untrusted.der", 0)
        with self.assertRaises(FileExistsError):
            update.candidate(self.old, "b" * 40, self.candidate)
        self.assertEqual(self.original, self.snapshot())

    def test_malformed_state_fails_closed(self):
        state = json.loads((self.lab / "state.json").read_text())
        state["active"]["slot"] = "../../outside"
        (self.lab / "state.json").write_bytes(update.canonical(state))
        with self.assertRaises(update.UpdateError):
            update.select_boot(self.lab)

    def test_cli_returns_nonzero_on_rejection(self):
        result = subprocess.run(["python3", str(ROOT / "scripts/liam-update-lab.py"), "stage", str(self.lab), str(self.candidate)], capture_output=True)
        self.assertEqual(result.returncode, 1)
        self.assertIn(b"refused", result.stderr)
        self.assertEqual(self.original, self.snapshot())


if __name__ == "__main__":
    unittest.main(verbosity=2)
