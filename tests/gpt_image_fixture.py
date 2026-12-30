"""Synthetic structures for host-side installer/validator tests only."""
import os
import struct
import sys
import uuid
import zlib

SECTOR = 512
ESP_BEGIN = 2048
ESP_SECTORS = 131072


def make_gpt(path, installed=False, root_guid=None):
    size = os.path.getsize(path)
    assert size % SECTOR == 0
    n = size // SECTOR
    assert n > ESP_BEGIN + ESP_SECTORS + 33
    entries = bytearray(16384)
    entries[:16] = uuid.UUID("c12a7328-f81f-11d2-ba4b-00a0c93ec93b").bytes_le
    entries[16:32] = uuid.UUID("dca89a76-40d2-48f3-ac3e-83a563c18168").bytes_le
    struct.pack_into("<QQ", entries, 32, ESP_BEGIN, ESP_BEGIN + ESP_SECTORS - 1)
    if installed:
        root_start = ESP_BEGIN + ESP_SECTORS
        assert n > root_start + 32768 + 133120 + 33
        entries[128:144] = uuid.UUID("fa96ba3a-1410-4fb9-a3f0-3845ab23a796").bytes_le
        entries[144:160] = uuid.UUID(root_guid or "47b9a67c-7c5c-4c41-98a9-1cbc64797682").bytes_le
        struct.pack_into("<QQ", entries, 160, root_start, root_start + 32768 - 1)
        update_start = root_start + 32768
        entries[256:272] = uuid.UUID("90f3c598-5029-4c9f-b224-8acae25006ce").bytes_le
        entries[272:288] = uuid.UUID("ad03b9fa-c51c-4349-aab2-1c8b7b865d1e").bytes_le
        struct.pack_into("<QQ", entries, 288, update_start, update_start + 133120 - 1)
    guid = uuid.UUID("8a7f74c6-11e7-48cf-8ae4-fce8c0958fef").bytes_le

    def header(lba, other, array):
        data = bytearray(SECTOR)
        struct.pack_into(
            "<8sIIIIQQQQ16sQIII", data, 0, b"EFI PART", 0x10000, 92, 0, 0,
            lba, other, 34, n - 34, guid, array, 128, 128, zlib.crc32(entries),
        )
        struct.pack_into("<I", data, 16, zlib.crc32(data[:92]))
        return data

    mbr = bytearray(SECTOR)
    mbr[450] = 0xee
    struct.pack_into("<II", mbr, 454, 1, n - 1)
    mbr[510:] = b"\x55\xaa"
    with open(path, "r+b") as output:
        for lba, data in (
            (0, mbr), (1, header(1, n-1, 2)), (2, entries),
            (n - 33, entries), (n - 1, header(n - 1, 1, n - 33)),
        ):
            output.seek(lba * SECTOR)
            output.write(data)


def make_fat(path):
    assert os.path.getsize(path) == ESP_SECTORS * SECTOR
    data = bytearray(SECTOR)
    struct.pack_into("<H", data, 11, SECTOR)
    data[13] = 1  # sectors per cluster
    struct.pack_into("<H", data, 14, 32)  # reserved sectors
    data[16] = 2  # FAT copies
    data[21] = 0xf8
    struct.pack_into("<II", data, 28, ESP_BEGIN, ESP_SECTORS)
    struct.pack_into("<I", data, 36, 1024)  # FAT sectors
    struct.pack_into("<I", data, 44, 2)  # root directory cluster
    struct.pack_into("<HH", data, 48, 1, 6)
    data[510:] = b"\x55\xaa"
    with open(path, "r+b") as output:
        output.write(data)


if __name__ == "__main__":
    action, path, *extra = sys.argv[1:]
    if action == "gpt-installed":
        make_gpt(path, True, extra[0] if extra else None)
    else:
        {"gpt": make_gpt, "fat": make_fat}[action](path)
