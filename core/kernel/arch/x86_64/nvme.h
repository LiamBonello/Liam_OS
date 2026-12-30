#ifndef LIAM_OS_X86_64_NVME_H
#define LIAM_OS_X86_64_NVME_H

#include "storage_hw.h"
#include "types.h"

struct x86_64_nvme_state {
    u32 initialized;
    u32 diagnostic_writes_allowed;
    u32 controller_found;
    u32 mmio_mapped;
    u32 registers_ready;
    u32 controller_ready_before;
    u32 admin_queue_entries;
    u32 io_queue_entries;
    u64 admin_sq_page;
    u64 admin_cq_page;
    u64 io_sq_page;
    u64 io_cq_page;
    u64 identify_page;
    u64 dma_page;
    u32 queues_allocated;
    u32 controller_disabled;
    u32 interrupts_masked;
    u32 admin_queues_programmed;
    u32 controller_enabled;
    u32 admin_queue_ready;
    u32 identify_controller_issued;
    u32 identify_controller_completed;
    u32 identify_namespace_issued;
    u32 identify_namespace_completed;
    u32 namespace_id;
    u64 namespace_sectors;
    u32 namespace_block_bytes;
    u32 namespace_ready;
    u32 io_completion_queue_created;
    u32 io_submission_queue_created;
    u32 io_queues_ready;
    u32 read_command_issued;
    u32 read_command_completed;
    u32 read_sector_ready;
    u32 read_error;
    u32 write_command_issued;
    u32 write_command_completed;
    u32 write_sector_ready;
    u32 write_error;
    u32 write_readback_ready;
    u32 write_pattern_ok;
    u32 block_device_registered;
    u32 driver_ready;
};

void x86_64_nvme_probe(struct x86_64_nvme_state *state,
                       const struct x86_64_storage_hw_state *storage,
                       u32 storage_mode);
void x86_64_nvme_publish_state(const struct x86_64_nvme_state *state);
const struct x86_64_nvme_state *x86_64_nvme_get_state(void);
u32 x86_64_nvme_read_sector(struct x86_64_nvme_state *state,
                            u64 lba,
                            void *buffer);
u32 x86_64_nvme_flush(struct x86_64_nvme_state *state);
u32 x86_64_nvme_write_sector(struct x86_64_nvme_state *state,
                             u64 lba,
                             const void *buffer);

#endif
