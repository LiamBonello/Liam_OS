#ifndef LIAM_OS_X86_64_BLOCK_H
#define LIAM_OS_X86_64_BLOCK_H

#include "types.h"

#define X86_64_BLOCK_SECTOR_SIZE 512U
#define X86_64_BLOCK_MAX_DEVICES 4U
#define X86_64_BLOCK_CACHE_ENTRIES 4U
#define X86_64_BLOCK_DEVICE_ID_NONE 0xFFFFFFFFU

struct x86_64_block_device;

typedef u32 (*x86_64_block_read_sector_fn)(void *context, u64 lba, void *buffer);
typedef u32 (*x86_64_block_write_sector_fn)(void *context, u64 lba, const void *buffer);
typedef u32 (*x86_64_block_flush_fn)(void *context);

struct x86_64_block_device {
    u32 id;
    u32 registered;
    u32 sector_size;
    u64 sector_count;
    u32 write_supported;
    void *context;
    x86_64_block_read_sector_fn read_sector;
    x86_64_block_write_sector_fn write_sector;
    x86_64_block_flush_fn flush;
};

struct x86_64_block_state {
    u32 initialized;
    u32 online;
    u32 devices_registered;
    u32 boot_device_id;
    u32 sector_size;
    u32 read_requests;
    u32 read_sectors;
    u32 read_ok;
    u32 write_supported;
    u32 write_requests;
    u32 write_sectors;
    u32 write_ok;
    u32 write_unsupported;
    u32 cache_entries;
    u32 cache_valid_entries;
    u32 cache_dirty_entries;
    u32 cache_read_hits;
    u32 cache_read_misses;
    u32 cache_write_updates;
    u32 cache_dirty_tracking;
    u32 driver_ready;
};

void x86_64_block_init(struct x86_64_block_state *state);
u32 x86_64_block_register_device(u32 id,
                                 u32 sector_size,
                                 u64 sector_count,
                                 u32 write_supported,
                                 void *context,
                                 x86_64_block_read_sector_fn read_sector,
                                 x86_64_block_write_sector_fn write_sector);
/* Diagnostic only: bind flush once to a registered writable device. */
u32 x86_64_block_register_flush(u32 id, x86_64_block_flush_fn flush);
u32 x86_64_block_flush(u32 id);
u32 x86_64_block_read_sector_uncached(u32 id, u64 lba, void *buffer);
u32 x86_64_block_device_geometry(u32 id, u64 *sector_count, u32 *write_supported);
u32 x86_64_block_read_sector(u32 id, u64 lba, void *buffer);
u32 x86_64_block_write_sector(u32 id, u64 lba, const void *buffer);
const struct x86_64_block_state *x86_64_block_get_state(void);

#endif
