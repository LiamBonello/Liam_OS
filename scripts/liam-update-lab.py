#!/usr/bin/env python3
"""Experimental host-only signed kernel release and A/B transaction reference.

Never accesses a block device or the native bootloader. The lab directory, its
parent and the locally provisioned public key must be trusted by the operator.
Transport, actual boot health, key rotation and privileged storage are not here.
"""
import argparse
import contextlib
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import tempfile
import time

MAX_PAYLOAD = 32 * 1024 * 1024
MAX_METADATA = 4096
MAX_SEQUENCE = (1 << 63) - 1
MAX_VALIDITY = 30 * 24 * 60 * 60
CHUNK = 64 * 1024
PAYLOAD = "kernel.elf"
ED25519_SPKI = bytes.fromhex("302a300506032b6570032100")
COMMON = {"schema", "product", "channel", "architecture", "kind", "source_commit", "size", "sha256"}
SIGNED = COMMON | {"sequence", "issued_at", "expires_at"}
STATE_KEYS = {"schema", "active", "pending", "highest_sequence", "last_result"}
RECORD_KEYS = {"slot", "sequence", "size", "sha256"}


class UpdateError(Exception):
    pass


def require(condition, message):
    if not condition:
        raise UpdateError(message)


def integer(value, low, high):
    return type(value) is int and low <= value <= high


def canonical(value):
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")


def parse_json(raw):
    def pairs(items):
        result = {}
        for name, value in items:
            require(name not in result, "duplicate JSON key")
            result[name] = value
        return result
    try:
        value = json.loads(raw.decode("ascii"), object_pairs_hook=pairs)
        require(isinstance(value, dict) and canonical(value) == raw, "noncanonical metadata")
        return value
    except (ValueError, UnicodeError, RecursionError) as error:
        raise UpdateError("invalid metadata") from error


@contextlib.contextmanager
def regular(path):
    # O_NONBLOCK prevents waiting on a hostile FIFO; fstat rejects every
    # non-regular file, including devices. Never resolve a final symlink.
    require(stat.S_ISREG(path.lstat().st_mode), "input must be a regular file")
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, "rb") as stream:
        info = os.fstat(stream.fileno())
        require(stat.S_ISREG(info.st_mode), "input must be a regular file")
        yield stream


def read_bounded(path, limit):
    with regular(path) as stream:
        data = stream.read(limit + 1)
    require(0 < len(data) <= limit, "invalid file length")
    return data


def digest_payload(path, destination=None, limit=MAX_PAYLOAD):
    digest = hashlib.sha256()
    count = 0
    with regular(path) as stream:
        for chunk in iter(lambda: stream.read(CHUNK), b""):
            count += len(chunk)
            require(count <= limit, "payload exceeds size limit")
            digest.update(chunk)
            if destination is not None:
                destination.write(chunk)
    require(count > 0, "empty payload")
    return count, digest.hexdigest()


def validate_manifest(value, signed):
    require(set(value) == (SIGNED if signed else COMMON), "unexpected manifest fields")
    require(type(value["schema"]) is int and value["schema"] == 1, "unsupported schema")
    require((value["product"], value["channel"], value["architecture"], value["kind"]) ==
            ("Liam_OS", "experimental", "x86_64", "kernel-elf"), "wrong product, channel, architecture or kind")
    require(isinstance(value["source_commit"], str) and re.fullmatch(r"[0-9a-f]{40}", value["source_commit"]), "invalid source commit")
    require(integer(value["size"], 1, MAX_PAYLOAD), "invalid payload size")
    require(isinstance(value["sha256"], str) and re.fullmatch(r"[0-9a-f]{64}", value["sha256"]), "invalid payload digest")
    if signed:
        require(integer(value["sequence"], 1, MAX_SEQUENCE), "invalid release sequence")
        require(integer(value["issued_at"], 1, MAX_SEQUENCE) and integer(value["expires_at"], 1, MAX_SEQUENCE), "invalid validity")
        require(0 < value["expires_at"] - value["issued_at"] <= MAX_VALIDITY, "invalid validity window")
    return value


def freshness(manifest):
    now = int(time.time())
    require(manifest["issued_at"] <= now < manifest["expires_at"], "release is not yet valid or has expired")


def run_openssl(*args):
    result = subprocess.run(["openssl", *map(str, args)], check=False,
                            stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE, timeout=15)
    require(result.returncode == 0, "OpenSSL operation failed (key or signature invalid)")
    return result.stdout


def ed25519_public(raw):
    require(len(raw) == len(ED25519_SPKI) + 32 and raw.startswith(ED25519_SPKI), "expected Ed25519 public key in DER format")
    return raw


def verify_signature(public_der, manifest, signature):
    ed25519_public(public_der)
    require(len(signature) == 64, "invalid Ed25519 signature length")
    # Verify a private snapshot of the exact bytes that will be parsed; no
    # parse-before-verify, shell interpolation or second read of source files.
    with tempfile.TemporaryDirectory(prefix="liam-verify-") as temp:
        directory = Path(temp)
        (directory / "pub.der").write_bytes(public_der)
        (directory / "manifest").write_bytes(manifest)
        (directory / "sig").write_bytes(signature)
        run_openssl("pkeyutl", "-verify", "-pubin", "-keyform", "DER", "-inkey", directory / "pub.der",
                    "-rawin", "-in", directory / "manifest", "-sigfile", directory / "sig")


def fsync_dir(directory):
    fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def atomic_write(path, writer):
    # Never open an existing target for writing. Atomic replacement doesn't
    # follow a symlink or change the contents of a linked external file.
    fd, name = tempfile.mkstemp(prefix=".incoming-", dir=path.parent)
    try:
        with os.fdopen(fd, "wb") as stream:
            writer(stream)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(name, path)
        fsync_dir(path.parent)
    finally:
        if os.path.exists(name):
            os.unlink(name)


def write_bytes(path, data):
    atomic_write(path, lambda stream: stream.write(data))


def copy_verified(source, target, manifest):
    def writer(stream):
        size, digest = digest_payload(source, stream, manifest["size"])
        require((size, digest) == (manifest["size"], manifest["sha256"]), "payload length or digest mismatch")
    atomic_write(target, writer)


def assert_private_directory(path):
    info = path.lstat()
    require(stat.S_ISDIR(info.st_mode) and info.st_uid == os.geteuid() and stat.S_IMODE(info.st_mode) == 0o700,
            "expected a private, owned 0700 lab directory (not a symlink)")


def candidate(source, commit, output):
    size, digest = digest_payload(source)
    manifest = validate_manifest({"schema": 1, "product": "Liam_OS", "channel": "experimental", "architecture": "x86_64",
                                  "kind": "kernel-elf", "source_commit": commit, "size": size, "sha256": digest}, False)
    output.mkdir(mode=0o700)  # refuses existing output so stale signatures cannot survive
    copy_verified(source, output / PAYLOAD, manifest)
    write_bytes(output / "candidate.json", canonical(manifest))
    fsync_dir(output.parent)
    return manifest


def sign_candidate(source, output, private_key, sequence, validity_days):
    require(integer(sequence, 1, MAX_SEQUENCE), "invalid sequence")
    require(integer(validity_days, 1, 30), "invalid number of validity days")
    manifest = validate_manifest(parse_json(read_bounded(source / "candidate.json", MAX_METADATA)), False)
    now = int(time.time())
    manifest.update(sequence=sequence, issued_at=now, expires_at=now + validity_days * 86400)
    validate_manifest(manifest, True)
    raw = canonical(manifest)
    # The signing host and its key path are trusted. Never copy a private key
    # into the release bundle or a temporary file. Restrict its permissions.
    key_info = private_key.lstat()
    require(stat.S_ISREG(key_info.st_mode) and key_info.st_uid == os.geteuid() and
            not (key_info.st_mode & 0o077), "signing key must be an owned private regular file")
    with tempfile.TemporaryDirectory(prefix="liam-sign-") as temp:
        directory = Path(temp)
        public = ed25519_public(run_openssl("pkey", "-in", private_key, "-pubout", "-outform", "DER"))
        write_bytes(directory / "manifest", raw)
        signature = run_openssl("pkeyutl", "-sign", "-inkey", private_key, "-rawin", "-in", directory / "manifest")
        verify_signature(public, raw, signature)
    output.mkdir(mode=0o700)
    copy_verified(source / PAYLOAD, output / PAYLOAD, manifest)
    write_bytes(output / "manifest.json", raw)
    write_bytes(output / "manifest.sig", signature)
    fsync_dir(output.parent)
    return manifest


def record(slot, sequence, size, digest):
    return {"slot": slot, "sequence": sequence, "size": size, "sha256": digest}


def validate_record(value):
    require(isinstance(value, dict) and set(value) == RECORD_KEYS, "invalid slot record")
    require(value["slot"] in ("A", "B") and integer(value["sequence"], 0, MAX_SEQUENCE), "invalid slot or sequence")
    require(integer(value["size"], 1, MAX_PAYLOAD) and isinstance(value["sha256"], str) and re.fullmatch(r"[0-9a-f]{64}", value["sha256"]), "invalid slot digest or size")


def validate_state(state):
    require(set(state) == STATE_KEYS and type(state["schema"]) is int and state["schema"] == 1, "invalid lab state schema")
    validate_record(state["active"])
    require(integer(state["highest_sequence"], state["active"]["sequence"], MAX_SEQUENCE), "invalid anti-rollback state")
    require(state["last_result"] in ("initialized", "staged", "trial", "confirmed", "rolled_back", "rejected"), "invalid status")
    if state["pending"] is not None:
        pending = state["pending"]
        require(isinstance(pending, dict) and set(pending) == {"record", "attempted"} and type(pending["attempted"]) is bool, "invalid pending boot")
        validate_record(pending["record"])
        require(pending["record"]["slot"] != state["active"]["slot"] and state["active"]["sequence"] < pending["record"]["sequence"] == state["highest_sequence"], "invalid pending sequence or slot")
    return state


def initialize(lab, initial_kernel, public_path, initial_sequence):
    require(integer(initial_sequence, 0, MAX_SEQUENCE), "invalid factory sequence")
    key = ed25519_public(read_bounded(public_path, MAX_METADATA))
    size, digest = digest_payload(initial_kernel)
    lab.mkdir(mode=0o700)
    write_bytes(lab / "trusted-public.der", key)
    write_bytes(lab / "lock", b"liam-update-lab-v1\n")
    active = record("A", initial_sequence, size, digest)
    copy_verified(initial_kernel, lab / "slot-A.elf", active)
    state = {"schema": 1, "active": active, "pending": None, "highest_sequence": initial_sequence, "last_result": "initialized"}
    save_state(lab, state)
    fsync_dir(lab.parent)
    return state


def save_state(lab, state):
    write_bytes(lab / "state.json", canonical(validate_state(state)))


@contextlib.contextmanager
def locked(lab):
    assert_private_directory(lab)
    with regular(lab / "lock") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        require(lock.read(64) == b"liam-update-lab-v1\n", "not an initialized lab")
        yield validate_state(parse_json(read_bounded(lab / "state.json", MAX_METADATA)))


def slot_path(lab, value):
    return lab / ("slot-" + value["slot"] + ".elf")


def validate_slot(lab, value):
    require(digest_payload(slot_path(lab, value), limit=value["size"]) == (value["size"], value["sha256"]), "slot payload damaged")


def stage(lab, bundle):
    with locked(lab) as state:
        require(state["pending"] is None, "trial already pending")
        validate_slot(lab, state["active"])
        public = read_bounded(lab / "trusted-public.der", MAX_METADATA)
        raw = read_bounded(bundle / "manifest.json", MAX_METADATA)
        signature = read_bounded(bundle / "manifest.sig", 64)
        verify_signature(public, raw, signature)
        manifest = validate_manifest(parse_json(raw), True)
        freshness(manifest)
        require(manifest["sequence"] > state["highest_sequence"], "release sequence replay or rollback")
        target = "B" if state["active"]["slot"] == "A" else "A"
        new = record(target, manifest["sequence"], manifest["size"], manifest["sha256"])
        copy_verified(bundle / PAYLOAD, slot_path(lab, new), new)
        validate_slot(lab, new)
        # Payload reaches durable storage before committing pending boot state.
        state.update(pending={"record": new, "attempted": False}, highest_sequence=new["sequence"], last_result="staged")
        save_state(lab, state)
        return state


def select_boot(lab):
    with locked(lab) as state:
        validate_slot(lab, state["active"])
        pending = state["pending"]
        if pending is None:
            return state["active"]
        if not pending["attempted"]:
            try:
                validate_slot(lab, pending["record"])
            except (UpdateError, OSError):
                state.update(pending=None, last_result="rejected")
            else:
                # Consume the one trial *before* handing the slot to the bootloader.
                pending["attempted"] = True
                state["last_result"] = "trial"
                save_state(lab, state)
                return pending["record"]
        else:
            state.update(pending=None, last_result="rolled_back")
        save_state(lab, state)
        return state["active"]


def confirm(lab, slot, sequence, digest):
    with locked(lab) as state:
        pending = state["pending"]
        require(pending is not None and pending["attempted"], "no attempted trial boot")
        new = pending["record"]
        require((slot, sequence, digest) == (new["slot"], new["sequence"], new["sha256"]), "health report does not identify pending slot")
        validate_slot(lab, state["active"])
        validate_slot(lab, new)
        state.update(active=new, pending=None, last_result="confirmed")
        save_state(lab, state)
        return state


def status(lab):
    with locked(lab) as state:
        return state


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    p = commands.add_parser("candidate", help="make unsigned kernel candidate, not an update")
    p.add_argument("kernel", type=Path)
    p.add_argument("commit")
    p.add_argument("output", type=Path)
    p = commands.add_parser("sign", help="offline signing using operator-owned Ed25519 key")
    p.add_argument("candidate", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("--private-key", type=Path, required=True)
    p.add_argument("--sequence", type=int, required=True)
    p.add_argument("--validity-days", type=int, default=7)
    p = commands.add_parser("init", help="create new disposable host lab, no disk installation")
    p.add_argument("lab", type=Path)
    p.add_argument("kernel", type=Path)
    p.add_argument("public_key_der", type=Path)
    p.add_argument("--initial-sequence", type=int, required=True)
    p = commands.add_parser("stage")
    p.add_argument("lab", type=Path)
    p.add_argument("bundle", type=Path)
    for name in ("boot-select", "status"):
        commands.add_parser(name).add_argument("lab", type=Path)
    p = commands.add_parser("confirm", help="simulate a health report, not real boot proof")
    p.add_argument("lab", type=Path)
    p.add_argument("slot", choices=("A", "B"))
    p.add_argument("sequence", type=int)
    p.add_argument("sha256")
    args = parser.parse_args()
    try:
        if args.command == "candidate":
            result = candidate(args.kernel, args.commit, args.output)
        elif args.command == "sign":
            result = sign_candidate(args.candidate, args.output, args.private_key, args.sequence, args.validity_days)
        elif args.command == "init":
            result = initialize(args.lab, args.kernel, args.public_key_der, args.initial_sequence)
        elif args.command == "stage":
            result = stage(args.lab, args.bundle)
        elif args.command == "boot-select":
            result = select_boot(args.lab)
        elif args.command == "confirm":
            result = confirm(args.lab, args.slot, args.sequence, args.sha256)
        else:
            result = status(args.lab)
        print(json.dumps(result, indent=2, sort_keys=True))
    except (UpdateError, OSError, subprocess.SubprocessError) as error:
        print(f"Update lab refused operation: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
