#include "storage_hw.h"
#include "paging_builder.h"

#define X86_64_PCI_BAR_IO_SPACE 0x00000001U
#define X86_64_PCI_BAR_MEM_MASK 0xFFFFFFF0U
#define X86_64_PCI_BAR_MEM_TYPE_MASK 0x00000006U
#define X86_64_PCI_BAR_MEM_TYPE_64 0x00000004U
#define X86_64_PCI_COMMAND_MEMORY_SPACE 0x0002U
#define X86_64_PCI_COMMAND_BUS_MASTER 0x0004U
#define X86_64_NVME_REG_CAP 0x0000U
#define X86_64_NVME_REG_VS 0x0008U
#define X86_64_NVME_REG_CSTS 0x001CU
#define X86_64_NVME_CSTS_RDY 0x00000001U

static u32 ahci_bar_is_memory(u32 bar)
{
    return ((bar != 0U) && ((bar & X86_64_PCI_BAR_IO_SPACE) == 0U)) ? 1U : 0U;
}

static u32 bar_is_64bit_memory(u32 bar)
{
    return ((ahci_bar_is_memory(bar) != 0U) &&
            ((bar & X86_64_PCI_BAR_MEM_TYPE_MASK) == X86_64_PCI_BAR_MEM_TYPE_64)) ? 1U : 0U;
}

static u64 nvme_bar_base(u32 bar0, u32 bar1)
{
    u64 base = (u64)(bar0 & X86_64_PCI_BAR_MEM_MASK);
    if (bar_is_64bit_memory(bar0) != 0U) {
        base |= ((u64)bar1 << 32U);
    }

    return base;
}

static u32 mmio_in_builder_window(const struct x86_64_paging_builder_state *builder,
                                  u64 physical_address)
{
    u64 window_end = builder->ahci_mmio_physical_base + builder->ahci_mmio_bytes;
    return ((builder->ahci_mmio_entry_ok != 0U) &&
            (builder->ahci_mmio_physical_base != 0ULL) &&
            (builder->ahci_mmio_bytes != 0ULL) &&
            (physical_address >= builder->ahci_mmio_physical_base) &&
            (physical_address < window_end)) ? 1U : 0U;
}

static u32 mmio_read32(u64 mmio_base, u32 register_offset)
{
    volatile const u32 *register32 = (volatile const u32 *)(mmio_base + (u64)register_offset);
    return *register32;
}

static void read_nvme_registers(struct x86_64_storage_hw_state *state)
{
    u32 cap_low;
    u32 cap_high;

    if ((state->nvme_mmio_mapped == 0U) ||
        (state->nvme_mmio_virtual_address == 0ULL)) {
        return;
    }

    cap_low = mmio_read32(state->nvme_mmio_virtual_address, X86_64_NVME_REG_CAP);
    cap_high = mmio_read32(state->nvme_mmio_virtual_address, X86_64_NVME_REG_CAP + 4U);
    state->nvme_cap = ((u64)cap_high << 32U) | (u64)cap_low;
    state->nvme_version = mmio_read32(state->nvme_mmio_virtual_address, X86_64_NVME_REG_VS);
    state->nvme_csts = mmio_read32(state->nvme_mmio_virtual_address, X86_64_NVME_REG_CSTS);
    state->nvme_registers_read = 1U;
    state->nvme_controller_ready =
        ((state->nvme_csts & X86_64_NVME_CSTS_RDY) != 0U) ? 1U : 0U;
    state->nvme_discovery_ready =
        ((state->nvme_controller_found != 0U) &&
         (state->nvme_mmio_bar_ready != 0U) &&
         (state->nvme_mmio_mapped != 0U) &&
         (state->nvme_registers_read != 0U) &&
         (state->nvme_cap != 0ULL) &&
         (state->nvme_version != 0U)) ? 1U : 0U;
}

void x86_64_storage_hw_init(struct x86_64_storage_hw_state *state,
                            const struct x86_64_pci_state *pci_state)
{
    state->initialized = 0U;
    state->pci_ready = 0U;
    state->pci_devices = 0U;
    state->storage_controllers = 0U;
    state->ahci_controllers = 0U;
    state->nvme_controllers = 0U;
    state->ahci_controller_found = 0U;
    state->ahci_bar5_raw = 0U;
    state->ahci_mmio_base = 0ULL;
    state->ahci_mmio_virtual_address = 0ULL;
    state->ahci_mmio_bar_ready = 0U;
    state->ahci_mmio_mapped = 0U;
    state->nvme_controller_found = 0U;
    state->nvme_bar0_raw = 0U;
    state->nvme_bar1_raw = 0U;
    state->nvme_bar0_memory = 0U;
    state->nvme_bar0_64bit = 0U;
    state->nvme_memory_space_enabled = 0U;
    state->nvme_bus_master_enabled = 0U;
    state->nvme_mmio_base = 0ULL;
    state->nvme_mmio_virtual_address = 0ULL;
    state->nvme_mmio_bar_ready = 0U;
    state->nvme_mmio_mapped = 0U;
    state->nvme_registers_read = 0U;
    state->nvme_cap = 0ULL;
    state->nvme_version = 0U;
    state->nvme_csts = 0U;
    state->nvme_controller_ready = 0U;
    state->nvme_discovery_ready = 0U;
    state->block_driver_ready = 0U;
    state->persistent_ready = 0U;

    if (pci_state == 0) {
        return;
    }

    state->pci_ready = pci_state->initialized;
    state->pci_devices = pci_state->devices_found;
    state->storage_controllers = pci_state->storage_controllers;
    state->ahci_controllers = pci_state->ahci_controllers;
    state->nvme_controllers = pci_state->nvme_controllers;

    if (pci_state->first_ahci_found != 0U) {
        state->ahci_controller_found = 1U;
        state->ahci_bar5_raw = pci_state->first_ahci.bar5;
        if (ahci_bar_is_memory(state->ahci_bar5_raw) != 0U) {
            state->ahci_mmio_base = (u64)(state->ahci_bar5_raw & X86_64_PCI_BAR_MEM_MASK);
            state->ahci_mmio_bar_ready = 1U;
        }
    }

    if (pci_state->first_nvme_found != 0U) {
        state->nvme_controller_found = 1U;
        state->nvme_bar0_raw = pci_state->first_nvme.bar0;
        state->nvme_bar1_raw = pci_state->first_nvme.bar1;
        state->nvme_bar0_memory = ahci_bar_is_memory(state->nvme_bar0_raw);
        state->nvme_bar0_64bit = bar_is_64bit_memory(state->nvme_bar0_raw);
        state->nvme_memory_space_enabled =
            ((pci_state->first_nvme.command & X86_64_PCI_COMMAND_MEMORY_SPACE) != 0U) ? 1U : 0U;
        state->nvme_bus_master_enabled =
            ((pci_state->first_nvme.command & X86_64_PCI_COMMAND_BUS_MASTER) != 0U) ? 1U : 0U;
        if (state->nvme_bar0_memory != 0U) {
            state->nvme_mmio_base = nvme_bar_base(state->nvme_bar0_raw,
                                                  state->nvme_bar1_raw);
            state->nvme_mmio_bar_ready = (state->nvme_mmio_base != 0ULL) ? 1U : 0U;
        }
    }

    state->initialized = 1U;
}

void x86_64_storage_hw_apply_ahci_mapping(struct x86_64_storage_hw_state *state,
                                          const struct x86_64_paging_builder_state *builder)
{
    if ((state == 0) || (builder == 0)) {
        return;
    }

    if ((state->ahci_mmio_bar_ready != 0U) &&
        (mmio_in_builder_window(builder, state->ahci_mmio_base) != 0U)) {
        state->ahci_mmio_virtual_address =
            builder->ahci_mmio_virtual_base +
            (state->ahci_mmio_base - builder->ahci_mmio_physical_base);
        state->ahci_mmio_mapped = 1U;
    }

    if ((state->nvme_mmio_bar_ready != 0U) &&
        (mmio_in_builder_window(builder, state->nvme_mmio_base) != 0U)) {
        state->nvme_mmio_virtual_address =
            builder->ahci_mmio_virtual_base +
            (state->nvme_mmio_base - builder->ahci_mmio_physical_base);
        state->nvme_mmio_mapped = 1U;
        read_nvme_registers(state);
    }

    x86_64_pci_apply_e1000_mmio_mapping(builder);
}
