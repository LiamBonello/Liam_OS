#ifndef LIAM_OS_X86_64_ROOT_SNAPSHOT_H
#define LIAM_OS_X86_64_ROOT_SNAPSHOT_H
#include "block.h"

/* Experimental COW envelope for the existing fixed-size LiamFS prototype.
 * Only partition-relative addresses. The first two sectors are independent
 * commit records; eight sectors are reserved, followed by two 64 KiB banks.
 * No disk identity or authorization is implied. */
#define X86_64_ROOT_SNAPSHOT_SECTORS 128ULL
#define X86_64_ROOT_SNAPSHOT_BYTES (X86_64_ROOT_SNAPSHOT_SECTORS * X86_64_BLOCK_SECTOR_SIZE)
#define X86_64_ROOT_SNAPSHOT_BANK_START 8ULL
#define X86_64_ROOT_SNAPSHOT_REGION_SECTORS (X86_64_ROOT_SNAPSHOT_BANK_START + 2ULL * X86_64_ROOT_SNAPSHOT_SECTORS)

struct x86_64_root_snapshot_io {
    void *context;
    u64 sector_count;
    x86_64_block_read_sector_fn read_uncached;
    x86_64_block_write_sector_fn write;
    x86_64_block_flush_fn flush;
};

/* Loads and verifies a complete committed bank into an exact-size buffer.
 * On failure the output is untrusted. No writes, repairs or formatting. */
u32 x86_64_root_snapshot_load(const struct x86_64_root_snapshot_io *io,
                              u8 *image, u64 *generation);
/* PRIVATE host/disposable test API. Caller must exclusively own the bounded
 * region, freeze the input, validate LiamFS before committing, supply honest
 * flush/readback, and stop/reopen on any failure. expected_generation=0
 * permits enrollment only on a blank reservation. No physical caller. */
u32 x86_64_root_snapshot_commit(const struct x86_64_root_snapshot_io *io,
                                const u8 *image, u64 expected_generation);

#endif
