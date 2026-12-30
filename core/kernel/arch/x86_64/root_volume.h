#ifndef LIAM_OS_X86_64_ROOT_VOLUME_H
#define LIAM_OS_X86_64_ROOT_VOLUME_H

#include "gpt.h"

#define X86_64_LIAMFS_ROOT_TYPE_GUID "fa96ba3a-1410-4fb9-a3f0-3845ab23a796"
#define X86_64_LIAMFS_ROOT_SECTORS 32768ULL
#define X86_64_ROOT_VOLUME_DEVICE_ID 2U

/* Select exactly one validated GPT partition by its unique ID. Only
 * read-only parent devices (IDs 0/1) are eligible. No write callback exists. */
u32 x86_64_root_volume_mount_read_only(const u8 *unique_guid);

/* Generation of the fully verified read-only snapshot, zero if unmounted. */
u64 x86_64_root_volume_generation(void);

/* Inspect update journal on the same validated read-only parent as the root. */
u32 x86_64_root_volume_update_ready(void);

#endif
