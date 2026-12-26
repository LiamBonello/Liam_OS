#ifndef LIAM_OS_X86_64_STORAGE_HW_H
#define LIAM_OS_X86_64_STORAGE_HW_H

#include "pci.h"
#include "types.h"

struct x86_64_paging_builder_state;

#define X86_64_STORAGE_OFF 0U
#define X86_64_STORAGE_DISPOSABLE_SMOKE 1U
#define X86_64_STORAGE_INSTALLED_READ_ONLY 2U

struct x86_64_storage_hw_state {
    u32 initialized;
    u32 pci_ready;
    u32 pci_devices;
    u32 storage_controllers;
    u32 ahci_controllers;
    u32 nvme_controllers;
    u32 ahci_controller_found;
    u32 ahci_bar5_raw;
    u64 ahci_mmio_base;
    u64 ahci_mmio_virtual_address;
    u32 ahci_mmio_bar_ready;
    u32 ahci_mmio_mapped;
    u32 nvme_controller_found;
    u32 nvme_bar0_raw;
    u32 nvme_bar1_raw;
    u32 nvme_bar0_memory;
    u32 nvme_bar0_64bit;
    u32 nvme_memory_space_enabled;
    u32 nvme_bus_master_enabled;
    u64 nvme_mmio_base;
    u64 nvme_mmio_virtual_address;
    u32 nvme_mmio_bar_ready;
    u32 nvme_mmio_mapped;
    u32 nvme_registers_read;
    u64 nvme_cap;
    u32 nvme_version;
    u32 nvme_csts;
    u32 nvme_controller_ready;
    u32 nvme_discovery_ready;
    u32 block_driver_ready;
    u32 persistent_ready;
    u32 xhci_controller_found;
    u32 xhci_bar0_raw;
    u32 xhci_bar1_raw;
    u32 xhci_bar0_memory;
    u32 xhci_bar0_64bit;
    u64 xhci_mmio_base;
    u32 xhci_mmio_bar_ready;
    u64 e1000_mmio_base;
    u64 hda_mmio_base;
};

struct x86_64_audio_runtime_status {
    u32 hda_controller_found;
    u32 hda_controller_ready;
    u32 codec_topology_ready;
    u32 output_path_ready;
    u32 output_stream_ready;
    u32 output_runtime_ready;
    u32 stream_started;
    u32 run_latched;
    u32 lpib_sampled;
    u32 lpib_before;
    u32 lpib_after;
    u32 lpib_advanced;
    u32 driver_foundation_ready;
};

void x86_64_storage_hw_init(struct x86_64_storage_hw_state *state,
                            const struct x86_64_pci_state *pci_state);
void x86_64_storage_hw_apply_ahci_mapping(struct x86_64_storage_hw_state *state,
                                          const struct x86_64_paging_builder_state *builder);
void x86_64_storage_hw_publish_state(const struct x86_64_storage_hw_state *state);
const struct x86_64_storage_hw_state *x86_64_storage_hw_get_state(void);
void x86_64_audio_get_runtime_status(struct x86_64_audio_runtime_status *status);

#endif
