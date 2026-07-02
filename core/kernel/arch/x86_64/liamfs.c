#include "liamfs.h"
#include "block.h"

#define LIAMFS_MAGIC 0x4C46534DU
#define LIAMFS_VERSION 1U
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
    u32 length = string_len_limited(name, LIAMFS_NAME_BYTES);
    return ((length != 0U) && (length < LIAMFS_NAME_BYTES)) ? 1U : 0U;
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

static u32 find_root_entry(const char *name, u8 *root_dir, u32 *entry_index)
{
    for (u32 i = 0U; i < LIAMFS_DIR_ENTRIES; ++i) {
        u32 offset = i * LIAMFS_DIR_ENTRY_BYTES;
        if ((read_u32(root_dir, offset + LIAMFS_DIR_USED) != 0U) &&
            (names_equal(name, &root_dir[offset + LIAMFS_DIR_NAME]) != 0U)) {
            *entry_index = i;
            return 1U;
        }
    }

    return 0U;
}

static u32 find_free_root_entry(u8 *root_dir, u32 *entry_index)
{
    for (u32 i = 0U; i < LIAMFS_DIR_ENTRIES; ++i) {
        u32 offset = i * LIAMFS_DIR_ENTRY_BYTES;
        if (read_u32(root_dir, offset + LIAMFS_DIR_USED) == 0U) {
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

static u32 write_root_entry(u8 *root_dir, u32 entry_index, u32 inode, u32 type, const char *name)
{
    u32 offset = entry_index * LIAMFS_DIR_ENTRY_BYTES;
    write_u32(root_dir, offset + LIAMFS_DIR_USED, 1U);
    write_u32(root_dir, offset + LIAMFS_DIR_INODE, inode);
    write_u32(root_dir, offset + LIAMFS_DIR_TYPE, type);
    write_name(&root_dir[offset + LIAMFS_DIR_NAME], name);
    return x86_64_block_write_sector(liamfs_device_id, LIAMFS_DATA_START_LBA, root_dir);
}

static u32 add_root_entry(const char *name, u32 inode, u32 type)
{
    u32 entry_index = 0U;
    if (x86_64_block_read_sector(liamfs_device_id, LIAMFS_DATA_START_LBA, liamfs_sector) == 0U) {
        return 0U;
    }
    if (find_root_entry(name, liamfs_sector, &entry_index) != 0U) {
        return 0U;
    }
    if (find_free_root_entry(liamfs_sector, &entry_index) == 0U) {
        return 0U;
    }
    return write_root_entry(liamfs_sector, entry_index, inode, type, name);
}

static u32 clear_root_entry(const char *name, u32 *inode)
{
    u32 entry_index = 0U;
    if (x86_64_block_read_sector(liamfs_device_id, LIAMFS_DATA_START_LBA, liamfs_sector) == 0U) {
        return 0U;
    }
    if (find_root_entry(name, liamfs_sector, &entry_index) == 0U) {
        return 0U;
    }

    u32 offset = entry_index * LIAMFS_DIR_ENTRY_BYTES;
    *inode = read_u32(liamfs_sector, offset + LIAMFS_DIR_INODE);
    clear_bytes(&liamfs_sector[offset], LIAMFS_DIR_ENTRY_BYTES);
    return x86_64_block_write_sector(liamfs_device_id, LIAMFS_DATA_START_LBA, liamfs_sector);
}

static u32 format_filesystem(void)
{
    clear_bytes(liamfs_sector, X86_64_BLOCK_SECTOR_SIZE);
    write_u32(liamfs_sector, LIAMFS_SUPER_MAGIC, LIAMFS_MAGIC);
    write_u32(liamfs_sector, LIAMFS_SUPER_VERSION, LIAMFS_VERSION);
    write_u32(liamfs_sector, LIAMFS_SUPER_BLOCK_SIZE, X86_64_BLOCK_SECTOR_SIZE);
    write_u32(liamfs_sector, LIAMFS_SUPER_INODE_COUNT, LIAMFS_INODE_COUNT);
    write_u32(liamfs_sector, LIAMFS_SUPER_ROOT_INODE, LIAMFS_ROOT_INODE);
    write_u64(liamfs_sector, LIAMFS_SUPER_INODE_TABLE_LBA, LIAMFS_INODE_TABLE_LBA);
    write_u64(liamfs_sector, LIAMFS_SUPER_DATA_START_LBA, LIAMFS_DATA_START_LBA);
    if (x86_64_block_write_sector(liamfs_device_id, LIAMFS_SUPERBLOCK_LBA, liamfs_sector) == 0U) {
        return 0U;
    }

    clear_bytes(liamfs_sector, X86_64_BLOCK_SECTOR_SIZE);
    for (u32 i = 0U; i < LIAMFS_INODE_COUNT; ++i) {
        if (write_inode(i, liamfs_sector) == 0U) {
            return 0U;
        }
    }

    build_inode(liamfs_sector, LIAMFS_TYPE_DIRECTORY, 0U, LIAMFS_DATA_START_LBA, "/");
    if (write_inode(LIAMFS_ROOT_INODE, liamfs_sector) == 0U) {
        return 0U;
    }

    clear_bytes(liamfs_sector, X86_64_BLOCK_SECTOR_SIZE);
    return x86_64_block_write_sector(liamfs_device_id, LIAMFS_DATA_START_LBA, liamfs_sector);
}

static u32 mount_filesystem(u32 block_device_id)
{
    liamfs_device_id = block_device_id;
    liamfs_state.block_ready = x86_64_block_get_state()->driver_ready;
    if (liamfs_state.block_ready == 0U) {
        return 0U;
    }

    if (x86_64_block_read_sector(liamfs_device_id, LIAMFS_SUPERBLOCK_LBA, liamfs_sector) == 0U) {
        return 0U;
    }

    if (valid_superblock(liamfs_sector) == 0U) {
        if (format_filesystem() == 0U) {
            return 0U;
        }
        liamfs_state.formatted = 1U;
        if (x86_64_block_read_sector(liamfs_device_id, LIAMFS_SUPERBLOCK_LBA, liamfs_sector) == 0U) {
            return 0U;
        }
    }

    liamfs_state.superblock_valid = valid_superblock(liamfs_sector);
    liamfs_state.version = read_u32(liamfs_sector, LIAMFS_SUPER_VERSION);
    liamfs_state.block_size = read_u32(liamfs_sector, LIAMFS_SUPER_BLOCK_SIZE);
    liamfs_state.inode_count = read_u32(liamfs_sector, LIAMFS_SUPER_INODE_COUNT);
    if (liamfs_state.superblock_valid == 0U) {
        return 0U;
    }

    if (read_inode(LIAMFS_ROOT_INODE, liamfs_sector) == 0U) {
        return 0U;
    }
    liamfs_state.root_inode_ready =
        ((read_u32(liamfs_sector, LIAMFS_INODE_USED) != 0U) &&
         (read_u32(liamfs_sector, LIAMFS_INODE_TYPE) == LIAMFS_TYPE_DIRECTORY) &&
         (read_u64(liamfs_sector, LIAMFS_INODE_DATA_LBA) == LIAMFS_DATA_START_LBA)) ? 1U : 0U;
    liamfs_state.mounted = liamfs_state.root_inode_ready;
    return liamfs_state.mounted;
}

u32 x86_64_liamfs_create_file(const char *name)
{
    u32 inode = 0U;
    if ((liamfs_state.mounted == 0U) || (valid_name(name) == 0U) ||
        (find_free_inode(&inode) == 0U)) {
        return 0U;
    }

    build_inode(liamfs_sector, LIAMFS_TYPE_FILE, 0U, inode_data_lba(inode), name);
    if (write_inode(inode, liamfs_sector) == 0U) {
        return 0U;
    }

    clear_bytes(liamfs_sector, X86_64_BLOCK_SECTOR_SIZE);
    if (x86_64_block_write_sector(liamfs_device_id, inode_data_lba(inode), liamfs_sector) == 0U) {
        return 0U;
    }

    return add_root_entry(name, inode, LIAMFS_TYPE_FILE);
}

u32 x86_64_liamfs_write_file(const char *name, const void *data, u32 size)
{
    u32 entry_index = 0U;
    if ((liamfs_state.mounted == 0U) || (data == (const void *)0) ||
        (size > X86_64_BLOCK_SECTOR_SIZE) ||
        (x86_64_block_read_sector(liamfs_device_id, LIAMFS_DATA_START_LBA, liamfs_sector) == 0U) ||
        (find_root_entry(name, liamfs_sector, &entry_index) == 0U)) {
        return 0U;
    }

    u32 entry_offset = entry_index * LIAMFS_DIR_ENTRY_BYTES;
    u32 inode = read_u32(liamfs_sector, entry_offset + LIAMFS_DIR_INODE);
    if ((read_u32(liamfs_sector, entry_offset + LIAMFS_DIR_TYPE) != LIAMFS_TYPE_FILE) ||
        (read_inode(inode, liamfs_sector) == 0U)) {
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
    u32 entry_index = 0U;
    if ((liamfs_state.mounted == 0U) || (buffer == (void *)0) ||
        (bytes_read == (u32 *)0) ||
        (x86_64_block_read_sector(liamfs_device_id, LIAMFS_DATA_START_LBA, liamfs_sector) == 0U) ||
        (find_root_entry(name, liamfs_sector, &entry_index) == 0U)) {
        return 0U;
    }

    u32 entry_offset = entry_index * LIAMFS_DIR_ENTRY_BYTES;
    u32 inode = read_u32(liamfs_sector, entry_offset + LIAMFS_DIR_INODE);
    if ((read_u32(liamfs_sector, entry_offset + LIAMFS_DIR_TYPE) != LIAMFS_TYPE_FILE) ||
        (read_inode(inode, liamfs_sector) == 0U)) {
        return 0U;
    }

    u32 size = read_u32(liamfs_sector, LIAMFS_INODE_SIZE);
    if (size > buffer_size) {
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
    u32 inode = 0U;
    if ((liamfs_state.mounted == 0U) || (clear_root_entry(name, &inode) == 0U)) {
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
    u32 inode = 0U;
    if ((liamfs_state.mounted == 0U) || (valid_name(name) == 0U) ||
        (find_free_inode(&inode) == 0U)) {
        return 0U;
    }

    build_inode(liamfs_sector, LIAMFS_TYPE_DIRECTORY, 0U, inode_data_lba(inode), name);
    if (write_inode(inode, liamfs_sector) == 0U) {
        return 0U;
    }

    clear_bytes(liamfs_sector, X86_64_BLOCK_SECTOR_SIZE);
    if (x86_64_block_write_sector(liamfs_device_id, inode_data_lba(inode), liamfs_sector) == 0U) {
        return 0U;
    }

    return add_root_entry(name, inode, LIAMFS_TYPE_DIRECTORY);
}

u32 x86_64_liamfs_ensure_directory(const char *name)
{
    if (x86_64_liamfs_directory_contains(name) != 0U) {
        return 1U;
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
    u32 entry_index = 0U;
    if ((liamfs_state.mounted == 0U) ||
        (x86_64_block_read_sector(liamfs_device_id, LIAMFS_DATA_START_LBA, liamfs_sector) == 0U)) {
        return 0U;
    }

    return find_root_entry(name, liamfs_sector, &entry_index);
}

u32 x86_64_liamfs_file_size(const char *name, u32 *size_out)
{
    u32 entry_index = 0U;
    if ((liamfs_state.mounted == 0U) || (size_out == (u32 *)0) ||
        (x86_64_block_read_sector(liamfs_device_id, LIAMFS_DATA_START_LBA, liamfs_sector) == 0U) ||
        (find_root_entry(name, liamfs_sector, &entry_index) == 0U)) {
        return 0U;
    }

    u32 entry_offset = entry_index * LIAMFS_DIR_ENTRY_BYTES;
    u32 inode = read_u32(liamfs_sector, entry_offset + LIAMFS_DIR_INODE);
    if ((read_u32(liamfs_sector, entry_offset + LIAMFS_DIR_TYPE) != LIAMFS_TYPE_FILE) ||
        (read_inode(inode, liamfs_sector) == 0U)) {
        return 0U;
    }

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
    u32 bytes_read = 0U;

    liamfs_state.directory_create_ok = x86_64_liamfs_create_directory("etc");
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
    liamfs_state.smoke_ok =
        ((liamfs_state.mounted != 0U) &&
         (liamfs_state.superblock_valid != 0U) &&
         (liamfs_state.root_inode_ready != 0U) &&
         (liamfs_state.directory_create_ok != 0U) &&
         (liamfs_state.directory_list_ok != 0U) &&
         (liamfs_state.file_create_ok != 0U) &&
         (liamfs_state.file_write_ok != 0U) &&
         (liamfs_state.file_read_ok != 0U) &&
         (liamfs_state.file_delete_ok != 0U)) ? 1U : 0U;
}

void x86_64_liamfs_mount_and_smoke(struct x86_64_liamfs_state *state, u32 block_device_id)
{
    clear_bytes(&liamfs_state, sizeof(liamfs_state));
    liamfs_state.initialized = 1U;
    if (mount_filesystem(block_device_id) != 0U) {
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
