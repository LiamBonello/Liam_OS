#ifndef LIAM_OS_X86_64_LIAMFS_H
#define LIAM_OS_X86_64_LIAMFS_H

#include "types.h"

struct x86_64_liamfs_state {
    u32 initialized;
    u32 block_ready;
    u32 formatted;
    u32 mounted;
    u32 read_only;
    u32 superblock_valid;
    u32 backup_superblock_valid;
    u32 backup_superblock_written;
    u32 primary_superblock_repaired;
    u32 version;
    u32 block_size;
    u32 inode_count;
    u32 root_inode_ready;
    u32 fsck_superblock_ok;
    u32 fsck_inode_table_ok;
    u32 fsck_root_directory_ok;
    u32 fsck_directory_entries_ok;
    u32 fsck_orphan_scan_ok;
    u32 fsck_ok;
    u32 repair_ready;
    u32 directory_create_ok;
    u32 directory_list_ok;
    u32 file_create_ok;
    u32 file_write_ok;
    u32 file_read_ok;
    u32 file_delete_ok;
    u32 nested_directory_ok;
    u32 nested_file_ok;
    u32 nested_file_read_ok;
    u32 nonempty_directory_reject_ok;
    u32 integrity_ok;
    u32 smoke_ok;
};

/* Provision only an explicitly selected, known disposable/isolated volume.
 * Mounting existing data is strictly read-only; never repairs or formats. */
u32 x86_64_liamfs_provision_blank(u32 block_device_id);
#ifdef LIAM_ENABLE_HOST_STAGING
/* Host-only staging RAM for a snapshot: never bind to a physical device. */
u32 x86_64_liamfs_mount_staging(u32 block_device_id);
#endif
u32 x86_64_liamfs_mount_read_only(u32 block_device_id);
void x86_64_liamfs_mount_and_smoke(struct x86_64_liamfs_state *state, u32 block_device_id,
                                   u32 disposable_smoke);
u32 x86_64_liamfs_create_file(const char *name);
u32 x86_64_liamfs_write_file(const char *name, const void *data, u32 size);
u32 x86_64_liamfs_read_file(const char *name, void *buffer, u32 buffer_size, u32 *bytes_read);
u32 x86_64_liamfs_delete(const char *name);
u32 x86_64_liamfs_create_directory(const char *name);
u32 x86_64_liamfs_ensure_directory(const char *name);
u32 x86_64_liamfs_ensure_file(const char *name, const void *data, u32 size);
u32 x86_64_liamfs_directory_contains(const char *name);
u32 x86_64_liamfs_file_size(const char *name, u32 *size_out);
const struct x86_64_liamfs_state *x86_64_liamfs_get_state(void);

#endif
