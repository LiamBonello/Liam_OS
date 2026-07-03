#ifndef LIAM_OS_X86_64_DEVICE_SERVICES_H
#define LIAM_OS_X86_64_DEVICE_SERVICES_H

#include "types.h"

struct x86_64_device_services_status {
    u32 initialized;
    u32 storage_ahci_found;
    u32 storage_ahci_ready;
    u32 storage_nvme_found;
    u32 storage_nvme_ready;
    u32 storage_block_ready;
    u32 storage_persistent_ready;
    u32 storage_ready;
    u32 network_e1000_found;
    u32 network_e1000_ready;
    u32 network_ready;
    u32 input_keyboard_ready;
    u32 input_mouse_ready;
    u32 input_cursor_ready;
    u32 input_ready;
    u32 graphics_ready;
    u32 window_service_ready;
    u32 graphics_window_ready;
    u32 audio_hda_found;
    u32 audio_foundation_ready;
    u32 audio_runtime_ready;
    u32 audio_ready;
    u32 device_manager_ready;
};

void x86_64_device_services_get_status(struct x86_64_device_services_status *status);

#endif
