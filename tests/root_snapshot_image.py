"""Independent verifier for the exact saved root partition, not a simulator."""
import hashlib
import pathlib
import struct
import sys

SECTOR = 512
ROOT_OFFSET = 133120 * SECTOR
ROOT_BYTES = 16 * 1024 * 1024
BANK_START = 8 * SECTOR
BANK_BYTES = 128 * SECTOR


def decode(partition: bytes, bank: int, generation: int):
    header = partition[bank * SECTOR:(bank + 1) * SECTOR]
    payload = partition[BANK_START + bank * BANK_BYTES:BANK_START + (bank + 1) * BANK_BYTES]
    assert header[:8] == b"LIAMSNP1"
    assert struct.unpack_from("<Q", header, 8)[0] == generation
    assert header[16:48] == hashlib.sha256(payload).digest()
    assert header[48:480] == bytes(432)
    assert header[480:] == hashlib.sha256(header[:480]).digest()
    return payload


def main():
    before, saved = map(pathlib.Path, sys.argv[1:])
    with before.open("rb") as file:
        file.seek(ROOT_OFFSET)
        initial = file.read(ROOT_BYTES)
    final = saved.read_bytes()
    assert len(initial) == len(final) == ROOT_BYTES
    original = decode(initial, 0, 1)
    assert decode(final, 0, 1) == original
    updated = decode(final, 1, 2)
    assert b"Liam OS saved across reboot\n" in updated
    assert b"Liam OS saved across reboot\n" not in original
    assert initial[SECTOR:2 * SECTOR] == bytes(SECTOR)
    assert initial[BANK_START + BANK_BYTES:BANK_START + 2 * BANK_BYTES] == bytes(BANK_BYTES)
    # Only the second record and second payload bank may change.
    assert initial[:SECTOR] == final[:SECTOR]
    assert initial[2 * SECTOR:BANK_START + BANK_BYTES] == final[2 * SECTOR:BANK_START + BANK_BYTES]
    assert initial[BANK_START + 2 * BANK_BYTES:] == final[BANK_START + 2 * BANK_BYTES:]
    print("PASS: independent root snapshot hashes, saved file and unchanged outside bytes")


if __name__ == "__main__":
    main()
