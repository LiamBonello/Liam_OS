#!/usr/bin/env python3
"""Create and independently verify disposable guest-disk transaction fixtures.
Never use a real device: create uses exclusive regular-file creation.
"""
import hashlib
import pathlib
import stat
import struct
import sys
import zlib

SECTOR = 512
DISK_BYTES = 80 * 1024 * 1024
BASE = 2048
MARKER = b"LIAM-VM-UPDATE-FIXTURE-ONLY-v1"
SLOT_A, SLOT_B = BASE + 2048, BASE + 2048 + 65536


def padded(data):
    return data.ljust(SECTOR, b"\0")


def record(generation, phase, confirmed, trial):
    data = bytearray(SECTOR)
    struct.pack_into("<8sQQBB", data, 0, b"LIAMUPD1", generation, 3,
                     int(phase == 0), phase)
    for offset, entry in ((32, confirmed), (80, trial)):
        if entry:
            version, payload = entry
            struct.pack_into("<QQ32s", data, offset, version, len(payload),
                             hashlib.sha256(payload).digest())
    struct.pack_into("<I", data, 508, zlib.crc32(data[:508]))
    return bytes(data)


def create(path):
    with path.open("xb") as disk:
        disk.truncate(DISK_BYTES)
        disk.seek((BASE - 1) * SECTOR)
        disk.write(padded(MARKER))
        disk.seek((DISK_BYTES // SECTOR - 1) * SECTOR)
        disk.write(padded(b"untouched end sentinel"))


def verify(path, ahci):
    if not stat.S_ISREG(path.lstat().st_mode) or path.stat().st_size != DISK_BYTES:
        raise ValueError("not a disposable fixture file")
    expected = {
        BASE - 1: padded(MARKER),
        BASE: record(7, 2, (1, b"abc"), (3, b"ghi")),
        BASE + 1: record(8, 0, (3, b"ghi"), None),
        SLOT_A: padded(b"abc"),
        SLOT_B: padded(b"ghi"),
        DISK_BYTES // SECTOR - 1: padded(b"untouched end sentinel"),
    }
    # The pre-existing destructive diagnostics write LBA 8 and, on SATA,
    # LiamFS superblocks/inodes/data in sectors 63..111. No other change allowed.
    expected[8] = bytes((i ^ (0x5A if ahci else 0xA7)) & 255 for i in range(SECTOR))
    excluded = set(range(63, 112)) if ahci else set()
    with path.open("rb") as disk:
        for index in range(DISK_BYTES // SECTOR):
            data = disk.read(SECTOR)
            if index not in excluded and data != expected.get(index, bytes(SECTOR)):
                raise ValueError(f"{path.name}: unexpected bytes in LBA {index}")
    print(f"PASS: {path.name}: persisted generation 8, independent SHA-256 hashes, outside sectors unchanged")


def main():
    if len(sys.argv) != 4 or sys.argv[1] not in ("create", "verify"):
        raise SystemExit("usage: vm-update-fixture.py create|verify AHCI_IMG NVME_IMG")
    ahci, nvme = map(pathlib.Path, sys.argv[2:])
    if sys.argv[1] == "create":
        create(ahci)
        create(nvme)
    else:
        verify(ahci, True)
        verify(nvme, False)


if __name__ == "__main__":
    main()
