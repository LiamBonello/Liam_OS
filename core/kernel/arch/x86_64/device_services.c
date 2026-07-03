#include "device_services.h"

#include "ahci.h"
#include "block.h"
#include "desktop_services.h"
#include "nvme.h"
#include "pci.h"
#include "storage_hw.h"

static void clear_status(struct x86_64_device_services_status *status)
{
    u8 *bytes = (u8 *)status;
    for (usize i = 0U; i < sizeof(*status); ++i) {
        bytes[i] = 0U;
    }
}

void x86_64_device_services_get_status(struct x86_64_device_services_status *status)
{
    if (status == (struct x86_64_device_services_status *)0) {
        return;
    }

    clear_status(status);

    const struct x86_64_storage_hw_state *storage = x86_64_storage_hw_get_state();
    const struct x86_64_ahci_state *ahci = x86_64_ahci_get_state();
    const struct x86_64_nvme_state *nvme = x86_64_nvme_get_state();
    const struct x86_64_block_state *block = x86_64_block_get_state();
    const struct x86_64_pci_state *pci = x86_64_pci_get_state();
    struct x86_64_desktop_services_state desktop;
    struct x86_64_audio_runtime_status audio;

    x86_64_desktop_services_get_state(&desktop);
    x86_64_audio_get_runtime_status(&audio);

    status->initialized = 1U;
    status->storage_ahci_found =
        ((storage != (const struct x86_64_storage_hw_state *)0) &&
         (storage->ahci_controller_found != 0U)) ? 1U : 0U;
    status->storage_ahci_ready =
        ((ahci != (const struct x86_64_ahci_state *)0) &&
         (ahci->driver_ready != 0U)) ? 1U : 0U;
    status->storage_nvme_found =
        ((storage != (const struct x86_64_storage_hw_state *)0) &&
         (storage->nvme_controller_found != 0U)) ? 1U : 0U;
    status->storage_nvme_ready =
        ((nvme != (const struct x86_64_nvme_state *)0) &&
         (nvme->driver_ready != 0U)) ? 1U : 0U;
    status->storage_block_ready =
        ((block != (const struct x86_64_block_state *)0) &&
         (block->driver_ready != 0U)) ? 1U : 0U;
    status->storage_persistent_ready =
        ((storage != (const struct x86_64_storage_hw_state *)0) &&
         (storage->persistent_ready != 0U)) ? 1U : 0U;
    status->storage_ready =
        ((status->storage_block_ready != 0U) &&
         (status->storage_persistent_ready != 0U) &&
         ((status->storage_ahci_found == 0U) || (status->storage_ahci_ready != 0U)) &&
         ((status->storage_nvme_found == 0U) || (status->storage_nvme_ready != 0U))) ? 1U : 0U;

    status->network_e1000_found =
        ((pci != (const struct x86_64_pci_state *)0) &&
         (pci->first_e1000_found != 0U)) ? 1U : 0U;
    status->network_e1000_ready =
        ((pci != (const struct x86_64_pci_state *)0) &&
         (pci->network_driver_foundation_ready != 0U)) ? 1U : 0U;
    status->network_ready =
        ((status->network_e1000_found == 0U) ||
         (status->network_e1000_ready != 0U)) ? 1U : 0U;

    status->input_keyboard_ready = desktop.input_keyboard_ready;
    status->input_mouse_ready = desktop.input_mouse_ready;
    status->input_cursor_ready =
        ((desktop.input_cursor_initialized != 0U) &&
         (desktop.input_cursor_bounds_set != 0U)) ? 1U : 0U;
    status->input_ready =
        ((desktop.input_ready != 0U) &&
         (desktop.input_stack_ready != 0U) &&
         (status->input_keyboard_ready != 0U) &&
         (status->input_mouse_ready != 0U) &&
         (status->input_cursor_ready != 0U)) ? 1U : 0U;

    status->graphics_ready = desktop.graphics_ready;
    status->window_service_ready = desktop.window_service_ready;
    status->graphics_window_ready =
        ((status->graphics_ready != 0U) &&
         (status->window_service_ready != 0U)) ? 1U : 0U;

    status->audio_hda_found = audio.hda_controller_found;
    status->audio_foundation_ready = audio.driver_foundation_ready;
    status->audio_runtime_ready = audio.output_runtime_ready;
    status->audio_ready =
        ((status->audio_hda_found != 0U) &&
         (status->audio_foundation_ready != 0U) &&
         (status->audio_runtime_ready != 0U)) ? 1U : 0U;

    status->device_manager_ready =
        ((status->storage_ready != 0U) &&
         (status->network_ready != 0U) &&
         (status->input_ready != 0U) &&
         (status->graphics_window_ready != 0U) &&
         (status->audio_ready != 0U)) ? 1U : 0U;
}
