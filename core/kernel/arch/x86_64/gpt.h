#ifndef LIAM_OS_X86_64_GPT_H
#define LIAM_OS_X86_64_GPT_H

#include "block.h"

#define X86_64_GPT_MAX_PARTITIONS 128U
#define X86_64_GPT_GUID_SIZE 16U

/* Read-only, 512-byte logical sectors, GPT 1.0, 128 standard entries.
 * The caller must supply independently verified disk capacity. */
struct x86_64_gpt_partition {
    u8 type_guid[X86_64_GPT_GUID_SIZE];
    u8 unique_guid[X86_64_GPT_GUID_SIZE];
    u64 first_lba;
    u64 last_lba;
};

struct x86_64_gpt_table {
    u32 valid;
    u32 count;
    u64 disk_sectors;
    struct x86_64_gpt_partition partitions[X86_64_GPT_MAX_PARTITIONS];
};

/* Canonical UUID text to GPT little-endian wire bytes. */
u32 x86_64_gpt_parse_guid(const char *text, u8 *guid);
u32 x86_64_gpt_crc32(const void *data, usize length);
u32 x86_64_gpt_read(x86_64_block_read_sector_fn read_sector, void *context,
                    u64 disk_sectors, struct x86_64_gpt_table *table);
/* A relative read using a successfully validated, caller-owned table. */
u32 x86_64_gpt_partition_read(const struct x86_64_gpt_table *table, u32 index,
                              x86_64_block_read_sector_fn read_sector,
                              void *context, u64 relative_lba, void *buffer);

#endif
