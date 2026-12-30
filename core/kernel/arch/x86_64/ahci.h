#ifndef LIAM_OS_X86_64_AHCI_H
#define LIAM_OS_X86_64_AHCI_H

#include "storage_hw.h"
#include "types.h"

struct x86_64_ahci_state {
    u32 initialized;
    u32 diagnostic_writes_allowed;
    u32 controller_found;
    u32 bar_ready;
    u32 mmio_mapped;
    u32 hba_probe_safe;
    u32 hba_registers_read;
    u32 hba_ports_implemented;
    u32 hba_command_slots;
    u32 hba_64bit_capable;
    u32 hba_ncq_capable;
    u32 ports_scanned;
    u32 device_ports;
    u32 sata_device_ports;
    u32 atapi_device_ports;
    u32 first_device_port;
    u32 first_device_signature;
    u32 first_device_status;
    u64 sector_count;
    u32 flush_ext_supported;
    u32 command_buffers_allocated;
    u64 command_list_page;
    u64 received_fis_page;
    u64 command_table_page;
    u64 dma_buffer_page;
    u32 command_port_programmed;
    u32 command_list_bound;
    u32 received_fis_bound;
    u32 command_engine_stopped;
    u32 command_engine_started;
    u32 command_engine_ready;
    u32 read_slot_ready;
    u32 read_command_prepared;
    u32 read_command_issued;
    u32 read_command_completed;
    u32 read_sector_ready;
    u32 read_sector_zeroed;
    u32 read_error;
    u32 write_slot_ready;
    u32 write_command_prepared;
    u32 write_command_issued;
    u32 write_command_completed;
    u32 write_sector_ready;
    u32 write_error;
    u32 write_readback_ready;
    u32 write_pattern_ok;
    u32 driver_ready;
};

void x86_64_ahci_probe(struct x86_64_ahci_state *state,
                       const struct x86_64_storage_hw_state *storage,
                       u32 storage_mode);
void x86_64_ahci_publish_state(const struct x86_64_ahci_state *state);
const struct x86_64_ahci_state *x86_64_ahci_get_state(void);
u32 x86_64_ahci_read_sector(struct x86_64_ahci_state *state,
                            const struct x86_64_storage_hw_state *storage,
                            u64 lba,
                            void *buffer);
u32 x86_64_ahci_flush(struct x86_64_ahci_state *state, const struct x86_64_storage_hw_state *storage);
u32 x86_64_ahci_write_sector(struct x86_64_ahci_state *state,
                             const struct x86_64_storage_hw_state *storage,
                             u64 lba,
                             const void *buffer);

#endif
