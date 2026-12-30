#include "liamfs.h"
#include "block.h"
#include "root_snapshot.h"

#define LIAMFS_MAGIC 0x4C46534DU
#define LIAMFS_VERSION 1U
#define LIAMFS_SUPERBLOCK_BACKUP_LBA 63ULL
#define LIAMFS_SUPERBLOCK_LBA 64ULL
#define LIAMFS_INODE_TABLE_LBA 65ULL
#define LIAMFS_INODE_COUNT 16U
#define LIAMFS_DATA_START_LBA 96ULL
#define LIAMFS_ROOT_INODE 0U
#define LIAMFS_TYPE_FILE 1U
#define LIAMFS_TYPE_DIRECTORY 2U
#define LIAMFS_NAME_BYTES 20U
#define LIAMFS_DIR_ENTRY_BYTES 32U
#define LIAMFS_DIR_ENTRIES 16U

#define LIAMFS_SUPER_MAGIC 0U
#define LIAMFS_SUPER_VERSION 4U
#define LIAMFS_SUPER_BLOCK_SIZE 8U
#define LIAMFS_SUPER_INODE_COUNT 12U
#define LIAMFS_SUPER_ROOT_INODE 16U
#define LIAMFS_SUPER_INODE_TABLE_LBA 24U
#define LIAMFS_SUPER_DATA_START_LBA 32U

#define LIAMFS_INODE_USED 0U
#define LIAMFS_INODE_TYPE 4U
#define LIAMFS_INODE_SIZE 8U
#define LIAMFS_INODE_DATA_LBA 16U
#define LIAMFS_INODE_NAME 32U

#define LIAMFS_DIR_USED 0U
#define LIAMFS_DIR_INODE 4U
#define LIAMFS_DIR_TYPE 8U
#define LIAMFS_DIR_NAME 12U

#define LIAMFS_PATH_SEGMENT_DONE 0U
#define LIAMFS_PATH_SEGMENT_OK 1U
#define LIAMFS_PATH_SEGMENT_INVALID 2U

static struct x86_64_liamfs_state liamfs_state;
static u32 liamfs_device_id;
static u8 liamfs_sector[X86_64_BLOCK_SECTOR_SIZE];
static u8 liamfs_scratch[X86_64_BLOCK_SECTOR_SIZE];

static void clear_bytes(void *ptr, usize size)
{
    u8 *bytes = (u8 *)ptr;
    for (usize i = 0U; i < size; ++i) {
        bytes[i] = 0U;
    }
}

static void copy_bytes(void *dest, const void *src, usize size)
{
    u8 *dest_bytes = (u8 *)dest;
    const u8 *src_bytes = (const u8 *)src;
    for (usize i = 0U; i < size; ++i) {
        dest_bytes[i] = src_bytes[i];
    }
}

static u32 string_len_limited(const char *value, u32 limit)
{
    u32 length = 0U;
    while ((length < limit) && (value[length] != 0)) {
        length += 1U;
    }
    return length;
}

static u32 names_equal(const char *left, const u8 *right)
{
    for (u32 i = 0U; i < LIAMFS_NAME_BYTES; ++i) {
        u8 left_char = (u8)left[i];
        if (left_char != right[i]) {
            return 0U;
        }
        if (left_char == 0U) {
            return 1U;
        }
    }

    return left[LIAMFS_NAME_BYTES] == 0 ? 1U : 0U;
}

static void write_name(u8 *dest, const char *name)
{
    clear_bytes(dest, LIAMFS_NAME_BYTES);
    u32 length = string_len_limited(name, LIAMFS_NAME_BYTES - 1U);
    for (u32 i = 0U; i < length; ++i) {
        dest[i] = (u8)name[i];
    }
}

static u32 valid_name(const char *name)
{
    if (name == 0) return 0U;
    u32 length = string_len_limited(name, LIAMFS_NAME_BYTES);
    if (length == 0U || length >= LIAMFS_NAME_BYTES ||
        (name[0] == '.' && (length == 1U || (length == 2U && name[1] == '.')))) return 0U;
    for (u32 i = 0; i < length; ++i) if (name[i] == '/') return 0U;
    return 1U;
}

static u32 read_u32(const u8 *bytes, u32 offset)
{
    return ((u32)bytes[offset]) |
           ((u32)bytes[offset + 1U] << 8U) |
           ((u32)bytes[offset + 2U] << 16U) |
           ((u32)bytes[offset + 3U] << 24U);
}

static u64 read_u64(const u8 *bytes, u32 offset)
{
    u64 low = (u64)read_u32(bytes, offset);
    u64 high = (u64)read_u32(bytes, offset + 4U);
    return low | (high << 32U);
}

static void write_u32(u8 *bytes, u32 offset, u32 value)
{
    bytes[offset] = (u8)(value & 0xFFU);
    bytes[offset + 1U] = (u8)((value >> 8U) & 0xFFU);
    bytes[offset + 2U] = (u8)((value >> 16U) & 0xFFU);
    bytes[offset + 3U] = (u8)((value >> 24U) & 0xFFU);
}

static void write_u64(u8 *bytes, u32 offset, u64 value)
{
    write_u32(bytes, offset, (u32)(value & 0xFFFFFFFFULL));
    write_u32(bytes, offset + 4U, (u32)((value >> 32U) & 0xFFFFFFFFULL));
}

static u64 inode_lba(u32 inode)
{
    return LIAMFS_INODE_TABLE_LBA + (u64)inode;
}

static u64 inode_data_lba(u32 inode)
{
    return LIAMFS_DATA_START_LBA + (u64)inode;
}

static u32 read_inode(u32 inode, u8 *sector)
{
    if (inode >= LIAMFS_INODE_COUNT) {
        return 0U;
    }
    return x86_64_block_read_sector(liamfs_device_id, inode_lba(inode), sector);
}

static u32 write_inode(u32 inode, const u8 *sector)
{
    if (inode >= LIAMFS_INODE_COUNT) {
        return 0U;
    }
    return x86_64_block_write_sector(liamfs_device_id, inode_lba(inode), sector);
}

static void build_inode(u8 *sector, u32 type, u32 size, u64 data_lba, const char *name)
{
    clear_bytes(sector, X86_64_BLOCK_SECTOR_SIZE);
    write_u32(sector, LIAMFS_INODE_USED, 1U);
    write_u32(sector, LIAMFS_INODE_TYPE, type);
    write_u32(sector, LIAMFS_INODE_SIZE, size);
    write_u64(sector, LIAMFS_INODE_DATA_LBA, data_lba);
    write_name(&sector[LIAMFS_INODE_NAME], name);
}

static u32 valid_superblock(const u8 *sector)
{
    return ((read_u32(sector, LIAMFS_SUPER_MAGIC) == LIAMFS_MAGIC) &&
            (read_u32(sector, LIAMFS_SUPER_VERSION) == LIAMFS_VERSION) &&
            (read_u32(sector, LIAMFS_SUPER_BLOCK_SIZE) == X86_64_BLOCK_SECTOR_SIZE) &&
            (read_u32(sector, LIAMFS_SUPER_INODE_COUNT) == LIAMFS_INODE_COUNT) &&
            (read_u32(sector, LIAMFS_SUPER_ROOT_INODE) == LIAMFS_ROOT_INODE) &&
            (read_u64(sector, LIAMFS_SUPER_INODE_TABLE_LBA) == LIAMFS_INODE_TABLE_LBA) &&
            (read_u64(sector, LIAMFS_SUPER_DATA_START_LBA) == LIAMFS_DATA_START_LBA)) ? 1U : 0U;
}

static void build_superblock(u8 *sector)
{
    clear_bytes(sector, X86_64_BLOCK_SECTOR_SIZE);
    write_u32(sector, LIAMFS_SUPER_MAGIC, LIAMFS_MAGIC);
    write_u32(sector, LIAMFS_SUPER_VERSION, LIAMFS_VERSION);
    write_u32(sector, LIAMFS_SUPER_BLOCK_SIZE, X86_64_BLOCK_SECTOR_SIZE);
    write_u32(sector, LIAMFS_SUPER_INODE_COUNT, LIAMFS_INODE_COUNT);
    write_u32(sector, LIAMFS_SUPER_ROOT_INODE, LIAMFS_ROOT_INODE);
    write_u64(sector, LIAMFS_SUPER_INODE_TABLE_LBA, LIAMFS_INODE_TABLE_LBA);
    write_u64(sector, LIAMFS_SUPER_DATA_START_LBA, LIAMFS_DATA_START_LBA);
}

static u32 write_superblock_pair(void)
{
    build_superblock(liamfs_sector);
    if (x86_64_block_write_sector(liamfs_device_id, LIAMFS_SUPERBLOCK_LBA, liamfs_sector) == 0U) {
        return 0U;
    }

    if (x86_64_block_write_sector(liamfs_device_id, LIAMFS_SUPERBLOCK_BACKUP_LBA, liamfs_sector) == 0U) {
        return 0U;
    }

    liamfs_state.backup_superblock_written = 1U;
    return 1U;
}

static u32 next_path_segment(const char *path, u32 *offset, char *segment)
{
    u32 in = *offset;
    u32 out = 0U;

    while (path[in] == '/') {
        in += 1U;
    }
    if (path[in] == 0) {
        *offset = in;
        return LIAMFS_PATH_SEGMENT_DONE;
    }

    while ((path[in] != 0) && (path[in] != '/')) {
        if (out + 1U >= LIAMFS_NAME_BYTES) {
            return LIAMFS_PATH_SEGMENT_INVALID;
        }
        segment[out++] = path[in++];
    }
    segment[out] = 0;
    if (valid_name(segment) == 0U) {
        return LIAMFS_PATH_SEGMENT_INVALID;
    }

    *offset = in;
    return LIAMFS_PATH_SEGMENT_OK;
}

static u32 path_has_more_segments(const char *path, u32 offset)
{
    while (path[offset] == '/') {
        offset += 1U;
    }
    return (path[offset] != 0) ? 1U : 0U;
}

static u32 read_directory_data(u32 inode, u8 *directory_sector, u64 *data_lba)
{
    if (read_inode(inode, liamfs_sector) == 0U) {
        return 0U;
    }
    if ((read_u32(liamfs_sector, LIAMFS_INODE_USED) == 0U) ||
        (read_u32(liamfs_sector, LIAMFS_INODE_TYPE) != LIAMFS_TYPE_DIRECTORY)) {
        return 0U;
    }

    *data_lba = read_u64(liamfs_sector, LIAMFS_INODE_DATA_LBA);
    if (*data_lba != inode_data_lba(inode)) return 0U;
    return x86_64_block_read_sector(liamfs_device_id, *data_lba, directory_sector);
}

static u32 find_entry_in_directory(u32 directory_inode,
                                   const char *name,
                                   u32 *entry_inode,
                                   u32 *entry_type,
                                   u32 *entry_index)
{
    u64 directory_lba = 0ULL;
    if ((valid_name(name) == 0U) ||
        (read_directory_data(directory_inode, liamfs_scratch, &directory_lba) == 0U)) {
        return 0U;
    }

    (void)directory_lba;
    for (u32 i = 0U; i < LIAMFS_DIR_ENTRIES; ++i) {
        u32 offset = i * LIAMFS_DIR_ENTRY_BYTES;
        if ((read_u32(liamfs_scratch, offset + LIAMFS_DIR_USED) != 0U) &&
            (names_equal(name, &liamfs_scratch[offset + LIAMFS_DIR_NAME]) != 0U)) {
            if (entry_inode != (u32 *)0) {
                *entry_inode = read_u32(liamfs_scratch, offset + LIAMFS_DIR_INODE);
            }
            if (entry_type != (u32 *)0) {
                *entry_type = read_u32(liamfs_scratch, offset + LIAMFS_DIR_TYPE);
            }
            if (entry_index != (u32 *)0) {
                *entry_index = i;
            }
            return 1U;
        }
    }

    return 0U;
}

static u32 find_free_directory_entry(const u8 *directory_sector, u32 *entry_index)
{
    for (u32 i = 0U; i < LIAMFS_DIR_ENTRIES; ++i) {
        u32 offset = i * LIAMFS_DIR_ENTRY_BYTES;
        if (read_u32(directory_sector, offset + LIAMFS_DIR_USED) == 0U) {
            *entry_index = i;
            return 1U;
        }
    }

    return 0U;
}

static u32 find_free_inode(u32 *inode)
{
    for (u32 i = 1U; i < LIAMFS_INODE_COUNT; ++i) {
        if (read_inode(i, liamfs_sector) == 0U) {
            return 0U;
        }
        if (read_u32(liamfs_sector, LIAMFS_INODE_USED) == 0U) {
            *inode = i;
            return 1U;
        }
    }

    return 0U;
}

static u32 add_directory_entry(u32 directory_inode, const char *name, u32 inode, u32 type)
{
    u64 directory_lba = 0ULL;
    u32 entry_index = 0U;
    u32 offset;

    if ((read_directory_data(directory_inode, liamfs_scratch, &directory_lba) == 0U) ||
        (find_entry_in_directory(directory_inode, name, (u32 *)0, (u32 *)0, (u32 *)0) != 0U) ||
        (read_directory_data(directory_inode, liamfs_scratch, &directory_lba) == 0U) ||
        (find_free_directory_entry(liamfs_scratch, &entry_index) == 0U)) {
        return 0U;
    }

    offset = entry_index * LIAMFS_DIR_ENTRY_BYTES;
    write_u32(liamfs_scratch, offset + LIAMFS_DIR_USED, 1U);
    write_u32(liamfs_scratch, offset + LIAMFS_DIR_INODE, inode);
    write_u32(liamfs_scratch, offset + LIAMFS_DIR_TYPE, type);
    write_name(&liamfs_scratch[offset + LIAMFS_DIR_NAME], name);
    return x86_64_block_write_sector(liamfs_device_id, directory_lba, liamfs_scratch);
}

static u32 clear_directory_entry(u32 directory_inode, const char *name, u32 *inode, u32 *type)
{
    u64 directory_lba = 0ULL;
    u32 entry_index = 0U;
    u32 offset;

    if ((read_directory_data(directory_inode, liamfs_scratch, &directory_lba) == 0U) ||
        (find_entry_in_directory(directory_inode, name, inode, type, &entry_index) == 0U) ||
        (read_directory_data(directory_inode, liamfs_scratch, &directory_lba) == 0U)) {
        return 0U;
    }

    offset = entry_index * LIAMFS_DIR_ENTRY_BYTES;
    clear_bytes(&liamfs_scratch[offset], LIAMFS_DIR_ENTRY_BYTES);
    return x86_64_block_write_sector(liamfs_device_id, directory_lba, liamfs_scratch);
}

static u32 resolve_path(const char *path, u32 *inode, u32 *type)
{
    char segment[LIAMFS_NAME_BYTES];
    u32 offset = 0U;
    u32 current_inode = LIAMFS_ROOT_INODE;
    u32 current_type = LIAMFS_TYPE_DIRECTORY;

    if ((path == (const char *)0) || (path[0] == 0)) {
        return 0U;
    }

    for (;;) {
        u32 segment_result = next_path_segment(path, &offset, segment);
        if (segment_result == LIAMFS_PATH_SEGMENT_DONE) {
            *inode = current_inode;
            *type = current_type;
            return 1U;
        }
        if ((segment_result == LIAMFS_PATH_SEGMENT_INVALID) ||
            (current_type != LIAMFS_TYPE_DIRECTORY) ||
            (find_entry_in_directory(current_inode, segment, &current_inode, &current_type, (u32 *)0) == 0U)) {
            return 0U;
        }
    }
}

static u32 resolve_parent_path(const char *path, u32 *parent_inode, char *basename)
{
    char segment[LIAMFS_NAME_BYTES];
    u32 offset = 0U;
    u32 current_inode = LIAMFS_ROOT_INODE;
    u32 current_type = LIAMFS_TYPE_DIRECTORY;

    if ((path == (const char *)0) || (path[0] == 0)) {
        return 0U;
    }

    for (;;) {
        u32 segment_result = next_path_segment(path, &offset, segment);
        if (segment_result != LIAMFS_PATH_SEGMENT_OK) {
            return 0U;
        }

        if (path_has_more_segments(path, offset) == 0U) {
            if (current_type != LIAMFS_TYPE_DIRECTORY) {
                return 0U;
            }
            write_name((u8 *)basename, segment);
            *parent_inode = current_inode;
            return 1U;
        }

        if ((current_type != LIAMFS_TYPE_DIRECTORY) ||
            (find_entry_in_directory(current_inode, segment, &current_inode, &current_type, (u32 *)0) == 0U) ||
            (current_type != LIAMFS_TYPE_DIRECTORY)) {
            return 0U;
        }
    }
}

static u32 directory_empty(u32 inode)
{
    u64 directory_lba = 0ULL;
    if (read_directory_data(inode, liamfs_scratch, &directory_lba) == 0U) {
        return 0U;
    }

    (void)directory_lba;
    for (u32 i = 0U; i < LIAMFS_DIR_ENTRIES; ++i) {
        if (read_u32(liamfs_scratch, i * LIAMFS_DIR_ENTRY_BYTES + LIAMFS_DIR_USED) != 0U) {
            return 0U;
        }
    }
    return 1U;
}

static u32 format_filesystem(void)
{
    clear_bytes(liamfs_sector, X86_64_BLOCK_SECTOR_SIZE);
    for (u32 i = 0U; i < LIAMFS_INODE_COUNT; ++i) {
        if (write_inode(i, liamfs_sector) == 0U) {
            return 0U;
        }
        if (x86_64_block_write_sector(liamfs_device_id, inode_data_lba(i), liamfs_sector) == 0U) {
            return 0U;
        }
    }

    build_inode(liamfs_sector, LIAMFS_TYPE_DIRECTORY, 0U, LIAMFS_DATA_START_LBA, "/");
    if (write_inode(LIAMFS_ROOT_INODE, liamfs_sector) == 0U) {
        return 0U;
    }

    clear_bytes(liamfs_sector, X86_64_BLOCK_SECTOR_SIZE);
    if (!x86_64_block_write_sector(liamfs_device_id, LIAMFS_DATA_START_LBA, liamfs_sector)) return 0U;
    return write_superblock_pair();
}

static u32 repair_primary_superblock_from_backup(void)
{
    if (x86_64_block_read_sector(liamfs_device_id, LIAMFS_SUPERBLOCK_BACKUP_LBA, liamfs_scratch) == 0U) {
        return 0U;
    }

    liamfs_state.backup_superblock_valid = valid_superblock(liamfs_scratch);
    if (liamfs_state.backup_superblock_valid == 0U) {
        return 0U;
    }

    if (x86_64_block_write_sector(liamfs_device_id, LIAMFS_SUPERBLOCK_LBA, liamfs_scratch) == 0U) {
        return 0U;
    }

    liamfs_state.primary_superblock_repaired = 1U;
    return x86_64_block_read_sector(liamfs_device_id, LIAMFS_SUPERBLOCK_LBA, liamfs_sector);
}

static u32 refresh_backup_superblock_state(void)
{
    if (x86_64_block_read_sector(liamfs_device_id, LIAMFS_SUPERBLOCK_BACKUP_LBA, liamfs_scratch) == 0U) {
        return 0U;
    }

    liamfs_state.backup_superblock_valid = valid_superblock(liamfs_scratch);
    if (liamfs_state.backup_superblock_valid != 0U) {
        return 1U;
    }

    if (write_superblock_pair() == 0U ||
        x86_64_block_read_sector(liamfs_device_id, LIAMFS_SUPERBLOCK_BACKUP_LBA, liamfs_scratch) == 0U) {
        return 0U;
    }

    liamfs_state.backup_superblock_valid = valid_superblock(liamfs_scratch);
    return liamfs_state.backup_superblock_valid;
}

static u32 inode_record_valid(u32 inode, const u8 *record)
{
    u32 used = read_u32(record, LIAMFS_INODE_USED);
    if (used == 0U) return inode != LIAMFS_ROOT_INODE;
    u32 type = read_u32(record, LIAMFS_INODE_TYPE);
    u32 size = read_u32(record, LIAMFS_INODE_SIZE);
    const char *name = (const char *)(record + LIAMFS_INODE_NAME);
    if (used != 1U || read_u64(record, LIAMFS_INODE_DATA_LBA) != inode_data_lba(inode) ||
        (type != LIAMFS_TYPE_FILE && type != LIAMFS_TYPE_DIRECTORY) ||
        size > X86_64_BLOCK_SECTOR_SIZE || (type == LIAMFS_TYPE_DIRECTORY && size != 0U))
        return 0U;
    if (inode == LIAMFS_ROOT_INODE)
        return type == LIAMFS_TYPE_DIRECTORY && name[0] == '/' && name[1] == 0;
    return valid_name(name);
}

/* Visit every reachable directory once. No recursion, hard links or cycles;
 * every allocated non-root inode must have exactly one directory entry. */
static u32 fsck_tree(u32 *referenced)
{
    u32 queue[LIAMFS_INODE_COUNT];
    u32 head = 0U, tail = 1U;
    queue[0] = LIAMFS_ROOT_INODE;
    referenced[LIAMFS_ROOT_INODE] = 1U;
    while (head < tail) {
        u32 directory = queue[head++];
        u64 directory_lba = 0ULL;
        if (!read_directory_data(directory, liamfs_scratch, &directory_lba)) return 0U;
        for (u32 i = 0; i < LIAMFS_DIR_ENTRIES; ++i) {
            u32 offset = i * LIAMFS_DIR_ENTRY_BYTES;
            u32 used = read_u32(liamfs_scratch, offset + LIAMFS_DIR_USED);
            if (used == 0U) continue;
            u32 inode = read_u32(liamfs_scratch, offset + LIAMFS_DIR_INODE);
            u32 type = read_u32(liamfs_scratch, offset + LIAMFS_DIR_TYPE);
            const char *name = (const char *)(liamfs_scratch + offset + LIAMFS_DIR_NAME);
            if (used != 1U || inode >= LIAMFS_INODE_COUNT || referenced[inode] ||
                !valid_name(name) ||
                !read_inode(inode, liamfs_sector) ||
                !inode_record_valid(inode, liamfs_sector) ||
                read_u32(liamfs_sector, LIAMFS_INODE_USED) != 1U ||
                read_u32(liamfs_sector, LIAMFS_INODE_TYPE) != type ||
                !names_equal(name, liamfs_sector + LIAMFS_INODE_NAME)) return 0U;
            for (u32 j = 0; j < i; ++j) {
                u32 previous = j * LIAMFS_DIR_ENTRY_BYTES;
                if (read_u32(liamfs_scratch, previous + LIAMFS_DIR_USED) != 0U &&
                    names_equal(name, liamfs_scratch + previous + LIAMFS_DIR_NAME)) return 0U;
            }
            referenced[inode] = 1U;
            if (type == LIAMFS_TYPE_DIRECTORY) {
                if (tail >= LIAMFS_INODE_COUNT) return 0U;
                queue[tail++] = inode;
            }
        }
    }
    return 1U;
}

static void run_fsck(void)
{
    u32 referenced[LIAMFS_INODE_COUNT] = {0};
    liamfs_state.fsck_superblock_ok =
        liamfs_state.superblock_valid && liamfs_state.backup_superblock_valid;
    liamfs_state.fsck_inode_table_ok = 1U;
    for (u32 i = 0; i < LIAMFS_INODE_COUNT; ++i) {
        if (!read_inode(i, liamfs_sector) || !inode_record_valid(i, liamfs_sector)) {
            liamfs_state.fsck_inode_table_ok = 0U;
            break;
        }
    }
    liamfs_state.fsck_root_directory_ok =
        read_inode(LIAMFS_ROOT_INODE, liamfs_sector) &&
        inode_record_valid(LIAMFS_ROOT_INODE, liamfs_sector);
    liamfs_state.fsck_directory_entries_ok =
        liamfs_state.fsck_inode_table_ok && liamfs_state.fsck_root_directory_ok &&
        fsck_tree(referenced);
    liamfs_state.fsck_orphan_scan_ok = liamfs_state.fsck_directory_entries_ok;
    for (u32 i = 1U; i < LIAMFS_INODE_COUNT; ++i) {
        if (!read_inode(i, liamfs_sector) ||
            (read_u32(liamfs_sector, LIAMFS_INODE_USED) != 0U && !referenced[i])) {
            liamfs_state.fsck_orphan_scan_ok = 0U;
            break;
        }
    }
    liamfs_state.fsck_ok = liamfs_state.fsck_superblock_ok &&
        liamfs_state.fsck_inode_table_ok && liamfs_state.fsck_root_directory_ok &&
        liamfs_state.fsck_directory_entries_ok && liamfs_state.fsck_orphan_scan_ok;
    liamfs_state.repair_ready = liamfs_state.backup_superblock_valid && liamfs_state.fsck_ok;
    if (!liamfs_state.fsck_ok) liamfs_state.mounted = 0U;
}

/* Never interpret an unknown or unreadable volume as a blank filesystem. */
static u32 format_region_is_blank(void)
{
    if (x86_64_block_read_sector(liamfs_device_id, 0ULL, liamfs_scratch) == 0U) {
        return 0U;
    }
    for (u32 i = 0U; i < X86_64_BLOCK_SECTOR_SIZE; ++i) {
        if (liamfs_scratch[i] != 0U) {
            return 0U;
        }
    }

    for (u64 lba = LIAMFS_SUPERBLOCK_BACKUP_LBA;
         lba < LIAMFS_DATA_START_LBA + LIAMFS_INODE_COUNT; ++lba) {
        if (x86_64_block_read_sector(liamfs_device_id, lba, liamfs_scratch) == 0U) {
            return 0U;
        }
        for (u32 i = 0U; i < X86_64_BLOCK_SECTOR_SIZE; ++i) {
            if (liamfs_scratch[i] != 0U) {
                return 0U;
            }
        }
    }
    return 1U;
}

static void reset_mount(u32 block_device_id)
{
    clear_bytes(&liamfs_state, sizeof(liamfs_state));
    liamfs_state.initialized = 1U;
    liamfs_device_id = block_device_id;
}

static u32 validate_existing(u32 read_only)
{
    liamfs_state.read_only = read_only;
    liamfs_state.mounted = 0U;
    liamfs_state.block_ready =
        x86_64_block_read_sector(liamfs_device_id, LIAMFS_SUPERBLOCK_LBA, liamfs_sector);
    if (!liamfs_state.block_ready) return 0U;
    liamfs_state.superblock_valid = valid_superblock(liamfs_sector);
    liamfs_state.backup_superblock_valid =
        x86_64_block_read_sector(liamfs_device_id, LIAMFS_SUPERBLOCK_BACKUP_LBA, liamfs_scratch) &&
        valid_superblock(liamfs_scratch);
    if (!liamfs_state.superblock_valid || !liamfs_state.backup_superblock_valid) return 0U;
    liamfs_state.version = LIAMFS_VERSION;
    liamfs_state.block_size = X86_64_BLOCK_SECTOR_SIZE;
    liamfs_state.inode_count = LIAMFS_INODE_COUNT;
    run_fsck();
    liamfs_state.root_inode_ready = liamfs_state.fsck_root_directory_ok;
    liamfs_state.mounted = liamfs_state.fsck_ok;
    return liamfs_state.mounted;
}

u32 x86_64_liamfs_mount_read_only(u32 block_device_id)
{
    reset_mount(block_device_id);
    return validate_existing(1U);
}

#ifdef LIAM_ENABLE_HOST_STAGING
u32 x86_64_liamfs_mount_staging(u32 block_device_id)
{
    u64 count;
    u32 writable;
    reset_mount(block_device_id);
    if (!x86_64_block_device_geometry(block_device_id,&count,&writable) ||
        !writable || count!=X86_64_ROOT_SNAPSHOT_SECTORS) return 0;
    return validate_existing(0U);
}
#endif

u32 x86_64_liamfs_provision_blank(u32 block_device_id)
{
    reset_mount(block_device_id);
    liamfs_state.read_only = 1U;
    if (!format_region_is_blank() || !format_filesystem()) return 0U;
    liamfs_state.formatted = 1U;
    return validate_existing(0U);
}

/* Legacy disposable-VM test only: repair/format are never part of a normal mount. */
static u32 mount_filesystem(u32 block_device_id)
{
    reset_mount(block_device_id);
    if (validate_existing(0U)) return 1U;
    if (!liamfs_state.superblock_valid && !liamfs_state.backup_superblock_valid)
        return x86_64_liamfs_provision_blank(block_device_id);
    if (!liamfs_state.superblock_valid && !repair_primary_superblock_from_backup())
        return 0U;
    if (!liamfs_state.backup_superblock_valid && !refresh_backup_superblock_state())
        return 0U;
    return validate_existing(0U);
}

u32 x86_64_liamfs_create_file(const char *name)
{
    u32 parent_inode = 0U;
    u32 inode = 0U;
    char basename[LIAMFS_NAME_BYTES];

    if ((liamfs_state.read_only != 0U) ||
        (liamfs_state.mounted == 0U) ||
        (resolve_parent_path(name, &parent_inode, basename) == 0U) ||
        (find_entry_in_directory(parent_inode, basename, (u32 *)0, (u32 *)0, (u32 *)0) != 0U) ||
        (find_free_inode(&inode) == 0U)) {
        return 0U;
    }

    build_inode(liamfs_sector, LIAMFS_TYPE_FILE, 0U, inode_data_lba(inode), basename);
    if (write_inode(inode, liamfs_sector) == 0U) {
        return 0U;
    }

    clear_bytes(liamfs_sector, X86_64_BLOCK_SECTOR_SIZE);
    if (x86_64_block_write_sector(liamfs_device_id, inode_data_lba(inode), liamfs_sector) == 0U) {
        return 0U;
    }

    return add_directory_entry(parent_inode, basename, inode, LIAMFS_TYPE_FILE);
}

u32 x86_64_liamfs_write_file(const char *name, const void *data, u32 size)
{
    u32 inode = 0U;
    u32 type = 0U;
    if ((liamfs_state.read_only != 0U) ||
        (liamfs_state.mounted == 0U) || (data == (const void *)0) ||
        (size > X86_64_BLOCK_SECTOR_SIZE) ||
        (resolve_path(name, &inode, &type) == 0U) ||
        (type != LIAMFS_TYPE_FILE) ||
        (read_inode(inode, liamfs_sector) == 0U) ||
        !inode_record_valid(inode, liamfs_sector)) {
        return 0U;
    }

    clear_bytes(liamfs_scratch, X86_64_BLOCK_SECTOR_SIZE);
    copy_bytes(liamfs_scratch, data, size);
    if (x86_64_block_write_sector(liamfs_device_id, read_u64(liamfs_sector, LIAMFS_INODE_DATA_LBA), liamfs_scratch) == 0U) {
        return 0U;
    }

    write_u32(liamfs_sector, LIAMFS_INODE_SIZE, size);
    return write_inode(inode, liamfs_sector);
}

u32 x86_64_liamfs_read_file(const char *name, void *buffer, u32 buffer_size, u32 *bytes_read)
{
    u32 inode = 0U;
    u32 type = 0U;
    if ((liamfs_state.mounted == 0U) || (buffer == (void *)0) ||
        (bytes_read == (u32 *)0) ||
        (resolve_path(name, &inode, &type) == 0U) ||
        (type != LIAMFS_TYPE_FILE) ||
        (read_inode(inode, liamfs_sector) == 0U)) {
        return 0U;
    }

    u32 size = read_u32(liamfs_sector, LIAMFS_INODE_SIZE);
    if (!inode_record_valid(inode, liamfs_sector) || size > X86_64_BLOCK_SECTOR_SIZE || size > buffer_size) {
        return 0U;
    }

    if (x86_64_block_read_sector(liamfs_device_id, read_u64(liamfs_sector, LIAMFS_INODE_DATA_LBA), liamfs_scratch) == 0U) {
        return 0U;
    }

    copy_bytes(buffer, liamfs_scratch, size);
    *bytes_read = size;
    return 1U;
}

u32 x86_64_liamfs_delete(const char *name)
{
    u32 parent_inode = 0U;
    u32 inode = 0U;
    u32 type = 0U;
    char basename[LIAMFS_NAME_BYTES];

    if ((liamfs_state.read_only != 0U) ||
        (liamfs_state.mounted == 0U) ||
        (resolve_parent_path(name, &parent_inode, basename) == 0U) ||
        (clear_directory_entry(parent_inode, basename, &inode, &type) == 0U)) {
        return 0U;
    }

    if ((type == LIAMFS_TYPE_DIRECTORY) && (directory_empty(inode) == 0U)) {
        (void)add_directory_entry(parent_inode, basename, inode, type);
        return 0U;
    }

    clear_bytes(liamfs_sector, X86_64_BLOCK_SECTOR_SIZE);
    if (x86_64_block_write_sector(liamfs_device_id, inode_data_lba(inode), liamfs_sector) == 0U) {
        return 0U;
    }
    return write_inode(inode, liamfs_sector);
}

u32 x86_64_liamfs_create_directory(const char *name)
{
    u32 parent_inode = 0U;
    u32 inode = 0U;
    char basename[LIAMFS_NAME_BYTES];

    if ((liamfs_state.read_only != 0U) ||
        (liamfs_state.mounted == 0U) ||
        (resolve_parent_path(name, &parent_inode, basename) == 0U) ||
        (find_entry_in_directory(parent_inode, basename, (u32 *)0, (u32 *)0, (u32 *)0) != 0U) ||
        (find_free_inode(&inode) == 0U)) {
        return 0U;
    }

    build_inode(liamfs_sector, LIAMFS_TYPE_DIRECTORY, 0U, inode_data_lba(inode), basename);
    if (write_inode(inode, liamfs_sector) == 0U) {
        return 0U;
    }

    clear_bytes(liamfs_sector, X86_64_BLOCK_SECTOR_SIZE);
    if (x86_64_block_write_sector(liamfs_device_id, inode_data_lba(inode), liamfs_sector) == 0U) {
        return 0U;
    }

    return add_directory_entry(parent_inode, basename, inode, LIAMFS_TYPE_DIRECTORY);
}

u32 x86_64_liamfs_ensure_directory(const char *name)
{
    u32 inode = 0U;
    u32 type = 0U;
    if (liamfs_state.mounted == 0U) return 0U;
    if (resolve_path(name, &inode, &type) != 0U) {
        return (type == LIAMFS_TYPE_DIRECTORY) ? 1U : 0U;
    }
    return x86_64_liamfs_create_directory(name);
}

u32 x86_64_liamfs_ensure_file(const char *name, const void *data, u32 size)
{
    u32 existing_size = 0U;
    if (x86_64_liamfs_file_size(name, &existing_size) == 0U) {
        if (x86_64_liamfs_create_file(name) == 0U) {
            return 0U;
        }
    }
    return x86_64_liamfs_write_file(name, data, size);
}

u32 x86_64_liamfs_directory_contains(const char *name)
{
    u32 inode = 0U;
    u32 type = 0U;
    return liamfs_state.mounted && resolve_path(name, &inode, &type);
}

u32 x86_64_liamfs_file_size(const char *name, u32 *size_out)
{
    u32 inode = 0U;
    u32 type = 0U;
    if ((liamfs_state.mounted == 0U) || (size_out == (u32 *)0) ||
        (resolve_path(name, &inode, &type) == 0U) ||
        (type != LIAMFS_TYPE_FILE) ||
        (read_inode(inode, liamfs_sector) == 0U)) {
        return 0U;
    }

    if (!inode_record_valid(inode, liamfs_sector)) return 0U;
    *size_out = read_u32(liamfs_sector, LIAMFS_INODE_SIZE);
    return 1U;
}

static u32 buffer_matches(const u8 *left, const u8 *right, u32 size)
{
    for (u32 i = 0U; i < size; ++i) {
        if (left[i] != right[i]) {
            return 0U;
        }
    }
    return 1U;
}

static void run_smoke(void)
{
    static const u8 smoke_data[] = "liamfs smoke data";
    static const u8 nested_data[] = "desktop.session=/bin/sessiond\n";
    static const u8 home_data[] = "hello home\n";
    u32 bytes_read = 0U;

    liamfs_state.directory_create_ok = x86_64_liamfs_ensure_directory("etc");
    liamfs_state.directory_list_ok = x86_64_liamfs_directory_contains("etc");
    liamfs_state.file_create_ok = x86_64_liamfs_create_file("smoke.txt");
    liamfs_state.file_write_ok =
        x86_64_liamfs_write_file("smoke.txt", smoke_data, (u32)(sizeof(smoke_data) - 1U));
    clear_bytes(liamfs_scratch, X86_64_BLOCK_SECTOR_SIZE);
    liamfs_state.file_read_ok =
        ((x86_64_liamfs_read_file("smoke.txt", liamfs_scratch,
                                  X86_64_BLOCK_SECTOR_SIZE, &bytes_read) != 0U) &&
         (bytes_read == (u32)(sizeof(smoke_data) - 1U)) &&
         (buffer_matches(liamfs_scratch, smoke_data, bytes_read) != 0U)) ? 1U : 0U;
    liamfs_state.file_delete_ok =
        ((x86_64_liamfs_delete("smoke.txt") != 0U) &&
         (x86_64_liamfs_directory_contains("smoke.txt") == 0U)) ? 1U : 0U;

    liamfs_state.nested_directory_ok = x86_64_liamfs_ensure_directory("etc/desktop");
    liamfs_state.nested_file_ok =
        x86_64_liamfs_ensure_file("etc/desktop/session.conf",
                                  nested_data,
                                  (u32)(sizeof(nested_data) - 1U));
    clear_bytes(liamfs_scratch, X86_64_BLOCK_SECTOR_SIZE);
    liamfs_state.nested_file_read_ok =
        ((x86_64_liamfs_read_file("etc/desktop/session.conf", liamfs_scratch,
                                  X86_64_BLOCK_SECTOR_SIZE, &bytes_read) != 0U) &&
         (bytes_read == (u32)(sizeof(nested_data) - 1U)) &&
         (buffer_matches(liamfs_scratch, nested_data, bytes_read) != 0U)) ? 1U : 0U;

    liamfs_state.nonempty_directory_reject_ok =
        ((x86_64_liamfs_ensure_directory("home") != 0U) &&
         (x86_64_liamfs_ensure_file("home/readme.txt", home_data,
                                    (u32)(sizeof(home_data) - 1U)) != 0U) &&
         (x86_64_liamfs_delete("home") == 0U) &&
         (x86_64_liamfs_delete("home/readme.txt") != 0U) &&
         (x86_64_liamfs_delete("home") != 0U)) ? 1U : 0U;

    liamfs_state.integrity_ok =
        ((x86_64_liamfs_delete("etc/desktop/session.conf") != 0U) &&
         (x86_64_liamfs_delete("etc/desktop") != 0U) &&
         (x86_64_liamfs_directory_contains("etc") != 0U) &&
         (x86_64_liamfs_directory_contains("etc/desktop") == 0U)) ? 1U : 0U;

    run_fsck();

    liamfs_state.smoke_ok =
        ((liamfs_state.mounted != 0U) &&
         (liamfs_state.superblock_valid != 0U) &&
         (liamfs_state.repair_ready != 0U) &&
         (liamfs_state.root_inode_ready != 0U) &&
         (liamfs_state.directory_create_ok != 0U) &&
         (liamfs_state.directory_list_ok != 0U) &&
         (liamfs_state.file_create_ok != 0U) &&
         (liamfs_state.file_write_ok != 0U) &&
         (liamfs_state.file_read_ok != 0U) &&
         (liamfs_state.file_delete_ok != 0U) &&
         (liamfs_state.nested_directory_ok != 0U) &&
         (liamfs_state.nested_file_ok != 0U) &&
         (liamfs_state.nested_file_read_ok != 0U) &&
         (liamfs_state.nonempty_directory_reject_ok != 0U) &&
         (liamfs_state.integrity_ok != 0U)) ? 1U : 0U;
}

void x86_64_liamfs_mount_and_smoke(struct x86_64_liamfs_state *state, u32 block_device_id,
                                   u32 disposable_smoke)
{
    clear_bytes(&liamfs_state, sizeof(liamfs_state));
    liamfs_state.initialized = 1U;
    if (disposable_smoke != 0U && mount_filesystem(block_device_id) != 0U) {
        run_smoke();
    }

    if (state != &liamfs_state) {
        *state = liamfs_state;
    }
}

const struct x86_64_liamfs_state *x86_64_liamfs_get_state(void)
{
    return &liamfs_state;
}
