#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "gpt.h"

#define N 256U
#define S X86_64_BLOCK_SECTOR_SIZE
#define A 32U
#define B (N-1U-A)
static u8 disk[N][S];
static struct x86_64_gpt_table table;
static u64 fail_lba;
static u32 reads;
static u64 last_read;

static void put32(u8 *p, u32 v)
{
    for (u32 i = 0; i < 4U; ++i) p[i] = (u8)(v >> (8U*i));
}

static void put64(u8 *p, u64 v)
{
    put32(p, (u32)v);
    put32(p+4U, (u32)(v >> 32));
}

static u32 read_sector(void *context, u64 lba, void *buffer)
{
    (void)context;
    ++reads;
    last_read = lba;
    assert(lba < N && buffer != NULL);
    if (lba == fail_lba) return 0U;
    memcpy(buffer, disk[lba], S);
    return 1U;
}

static void header(u32 lba, u32 other, u32 array, u32 crc)
{
    u8 *p = disk[lba];
    memset(p, 0, S);
    memcpy(p, "EFI PART", 8);
    put32(p+8, 0x10000U);
    put32(p+12, 92U);
    put64(p+24, lba);
    put64(p+32, other);
    put64(p+40, 34U);
    put64(p+48, B-1U);
    p[56] = 4;
    put64(p+72, array);
    put32(p+80, 128U);
    put32(p+84, 128U);
    put32(p+88, crc);
    put32(p+16, x86_64_gpt_crc32(p, 92U));
}

static void sync_tables(void)
{
    memcpy(disk[B], disk[2], A*S);
    u32 crc = x86_64_gpt_crc32(disk[2], A*S);
    header(1U, N-1U, 2U, crc);
    header(N-1U, 1U, B, crc);
}

static void entry(u8 *p, u8 id, u64 first, u64 last)
{
    p[0] = 1U;
    p[16] = id;
    put64(p+32U, first);
    put64(p+40U, last);
}

static void reset(void)
{
    memset(disk, 0, sizeof(disk));
    fail_lba = N;
    reads = 0;
    disk[0][450] = 0xeeU;
    put32(disk[0]+454, 1U);
    put32(disk[0]+458, N-1U);
    disk[0][510] = 0x55U;
    disk[0][511] = 0xaaU;
    entry(disk[2], 1U, 40U, 80U);
    entry(disk[2]+128U, 2U, 90U, 100U);
    sync_tables();
}

static void rejected(void)
{
    u8 data[S];
    assert(!x86_64_gpt_read(read_sector, NULL, N, &table));
    assert(!table.valid && !table.count && !table.disk_sectors);
    u32 before = reads;
    assert(!x86_64_gpt_partition_read(&table, 0, read_sector, NULL, 0, data));
    assert(reads == before);
}

int main(void)
{
    u8 data[S];
    assert(x86_64_gpt_crc32("123456789", 9U) == 0xcbf43926U);
    reset();
    assert(x86_64_gpt_read(read_sector, NULL, N, &table));
    assert(table.valid && table.count == 2U && table.disk_sectors == N);
    assert(x86_64_gpt_partition_read(&table, 0, read_sector, NULL, 40U, data));
    assert(last_read == 80U);
    u32 before = reads;
    assert(!x86_64_gpt_partition_read(&table, 0, read_sector, NULL, 41U, data));
    assert(!x86_64_gpt_partition_read(&table, 0, read_sector, NULL, ~0ULL, data));
    assert(!x86_64_gpt_partition_read(&table, 2, read_sector, NULL, 0U, data));
    assert(!x86_64_gpt_partition_read(&table, 0, read_sector, NULL, 0U, NULL));
    assert(reads == before);

    reset(); disk[1][16] ^= 1U; rejected();
    reset(); disk[N-1][16] ^= 1U; rejected();
    reset(); disk[2][60] ^= 1U; disk[B][60] ^= 1U; rejected();
    reset(); disk[B][60] ^= 1U; rejected();
    reset(); disk[0][466] = 0x83U; rejected();
    reset(); put64(disk[2]+128U+32U, 80U); sync_tables(); rejected();
    reset(); put64(disk[2]+40U, ~0ULL); sync_tables(); rejected();
    reset(); disk[2][128U+16U] = 1U; sync_tables(); rejected();
    reset(); disk[2][16U] = 0U; sync_tables(); rejected();
    reset(); put64(disk[2]+32U, 33U); sync_tables(); rejected();
    reset(); fail_lba = B+15U; rejected();
    reset(); assert(!x86_64_gpt_read(read_sector, NULL, 35U, &table) && !table.valid);
    reset(); assert(!x86_64_gpt_read(NULL, NULL, N, &table) && !table.valid);
    /* Correct CRC but malicious metadata array location: reject before reading. */
    reset(); put64(disk[1]+72U, ~0ULL); put32(disk[1]+16U, 0U);
    put32(disk[1]+16U, x86_64_gpt_crc32(disk[1], 92U)); rejected();
    puts("PASS: GPT CRC, primary/backup agreement, overlap, identifiers, read errors and bounded partition reads");
    return 0;
}
