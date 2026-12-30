#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "boot_info.h"
#include "block.h"
#include "liamfs.h"

#define SECTOR_COUNT 128U
#define BOOT_MAGIC 0x36D76289U
#ifdef LIAM_ALLOW_DISPOSABLE_STORAGE_SMOKE
#define SMOKE_ACCEPTED 1U
#else
#define SMOKE_ACCEPTED 0U
#endif

static u8 disk[SECTOR_COUNT][X86_64_BLOCK_SECTOR_SIZE];
static u32 writes;
static u32 flushes, flush_fails;
static u32 fail_read_lba;
static union {
    u64 alignment;
    u8 bytes[256];
} boot_buffer;

static void put32(u32 offset, u32 value)
{
    memcpy(boot_buffer.bytes + offset, &value, sizeof(value));
}

static struct x86_64_boot_summary parse_boot_flags(const char *line, u32 malformed)
{
    struct x86_64_boot_summary summary;
    u32 tag_size = 8U + (u32)strlen(line) + 1U;
    u32 end = 8U + ((tag_size + 7U) & ~7U);

    assert((uintptr_t)boot_buffer.bytes <= UINT32_MAX);
    assert(end + 8U <= sizeof(boot_buffer.bytes));
    memset(boot_buffer.bytes, 0, sizeof(boot_buffer.bytes));
    put32(0U, end + 8U);
    put32(8U, 1U);
    put32(12U, tag_size);
    memcpy(boot_buffer.bytes + 16U, line, strlen(line) + 1U);
    put32(end, malformed ? 42U : 0U);
    put32(end + 4U, malformed ? 4U : 8U);
    x86_64_boot_info_parse(BOOT_MAGIC, (u32)(uintptr_t)boot_buffer.bytes, &summary);
    return summary;
}

static u32 parse_storage_flag(const char *line, u32 malformed)
{
    return parse_boot_flags(line, malformed).storage_smoke_requested;
}

static u32 read_sector(void *context, u64 lba, void *buffer)
{
    (void)context;
    if (lba >= SECTOR_COUNT || lba == fail_read_lba) {
        return 0U;
    }
    memcpy(buffer, disk[lba], X86_64_BLOCK_SECTOR_SIZE);
    return 1U;
}

static u32 write_sector(void *context, u64 lba, const void *buffer)
{
    (void)context;
    if (lba >= SECTOR_COUNT) {
        return 0U;
    }
    ++writes;
    memcpy(disk[lba], buffer, X86_64_BLOCK_SECTOR_SIZE);
    return 1U;
}

static u32 flush_device(void *context)
{
    (void)context;
    ++flushes;
    return !flush_fails;
}

static void initialize_block(void)
{
    struct x86_64_block_state state;
    u8 sector[X86_64_BLOCK_SECTOR_SIZE];
    x86_64_block_init(&state);
    assert(x86_64_block_register_device(0U, X86_64_BLOCK_SECTOR_SIZE, SECTOR_COUNT, 1U,
                                       NULL, read_sector, write_sector) == 1U);
    assert(x86_64_block_read_sector(0U, 0U, sector) == 1U);
}

static void reset_disk(void)
{
    memset(disk, 0, sizeof(disk));
    writes = 0U;
    fail_read_lba = SECTOR_COUNT;
    initialize_block();
}

int main(void)
{
    struct x86_64_liamfs_state state;

    assert(parse_storage_flag("liam.x86_64.shell=interactive", 0U) == 0U);
    assert(parse_storage_flag("liam.x86_64.storage=disposable-smoke", 0U) == SMOKE_ACCEPTED);
    assert(parse_storage_flag("liam.x86_64.shell=interactive liam.x86_64.storage=disposable-smoke", 0U) == SMOKE_ACCEPTED);
    assert(parse_storage_flag("not-liam.x86_64.storage=disposable-smoke", 0U) == 0U);
    assert(parse_storage_flag("liam.x86_64.storage=disposable-smoke-no", 0U) == 0U);
    assert(parse_storage_flag("liam.x86_64.storage=disposable-smoke", 1U) == 0U);

    const char root[] = "liam.x86_64.root=47b9a67c-7c5c-4c41-98a9-1cbc64797682";
    struct x86_64_boot_summary flags = parse_boot_flags(root, 0U);
    assert(flags.installed_root_requested && !flags.storage_smoke_requested);
    assert(flags.installed_root_guid[0] == 0x7cU && flags.installed_root_guid[3] == 0x47U);
    flags = parse_boot_flags("liam.x86_64.root=00000000-0000-0000-0000-000000000000", 0U);
    assert(!flags.installed_root_requested);
    flags = parse_boot_flags("liam.x86_64.root=47b9a67c-7c5c-4c41-98a9-1cbc64797682X", 0U);
    assert(!flags.installed_root_requested);
    flags = parse_boot_flags(root, 1U);
    assert(!flags.installed_root_requested);
    flags = parse_boot_flags("liam.x86_64.root=47b9a67c-7c5c-4c41-98a9-1cbc64797682 liam.x86_64.storage=disposable-smoke", 0U);
    assert(!flags.installed_root_requested && !flags.storage_smoke_requested);
    flags = parse_boot_flags("liam.x86_64.storage=disposable-smoke liam.x86_64.storage=disposable-smoke", 0U);
    assert(!flags.storage_smoke_requested);

    reset_disk();
    u8 fresh[X86_64_BLOCK_SECTOR_SIZE]={0};
    assert(!x86_64_block_flush(0U));
    assert(!x86_64_block_register_flush(0U,NULL));
    assert(x86_64_block_register_flush(0U,flush_device));
    assert(!x86_64_block_register_flush(0U,flush_device));
    assert(x86_64_block_register_device(1U,512U,SECTOR_COUNT,0U,NULL,read_sector,NULL));
    assert(!x86_64_block_register_flush(1U,flush_device));
    assert(!x86_64_block_flush(1U) && flushes==0U);
    assert(x86_64_block_read_sector(0U,2U,fresh) && fresh[0]==0U);
    disk[2][0]=42U;
    assert(x86_64_block_read_sector(0U,2U,fresh) && fresh[0]==0U);
    assert(x86_64_block_read_sector_uncached(0U,2U,fresh) && fresh[0]==42U);
    fail_read_lba=2U;
    assert(!x86_64_block_read_sector_uncached(0U,2U,fresh));
    assert(!x86_64_block_read_sector(0U,2U,fresh));
    fail_read_lba=SECTOR_COUNT;
    assert(!x86_64_block_read_sector_uncached(0U,SECTOR_COUNT,fresh));
    assert(!x86_64_block_read_sector_uncached(0U,~0ULL,fresh));
    assert(x86_64_block_write_sector(0U,2U,fresh));
    assert(x86_64_block_get_state()->cache_dirty_entries==1U);
    assert(x86_64_block_flush(0U) && flushes==1U);
    assert(x86_64_block_get_state()->cache_dirty_entries==0U);
    assert(x86_64_block_write_sector(0U,2U,fresh));
    flush_fails=1U;
    assert(!x86_64_block_flush(0U) && flushes==2U);
    assert(x86_64_block_get_state()->cache_valid_entries==0U);
    flush_fails=0U;
    reset_disk();
    assert(!x86_64_block_register_device(1U, 4096U, SECTOR_COUNT, 1U, NULL, read_sector, write_sector));
    assert(!x86_64_block_register_device(0U, 512U, SECTOR_COUNT, 1U, NULL, read_sector, write_sector));
    assert(!x86_64_block_register_device(1U, 512U, SECTOR_COUNT, 1U, NULL, read_sector, NULL));
    assert(!x86_64_block_register_device(1U, 512U, 0U, 1U, NULL, read_sector, write_sector));
    assert(!x86_64_block_write_sector(0U, 0U, NULL) && writes == 0U);
    u8 sector[X86_64_BLOCK_SECTOR_SIZE];
    assert(!x86_64_block_read_sector(0U, SECTOR_COUNT, sector));
    assert(!x86_64_block_write_sector(0U, SECTOR_COUNT, sector) && writes == 0U);
    assert(!x86_64_block_read_sector(0U, ~0ULL, sector));
    assert(!x86_64_block_write_sector(0U, ~0ULL, sector) && writes == 0U);
    x86_64_liamfs_mount_and_smoke(&state, 0U, 0U);
    assert(state.mounted == 0U && writes == 0U);

    reset_disk();
    disk[80][7] = 0xa5U;
    x86_64_liamfs_mount_and_smoke(&state, 0U, 1U);
    assert(state.mounted == 0U && state.formatted == 0U && writes == 0U);
    assert(disk[80][7] == 0xa5U);

    reset_disk();
    disk[0][510] = 0x55U;
    disk[0][511] = 0xaaU;
    initialize_block();
    x86_64_liamfs_mount_and_smoke(&state, 0U, 1U);
    assert(state.mounted == 0U && writes == 0U);

    reset_disk();
    fail_read_lba = 80U;
    x86_64_liamfs_mount_and_smoke(&state, 0U, 1U);
    assert(state.mounted == 0U && writes == 0U);

    reset_disk();
    x86_64_liamfs_mount_and_smoke(&state, 0U, 1U);
    assert(state.mounted == 1U && state.formatted == 1U && writes > 0U);
    assert(state.smoke_ok == 1U);

    /* Nested files survive a fresh mount and read-only mounts never write. */
    const char contents[] = "persistent data";
    assert(x86_64_liamfs_ensure_directory("etc/nested"));
    assert(x86_64_liamfs_ensure_file("etc/nested/data", contents, sizeof(contents)));
    initialize_block();
    writes = 0U;
    assert(x86_64_liamfs_mount_read_only(0U));
    assert(x86_64_liamfs_get_state()->read_only);
    assert(x86_64_liamfs_get_state()->fsck_ok);
    u32 count = 0U;
    assert(x86_64_liamfs_read_file("etc/nested/data", sector, sizeof(sector), &count));
    assert(count == sizeof(contents) && memcmp(sector, contents, count) == 0);
    assert(!x86_64_liamfs_create_file("new"));
    assert(!x86_64_liamfs_create_directory("newdir"));
    assert(!x86_64_liamfs_write_file("etc/nested/data", contents, sizeof(contents)));
    assert(!x86_64_liamfs_delete("etc/nested/data"));
    assert(writes == 0U);

    /* A corrupt inode cannot redirect I/O or disclose beyond one sector. */
    u8 saved[X86_64_BLOCK_SECTOR_SIZE];
    memcpy(saved, disk[68], sizeof(saved));
    assert(disk[68][0] == 1U); /* nested/data is inode 3 */
    disk[68][8] = 0xffU; disk[68][9] = 0xffU;
    initialize_block();
    assert(!x86_64_liamfs_mount_read_only(0U) && writes == 0U);
    memcpy(disk[68], saved, sizeof(saved));
    disk[68][16] = 64U; /* point into superblock */
    initialize_block();
    assert(!x86_64_liamfs_mount_read_only(0U) && writes == 0U);
    memcpy(disk[68], saved, sizeof(saved));

    /* Root directory self-reference and bad backup are both rejected. */
    memcpy(saved, disk[96], sizeof(saved));
    disk[96][4] = 0U;
    initialize_block();
    assert(!x86_64_liamfs_mount_read_only(0U) && writes == 0U);
    memcpy(disk[96], saved, sizeof(saved));
    disk[63][0] = 0U;
    initialize_block();
    assert(!x86_64_liamfs_mount_read_only(0U) && writes == 0U);
    assert(disk[63][0] == 0U);
    reset_disk();
    assert(!x86_64_liamfs_mount_read_only(0U) && writes == 0U);
    assert(x86_64_liamfs_provision_blank(0U));
    assert(x86_64_liamfs_get_state()->formatted && writes > 0U);
    assert(!x86_64_liamfs_provision_blank(0U)); /* no reformat */
    initialize_block();
    assert(x86_64_liamfs_mount_read_only(0U));
    assert(x86_64_liamfs_get_state()->mounted);

    /* A subsequent ordinary boot must not modify even a recognized filesystem. */
    writes = 0U;
    x86_64_liamfs_mount_and_smoke(&state, 0U, 0U);
    assert(state.mounted == 0U && writes == 0U);

    puts("PASS: storage opt-in tokens, fail-closed mount, nonblank/unreadable disk, disposable formatting");
    return 0;
}
