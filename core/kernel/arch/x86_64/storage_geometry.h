#ifndef LIAM_OS_X86_64_STORAGE_GEOMETRY_H
#define LIAM_OS_X86_64_STORAGE_GEOMETRY_H
#include "types.h"

/* Accept only supported 512-byte logical sectors, no separate metadata. */
u32 x86_64_ata_flush_ext_supported(const u8 *identify, usize size);
u64 x86_64_ata_identify_sectors(const u8 *identify, usize size);
u64 x86_64_nvme_identify_sectors(const u8 *identify, usize size);
#endif
