#include "storage_hw.h"
#include "console.h"
#include "paging_builder.h"
#include "pmm.h"

#define X86_64_PCI_CONFIG_ADDRESS 0x0CF8U
#define X86_64_PCI_CONFIG_DATA 0x0CFCU
#define X86_64_PCI_ENABLE 0x80000000U
#define X86_64_PCI_MAX_BUS 256U
#define X86_64_PCI_MAX_DEVICE 32U
#define X86_64_PCI_MAX_FUNCTION 8U
#define X86_64_PCI_VENDOR_NONE 0xFFFFU
#define X86_64_PCI_CLASS_MULTIMEDIA 0x04U
#define X86_64_PCI_SUBCLASS_AUDIO 0x03U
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
#define X86_64_HDA_REG_GCAP 0x0000U
#define X86_64_HDA_REG_VMIN 0x0002U
#define X86_64_HDA_REG_VMAJ 0x0003U
#define X86_64_HDA_REG_OUTPAY 0x0004U
#define X86_64_HDA_REG_INPAY 0x0006U
#define X86_64_HDA_REG_GCTL 0x0008U
#define X86_64_HDA_REG_STATESTS 0x000EU
#define X86_64_HDA_REG_INTCTL 0x0020U
#define X86_64_HDA_REG_INTSTS 0x0024U
#define X86_64_HDA_REG_CORBLBASE 0x0040U
#define X86_64_HDA_REG_CORBUBASE 0x0044U
#define X86_64_HDA_REG_CORBWP 0x0048U
#define X86_64_HDA_REG_CORBRP 0x004AU
#define X86_64_HDA_REG_CORBCTL 0x004CU
#define X86_64_HDA_REG_CORBSTS 0x004DU
#define X86_64_HDA_REG_CORBSIZE 0x004EU
#define X86_64_HDA_REG_RIRBLBASE 0x0050U
#define X86_64_HDA_REG_RIRBUBASE 0x0054U
#define X86_64_HDA_REG_RIRBWP 0x0058U
#define X86_64_HDA_REG_RINTCNT 0x005AU
#define X86_64_HDA_REG_RIRBCTL 0x005CU
#define X86_64_HDA_REG_RIRBSTS 0x005DU
#define X86_64_HDA_REG_RIRBSIZE 0x005EU
#define X86_64_HDA_REG_ICOI 0x0060U
#define X86_64_HDA_REG_ICII 0x0064U
#define X86_64_HDA_REG_ICIS 0x0068U
#define X86_64_HDA_GCTL_CRST 0x00000001U
#define X86_64_HDA_CORBRP_RESET 0x8000U
#define X86_64_HDA_RIRBWP_RESET 0x8000U
#define X86_64_HDA_CORBCTL_RUN 0x02U
#define X86_64_HDA_RIRBCTL_RUN 0x02U
#define X86_64_HDA_CORBSTS_MEMORY_ERROR 0x01U
#define X86_64_HDA_RIRBSTS_RESPONSE_INTERRUPT 0x01U
#define X86_64_HDA_RIRBSTS_OVERRUN 0x04U
#define X86_64_HDA_ICIS_BUSY 0x0001U
#define X86_64_HDA_ICIS_RESPONSE_VALID 0x0002U
#define X86_64_HDA_STREAM_DESCRIPTOR_BASE 0x0080U
#define X86_64_HDA_STREAM_DESCRIPTOR_BYTES 0x20U
#define X86_64_HDA_STREAM_CTL 0x00U
#define X86_64_HDA_STREAM_STS 0x03U
#define X86_64_HDA_STREAM_LPIB 0x04U
#define X86_64_HDA_STREAM_CBL 0x08U
#define X86_64_HDA_STREAM_LVI 0x0CU
#define X86_64_HDA_STREAM_FORMAT 0x12U
#define X86_64_HDA_STREAM_BDPL 0x18U
#define X86_64_HDA_STREAM_BDPU 0x1CU
#define X86_64_HDA_STREAM_CTL_SRST 0x01U
#define X86_64_HDA_STREAM_CTL_RUN 0x02U
#define X86_64_HDA_STREAM_STATUS_CLEAR 0x1CU
#define X86_64_HDA_STREAM_TAG_SHIFT 20U
#define X86_64_HDA_STREAM_TAG 1U
#define X86_64_HDA_OUTPUT_BUFFER_BYTES 4096U
#define X86_64_HDA_OUTPUT_FORMAT_48K_16_STEREO 0x0011U
#define X86_64_HDA_OUTPUT_TEST_TONE_PERIOD 64U
#define X86_64_HDA_OUTPUT_TEST_TONE_HIGH 0x1800U
#define X86_64_HDA_OUTPUT_TEST_TONE_LOW 0xE800U
#define X86_64_HDA_OUTPUT_LPIB_SAMPLE_SPINS 1000000U
#define X86_64_HDA_BDL_IOC 0x00000001U
#define X86_64_HDA_RING_SIZE_256 0x02U
#define X86_64_HDA_RING_ENTRIES 256U
#define X86_64_HDA_VERB_SET_CONVERTER_FORMAT 0x02U
#define X86_64_HDA_VERB_GET_PARAMETER 0xF00U
#define X86_64_HDA_VERB_SET_STREAM_CHANNEL 0x706U
#define X86_64_HDA_VERB_SET_PIN_WIDGET_CONTROL 0x707U
#define X86_64_HDA_VERB_SET_EAPD_BTL_ENABLE 0x70CU
#define X86_64_HDA_PIN_CONTROL_OUTPUT_ENABLE 0x40U
#define X86_64_HDA_EAPD_ENABLE 0x02U
#define X86_64_HDA_PARAM_VENDOR_ID 0x00U
#define X86_64_HDA_PARAM_REVISION_ID 0x02U
#define X86_64_HDA_PARAM_NODE_COUNT 0x04U
#define X86_64_HDA_PARAM_FUNCTION_GROUP_TYPE 0x05U
#define X86_64_HDA_PARAM_AUDIO_WIDGET_CAPS 0x09U
#define X86_64_HDA_FUNCTION_GROUP_AUDIO 0x01U
#define X86_64_HDA_WIDGET_TYPE_AUDIO_OUTPUT 0x00U
#define X86_64_HDA_WIDGET_TYPE_PIN_COMPLEX 0x04U
#define X86_64_HDA_SPIN_LIMIT 100000U

struct x86_64_hda_audio_state
{
    u32 pci_ready;
    u32 controllers;
    u32 controller_found;
    u32 bus;
    u32 device;
    u32 function;
    u32 vendor_id;
    u32 device_id;
    u32 bar0_raw;
    u32 bar0_memory;
    u32 bar0_64bit;
    u64 mmio_base;
    u64 mmio_virtual_address;
    u32 memory_space_enabled;
    u32 bus_master_enabled;
    u32 interrupt_line;
    u32 interrupt_pin;
    u32 mmio_bar_ready;
    u32 mmio_mapped;
    u32 registers_read;
    u32 global_capabilities;
    u32 version_major;
    u32 version_minor;
    u32 output_payload_capability;
    u32 input_payload_capability;
    u32 global_control;
    u32 state_status;
    u32 interrupt_control;
    u32 interrupt_status;
    u32 corb_size;
    u32 rirb_size;
    u32 codec_status_known;
    u32 controller_reset_attempted;
    u32 controller_reset_ready;
    u64 corb_page;
    u64 rirb_page;
    u64 corb_virtual_address;
    u64 rirb_virtual_address;
    u32 corb_entries;
    u32 rirb_entries;
    u32 ring_pages_allocated;
    u32 corb_base_programmed;
    u32 rirb_base_programmed;
    u32 corb_size_selected;
    u32 rirb_size_selected;
    u32 corb_read_pointer_reset;
    u32 rirb_write_pointer_reset;
    u32 corb_running;
    u32 rirb_running;
    u32 command_ring_ready;
    u32 codec_probe_command_issued;
    u32 codec_response_observed;
    u32 codec_vendor_response;
    u32 codec_revision_response;
    u32 codec_root_node_response;
    u32 codec_address;
    u32 codec_commands_issued;
    u32 codec_responses_observed;
    u32 codec_last_corb_wp;
    u32 codec_last_corb_rp;
    u32 codec_last_rirb_wp_before;
    u32 codec_last_rirb_wp_after;
    u32 codec_last_rirb_status;
    u32 codec_immediate_commands_issued;
    u32 codec_immediate_responses_observed;
    u32 codec_immediate_last_status;
    u32 codec_function_group_start;
    u32 codec_function_group_count;
    u32 codec_function_group_node;
    u32 codec_function_group_type;
    u32 codec_audio_function_group_found;
    u32 codec_widget_start;
    u32 codec_widget_count;
    u32 codec_widgets_scanned;
    u32 codec_last_widget_node;
    u32 codec_last_widget_caps;
    u32 codec_output_widget_node;
    u32 codec_output_widget_caps;
    u32 codec_output_widget_found;
    u32 codec_pin_widget_node;
    u32 codec_pin_widget_caps;
    u32 codec_pin_widget_found;
    u32 codec_output_path_ready;
    u32 output_stream_index;
    u32 output_stream_tag;
    u32 output_stream_base;
    u64 output_bdl_page;
    u64 output_buffer_page;
    u64 output_bdl_virtual_address;
    u64 output_buffer_virtual_address;
    u32 output_buffer_bytes;
    u32 output_stream_stopped;
    u32 output_stream_reset_ready;
    u32 output_bdl_allocated;
    u32 output_bdl_programmed;
    u32 output_buffer_programmed;
    u32 output_format_programmed;
    u32 output_test_tone_filled;
    u32 output_converter_stream_set;
    u32 output_converter_format_set;
    u32 output_pin_output_enabled;
    u32 output_eapd_enabled;
    u32 output_codec_programming_ready;
    u32 output_stream_started;
    u32 output_stream_run_latched;
    u32 output_stream_lpib;
    u32 output_stream_lpib_sampled;
    u32 output_stream_lpib_before;
    u32 output_stream_lpib_after;
    u32 output_stream_lpib_advanced;
    u32 output_stream_ready;
    u32 output_runtime_ready;
    u32 codec_topology_ready;
    u32 driver_foundation_ready;
};

static struct x86_64_hda_audio_state audio_state;
static struct x86_64_storage_hw_state published_storage_hw_state;

static inline void outl(u16 port, u32 value)
{
    __asm__ volatile("outl %0, %1" : : "a"(value), "Nd"(port));
}

static inline u32 inl(u16 port)
{
    u32 value;
    __asm__ volatile("inl %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static u32 pci_config_address(u32 bus, u32 device, u32 function, u32 offset)
{
    return X86_64_PCI_ENABLE |
           ((bus & 0xFFU) << 16U) |
           ((device & 0x1FU) << 11U) |
           ((function & 0x07U) << 8U) |
           (offset & 0xFCU);
}

static u32 pci_read32(u32 bus, u32 device, u32 function, u32 offset)
{
    outl((u16)X86_64_PCI_CONFIG_ADDRESS,
         pci_config_address(bus, device, function, offset));
    return inl((u16)X86_64_PCI_CONFIG_DATA);
}

static void pci_write32(u32 bus, u32 device, u32 function, u32 offset, u32 value)
{
    outl((u16)X86_64_PCI_CONFIG_ADDRESS,
         pci_config_address(bus, device, function, offset));
    outl((u16)X86_64_PCI_CONFIG_DATA, value);
}

static u32 ahci_bar_is_memory(u32 bar)
{
    return ((bar != 0U) && ((bar & X86_64_PCI_BAR_IO_SPACE) == 0U)) ? 1U : 0U;
}

static u32 bar_is_64bit_memory(u32 bar)
{
    return ((ahci_bar_is_memory(bar) != 0U) &&
            ((bar & X86_64_PCI_BAR_MEM_TYPE_MASK) == X86_64_PCI_BAR_MEM_TYPE_64))
               ? 1U
               : 0U;
}

static u64 nvme_bar_base(u32 bar0, u32 bar1)
{
    u64 base = (u64)(bar0 & X86_64_PCI_BAR_MEM_MASK);
    if (bar_is_64bit_memory(bar0) != 0U)
    {
        base |= ((u64)bar1 << 32U);
    }

    return base;
}

static u32 lower32(u64 value)
{
    return (u32)(value & 0xFFFFFFFFULL);
}

static u32 upper32(u64 value)
{
    return (u32)((value >> 32U) & 0xFFFFFFFFULL);
}

static void clear_page(u64 page)
{
    u8 *bytes = (u8 *)(X86_64_DIRECT_MAP_BASE + page);
    for (usize i = 0U; i < X86_64_PAGE_SIZE; ++i)
    {
        bytes[i] = 0U;
    }
}

static u32 mmio_in_builder_window(const struct x86_64_paging_builder_state *builder,
                                  u64 physical_address)
{
    u64 window_end = builder->ahci_mmio_physical_base + builder->ahci_mmio_bytes;
    return ((builder->ahci_mmio_entry_ok != 0U) &&
            (builder->ahci_mmio_physical_base != 0ULL) &&
            (builder->ahci_mmio_bytes != 0ULL) &&
            (physical_address >= builder->ahci_mmio_physical_base) &&
            (physical_address < window_end))
               ? 1U
               : 0U;
}

static u8 mmio_read8(u64 mmio_base, u32 register_offset)
{
    volatile const u8 *register8 = (volatile const u8 *)(mmio_base + (u64)register_offset);
    return *register8;
}

static u16 mmio_read16(u64 mmio_base, u32 register_offset)
{
    volatile const u16 *register16 = (volatile const u16 *)(mmio_base + (u64)register_offset);
    return *register16;
}

static u32 mmio_read32(u64 mmio_base, u32 register_offset)
{
    volatile const u32 *register32 = (volatile const u32 *)(mmio_base + (u64)register_offset);
    return *register32;
}

static void mmio_write8(u64 mmio_base, u32 register_offset, u8 value)
{
    volatile u8 *register8 = (volatile u8 *)(mmio_base + (u64)register_offset);
    *register8 = value;
    __asm__ volatile("" ::: "memory");
}

static void mmio_write16(u64 mmio_base, u32 register_offset, u16 value)
{
    volatile u16 *register16 = (volatile u16 *)(mmio_base + (u64)register_offset);
    *register16 = value;
    __asm__ volatile("" ::: "memory");
}

static void mmio_write32(u64 mmio_base, u32 register_offset, u32 value)
{
    volatile u32 *register32 = (volatile u32 *)(mmio_base + (u64)register_offset);
    *register32 = value;
    __asm__ volatile("" ::: "memory");
}

static void clear_audio_state(void)
{
    u8 *bytes = (u8 *)&audio_state;
    for (usize i = 0U; i < sizeof(audio_state); ++i)
    {
        bytes[i] = 0U;
    }
}

static u32 enable_pci_memory_bus_master(u32 bus, u32 device, u32 function, u32 command_status)
{
    u32 command = command_status & 0xFFFFU;
    u32 status = command_status & 0xFFFF0000U;
    command |= X86_64_PCI_COMMAND_MEMORY_SPACE | X86_64_PCI_COMMAND_BUS_MASTER;
    pci_write32(bus, device, function, 0x04U, status | command);
    return pci_read32(bus, device, function, 0x04U);
}

static u32 hda_wait32(u32 register_offset, u32 mask, u32 expected)
{
    for (u32 i = 0U; i < X86_64_HDA_SPIN_LIMIT; ++i)
    {
        if ((mmio_read32(audio_state.mmio_virtual_address, register_offset) & mask) == expected)
        {
            return 1U;
        }
    }
    return 0U;
}

static u32 hda_wait16(u32 register_offset, u16 mask, u16 expected)
{
    for (u32 i = 0U; i < X86_64_HDA_SPIN_LIMIT; ++i)
    {
        if ((mmio_read16(audio_state.mmio_virtual_address, register_offset) & mask) == expected)
        {
            return 1U;
        }
    }
    return 0U;
}

static u32 hda_wait8(u32 register_offset, u8 mask, u8 expected)
{
    for (u32 i = 0U; i < X86_64_HDA_SPIN_LIMIT; ++i)
    {
        if ((mmio_read8(audio_state.mmio_virtual_address, register_offset) & mask) == expected)
        {
            return 1U;
        }
    }
    return 0U;
}

static void audio_scan_pci(void)
{
    clear_audio_state();
    audio_state.pci_ready = 1U;

    for (u32 bus = 0U; bus < X86_64_PCI_MAX_BUS; ++bus)
    {
        for (u32 device = 0U; device < X86_64_PCI_MAX_DEVICE; ++device)
        {
            u32 id = pci_read32(bus, device, 0U, 0x00U);
            u32 header;
            u32 function_limit;

            if ((id & 0xFFFFU) == X86_64_PCI_VENDOR_NONE)
            {
                continue;
            }

            header = pci_read32(bus, device, 0U, 0x0CU);
            function_limit = (((header >> 16U) & 0x80U) != 0U) ? X86_64_PCI_MAX_FUNCTION : 1U;

            for (u32 function = 0U; function < function_limit; ++function)
            {
                u32 function_id = pci_read32(bus, device, function, 0x00U);
                u32 command_status;
                u32 class_reg;
                u32 class_code;
                u32 subclass;
                u32 bar0;
                u32 interrupt_reg;

                if ((function_id & 0xFFFFU) == X86_64_PCI_VENDOR_NONE)
                {
                    continue;
                }

                command_status = pci_read32(bus, device, function, 0x04U);
                class_reg = pci_read32(bus, device, function, 0x08U);
                class_code = (class_reg >> 24U) & 0xFFU;
                subclass = (class_reg >> 16U) & 0xFFU;

                if ((class_code != X86_64_PCI_CLASS_MULTIMEDIA) ||
                    (subclass != X86_64_PCI_SUBCLASS_AUDIO))
                {
                    continue;
                }

                audio_state.controllers++;
                if (audio_state.controller_found != 0U)
                {
                    continue;
                }

                command_status = enable_pci_memory_bus_master(bus, device, function, command_status);
                bar0 = pci_read32(bus, device, function, 0x10U);
                interrupt_reg = pci_read32(bus, device, function, 0x3CU);

                audio_state.controller_found = 1U;
                audio_state.bus = bus;
                audio_state.device = device;
                audio_state.function = function;
                audio_state.vendor_id = function_id & 0xFFFFU;
                audio_state.device_id = (function_id >> 16U) & 0xFFFFU;
                audio_state.bar0_raw = bar0;
                audio_state.bar0_memory = ahci_bar_is_memory(bar0);
                audio_state.bar0_64bit = bar_is_64bit_memory(bar0);
                audio_state.memory_space_enabled =
                    ((command_status & X86_64_PCI_COMMAND_MEMORY_SPACE) != 0U) ? 1U : 0U;
                audio_state.bus_master_enabled =
                    ((command_status & X86_64_PCI_COMMAND_BUS_MASTER) != 0U) ? 1U : 0U;
                audio_state.interrupt_line = interrupt_reg & 0xFFU;
                audio_state.interrupt_pin = (interrupt_reg >> 8U) & 0xFFU;
                if (audio_state.bar0_memory != 0U)
                {
                    audio_state.mmio_base = (u64)(bar0 & X86_64_PCI_BAR_MEM_MASK);
                    audio_state.mmio_bar_ready = (audio_state.mmio_base != 0ULL) ? 1U : 0U;
                }
            }
        }
    }
}

static void audio_read_hda_registers(void)
{
    if ((audio_state.mmio_mapped == 0U) ||
        (audio_state.mmio_virtual_address == 0ULL))
    {
        return;
    }

    audio_state.global_capabilities = mmio_read16(audio_state.mmio_virtual_address, X86_64_HDA_REG_GCAP);
    audio_state.version_minor = mmio_read8(audio_state.mmio_virtual_address, X86_64_HDA_REG_VMIN);
    audio_state.version_major = mmio_read8(audio_state.mmio_virtual_address, X86_64_HDA_REG_VMAJ);
    audio_state.output_payload_capability = mmio_read16(audio_state.mmio_virtual_address, X86_64_HDA_REG_OUTPAY);
    audio_state.input_payload_capability = mmio_read16(audio_state.mmio_virtual_address, X86_64_HDA_REG_INPAY);
    audio_state.global_control = mmio_read32(audio_state.mmio_virtual_address, X86_64_HDA_REG_GCTL);
    audio_state.state_status = mmio_read16(audio_state.mmio_virtual_address, X86_64_HDA_REG_STATESTS);
    audio_state.interrupt_control = mmio_read32(audio_state.mmio_virtual_address, X86_64_HDA_REG_INTCTL);
    audio_state.interrupt_status = mmio_read32(audio_state.mmio_virtual_address, X86_64_HDA_REG_INTSTS);
    audio_state.corb_size = mmio_read8(audio_state.mmio_virtual_address, X86_64_HDA_REG_CORBSIZE);
    audio_state.rirb_size = mmio_read8(audio_state.mmio_virtual_address, X86_64_HDA_REG_RIRBSIZE);
    audio_state.registers_read = 1U;
    audio_state.codec_status_known = 1U;
}

static void audio_reset_controller(void)
{
    u32 gctl;

    if ((audio_state.registers_read == 0U) ||
        (audio_state.mmio_virtual_address == 0ULL))
    {
        return;
    }

    audio_state.controller_reset_attempted = 1U;
    gctl = mmio_read32(audio_state.mmio_virtual_address, X86_64_HDA_REG_GCTL);
    mmio_write32(audio_state.mmio_virtual_address, X86_64_HDA_REG_GCTL, gctl & ~X86_64_HDA_GCTL_CRST);
    (void)hda_wait32(X86_64_HDA_REG_GCTL, X86_64_HDA_GCTL_CRST, 0U);
    mmio_write32(audio_state.mmio_virtual_address, X86_64_HDA_REG_GCTL, gctl | X86_64_HDA_GCTL_CRST);
    audio_state.controller_reset_ready =
        hda_wait32(X86_64_HDA_REG_GCTL, X86_64_HDA_GCTL_CRST, X86_64_HDA_GCTL_CRST);
    audio_state.global_control = mmio_read32(audio_state.mmio_virtual_address, X86_64_HDA_REG_GCTL);
    audio_state.state_status = mmio_read16(audio_state.mmio_virtual_address, X86_64_HDA_REG_STATESTS);
}

static void audio_allocate_command_rings(void)
{
    if ((audio_state.corb_page != 0ULL) &&
        (audio_state.rirb_page != 0ULL))
    {
        audio_state.ring_pages_allocated = 1U;
        return;
    }

    audio_state.corb_page = x86_64_pmm_alloc_page();
    audio_state.rirb_page = x86_64_pmm_alloc_page();
    if ((audio_state.corb_page == X86_64_PMM_INVALID_PAGE) ||
        (audio_state.rirb_page == X86_64_PMM_INVALID_PAGE))
    {
        audio_state.corb_page = 0ULL;
        audio_state.rirb_page = 0ULL;
        return;
    }

    audio_state.corb_virtual_address = X86_64_DIRECT_MAP_BASE + audio_state.corb_page;
    audio_state.rirb_virtual_address = X86_64_DIRECT_MAP_BASE + audio_state.rirb_page;
    clear_page(audio_state.corb_page);
    clear_page(audio_state.rirb_page);
    audio_state.corb_entries = X86_64_HDA_RING_ENTRIES;
    audio_state.rirb_entries = X86_64_HDA_RING_ENTRIES;
    audio_state.ring_pages_allocated = 1U;
}

static void audio_program_command_rings(void)
{
    u64 mmio = audio_state.mmio_virtual_address;
    u32 corb_lower;
    u32 rirb_lower;

    if ((audio_state.controller_reset_ready == 0U) ||
        (audio_state.ring_pages_allocated == 0U))
    {
        return;
    }

    mmio_write8(mmio, X86_64_HDA_REG_CORBCTL,
                mmio_read8(mmio, X86_64_HDA_REG_CORBCTL) & (u8)~X86_64_HDA_CORBCTL_RUN);
    mmio_write8(mmio, X86_64_HDA_REG_RIRBCTL,
                mmio_read8(mmio, X86_64_HDA_REG_RIRBCTL) & (u8)~X86_64_HDA_RIRBCTL_RUN);
    (void)hda_wait8(X86_64_HDA_REG_CORBCTL, X86_64_HDA_CORBCTL_RUN, 0U);
    (void)hda_wait8(X86_64_HDA_REG_RIRBCTL, X86_64_HDA_RIRBCTL_RUN, 0U);

    mmio_write16(mmio, X86_64_HDA_REG_CORBRP, X86_64_HDA_CORBRP_RESET);
    audio_state.corb_read_pointer_reset =
        hda_wait16(X86_64_HDA_REG_CORBRP, X86_64_HDA_CORBRP_RESET, X86_64_HDA_CORBRP_RESET);
    mmio_write16(mmio, X86_64_HDA_REG_CORBRP, 0U);
    audio_state.corb_read_pointer_reset =
        ((audio_state.corb_read_pointer_reset != 0U) &&
         (hda_wait16(X86_64_HDA_REG_CORBRP, X86_64_HDA_CORBRP_RESET, 0U) != 0U))
            ? 1U
            : 0U;

    mmio_write16(mmio, X86_64_HDA_REG_RIRBWP, X86_64_HDA_RIRBWP_RESET);
    audio_state.rirb_write_pointer_reset =
        hda_wait16(X86_64_HDA_REG_RIRBWP, X86_64_HDA_RIRBWP_RESET, 0U);

    mmio_write32(mmio, X86_64_HDA_REG_CORBLBASE, lower32(audio_state.corb_page));
    mmio_write32(mmio, X86_64_HDA_REG_CORBUBASE, upper32(audio_state.corb_page));
    mmio_write32(mmio, X86_64_HDA_REG_RIRBLBASE, lower32(audio_state.rirb_page));
    mmio_write32(mmio, X86_64_HDA_REG_RIRBUBASE, upper32(audio_state.rirb_page));
    mmio_write8(mmio, X86_64_HDA_REG_CORBSIZE, X86_64_HDA_RING_SIZE_256);
    mmio_write8(mmio, X86_64_HDA_REG_RIRBSIZE, X86_64_HDA_RING_SIZE_256);
    mmio_write16(mmio, X86_64_HDA_REG_RINTCNT, 1U);
    mmio_write16(mmio, X86_64_HDA_REG_CORBWP, 0U);

    corb_lower = mmio_read32(mmio, X86_64_HDA_REG_CORBLBASE);
    rirb_lower = mmio_read32(mmio, X86_64_HDA_REG_RIRBLBASE);
    audio_state.corb_base_programmed =
        ((corb_lower == lower32(audio_state.corb_page)) &&
         (mmio_read32(mmio, X86_64_HDA_REG_CORBUBASE) == upper32(audio_state.corb_page)))
            ? 1U
            : 0U;
    audio_state.rirb_base_programmed =
        ((rirb_lower == lower32(audio_state.rirb_page)) &&
         (mmio_read32(mmio, X86_64_HDA_REG_RIRBUBASE) == upper32(audio_state.rirb_page)))
            ? 1U
            : 0U;
    audio_state.corb_size_selected =
        ((mmio_read8(mmio, X86_64_HDA_REG_CORBSIZE) & 0x03U) == X86_64_HDA_RING_SIZE_256) ? 1U : 0U;
    audio_state.rirb_size_selected =
        ((mmio_read8(mmio, X86_64_HDA_REG_RIRBSIZE) & 0x03U) == X86_64_HDA_RING_SIZE_256) ? 1U : 0U;

    mmio_write8(mmio, X86_64_HDA_REG_CORBCTL, X86_64_HDA_CORBCTL_RUN);
    mmio_write8(mmio, X86_64_HDA_REG_RIRBCTL, X86_64_HDA_RIRBCTL_RUN);
    audio_state.corb_running =
        hda_wait8(X86_64_HDA_REG_CORBCTL, X86_64_HDA_CORBCTL_RUN, X86_64_HDA_CORBCTL_RUN);
    audio_state.rirb_running =
        hda_wait8(X86_64_HDA_REG_RIRBCTL, X86_64_HDA_RIRBCTL_RUN, X86_64_HDA_RIRBCTL_RUN);
    audio_state.command_ring_ready =
        ((audio_state.corb_base_programmed != 0U) &&
         (audio_state.rirb_base_programmed != 0U) &&
         (audio_state.corb_size_selected != 0U) &&
         (audio_state.rirb_size_selected != 0U) &&
         (audio_state.corb_read_pointer_reset != 0U) &&
         (audio_state.rirb_write_pointer_reset != 0U) &&
         (audio_state.corb_running != 0U) &&
         (audio_state.rirb_running != 0U))
            ? 1U
            : 0U;
}

static u32 audio_codec_address_from_state(void)
{
    for (u32 codec = 0U; codec < 15U; ++codec)
    {
        if ((audio_state.state_status & (1U << codec)) != 0U)
        {
            return codec;
        }
    }
    return 0U;
}

static u32 audio_issue_immediate_codec_verb(u32 codec, u32 node, u32 verb, u32 payload, u32 *response)
{
    u64 mmio = audio_state.mmio_virtual_address;
    u32 command;

    if ((mmio == 0ULL) || (response == (u32 *)0)) {
        return 0U;
    }

    for (u32 i = 0U; i < X86_64_HDA_SPIN_LIMIT; ++i) {
        if ((mmio_read16(mmio, X86_64_HDA_REG_ICIS) & X86_64_HDA_ICIS_BUSY) == 0U) {
            break;
        }
        if (i + 1U == X86_64_HDA_SPIN_LIMIT) {
            audio_state.codec_immediate_last_status = mmio_read16(mmio, X86_64_HDA_REG_ICIS);
            return 0U;
        }
    }

    mmio_write16(mmio, X86_64_HDA_REG_ICIS, X86_64_HDA_ICIS_RESPONSE_VALID);

    command = ((codec & 0x0FU) << 28U) |
              ((node & 0xFFU) << 20U) |
              ((verb & 0xFFFU) << 8U) |
              (payload & 0xFFU);

    mmio_write32(mmio, X86_64_HDA_REG_ICOI, command);
    mmio_write16(mmio, X86_64_HDA_REG_ICIS, X86_64_HDA_ICIS_BUSY);
    audio_state.codec_immediate_commands_issued++;

    for (u32 i = 0U; i < X86_64_HDA_SPIN_LIMIT; ++i) {
        u32 status = mmio_read16(mmio, X86_64_HDA_REG_ICIS);
        audio_state.codec_immediate_last_status = status;
        if (((status & X86_64_HDA_ICIS_BUSY) == 0U) &&
            ((status & X86_64_HDA_ICIS_RESPONSE_VALID) != 0U)) {
            *response = mmio_read32(mmio, X86_64_HDA_REG_ICII);
            mmio_write16(mmio, X86_64_HDA_REG_ICIS, X86_64_HDA_ICIS_RESPONSE_VALID);
            audio_state.codec_immediate_responses_observed++;
            audio_state.codec_response_observed = 1U;
            return 1U;
        }
    }

    return 0U;
}

static u32 audio_issue_immediate_codec_verb16(u32 codec, u32 node, u32 verb, u32 payload, u32 *response)
{
    u64 mmio = audio_state.mmio_virtual_address;
    u32 command;

    if ((mmio == 0ULL) || (response == (u32 *)0)) {
        return 0U;
    }

    for (u32 i = 0U; i < X86_64_HDA_SPIN_LIMIT; ++i) {
        if ((mmio_read16(mmio, X86_64_HDA_REG_ICIS) & X86_64_HDA_ICIS_BUSY) == 0U) {
            break;
        }
        if (i + 1U == X86_64_HDA_SPIN_LIMIT) {
            audio_state.codec_immediate_last_status = mmio_read16(mmio, X86_64_HDA_REG_ICIS);
            return 0U;
        }
    }

    mmio_write16(mmio, X86_64_HDA_REG_ICIS, X86_64_HDA_ICIS_RESPONSE_VALID);

    command = ((codec & 0x0FU) << 28U) |
              ((node & 0xFFU) << 20U) |
              ((verb & 0x0FU) << 16U) |
              (payload & 0xFFFFU);

    mmio_write32(mmio, X86_64_HDA_REG_ICOI, command);
    mmio_write16(mmio, X86_64_HDA_REG_ICIS, X86_64_HDA_ICIS_BUSY);
    audio_state.codec_immediate_commands_issued++;

    for (u32 i = 0U; i < X86_64_HDA_SPIN_LIMIT; ++i) {
        u32 status = mmio_read16(mmio, X86_64_HDA_REG_ICIS);
        audio_state.codec_immediate_last_status = status;
        if (((status & X86_64_HDA_ICIS_BUSY) == 0U) &&
            ((status & X86_64_HDA_ICIS_RESPONSE_VALID) != 0U)) {
            *response = mmio_read32(mmio, X86_64_HDA_REG_ICII);
            mmio_write16(mmio, X86_64_HDA_REG_ICIS, X86_64_HDA_ICIS_RESPONSE_VALID);
            audio_state.codec_immediate_responses_observed++;
            audio_state.codec_response_observed = 1U;
            return 1U;
        }
    }

    return 0U;
}

static u32 audio_issue_codec_verb(u32 codec, u32 node, u32 verb, u32 payload, u32 *response)
{
    volatile u32 *corb = (volatile u32 *)audio_state.corb_virtual_address;
    volatile u32 *rirb = (volatile u32 *)audio_state.rirb_virtual_address;
    u64 mmio = audio_state.mmio_virtual_address;
    u32 initial_rirb_wp;
    u32 command_index;
    u32 command;
    u32 current_rirb_wp;
    u32 status;
    u32 corb_wp;
    u32 corb_rp;

    if ((audio_state.command_ring_ready == 0U) ||
        (response == (u32 *)0))
    {
        return 0U;
    }

    mmio_write8(mmio, X86_64_HDA_REG_CORBSTS, X86_64_HDA_CORBSTS_MEMORY_ERROR);
    mmio_write8(mmio, X86_64_HDA_REG_RIRBSTS,
                X86_64_HDA_RIRBSTS_RESPONSE_INTERRUPT | X86_64_HDA_RIRBSTS_OVERRUN);

    initial_rirb_wp = mmio_read16(mmio, X86_64_HDA_REG_RIRBWP) & 0x00FFU;
    corb_wp = mmio_read16(mmio, X86_64_HDA_REG_CORBWP) & 0x00FFU;
    corb_rp = mmio_read16(mmio, X86_64_HDA_REG_CORBRP) & 0x00FFU;
    audio_state.codec_last_corb_wp = corb_wp;
    audio_state.codec_last_corb_rp = corb_rp;
    audio_state.codec_last_rirb_wp_before = initial_rirb_wp;
    command_index = (corb_wp + 1U) & 0x00FFU;
    if (command_index == corb_rp)
    {
        return 0U;
    }

    command = ((codec & 0x0FU) << 28U) |
              ((node & 0xFFU) << 20U) |
              ((verb & 0xFFFU) << 8U) |
              (payload & 0xFFU);
    corb[command_index] = command;
    __asm__ volatile("" ::: "memory");
    mmio_write16(mmio, X86_64_HDA_REG_CORBWP, (u16)command_index);
    audio_state.codec_commands_issued++;
    audio_state.codec_probe_command_issued = 1U;

    for (u32 i = 0U; i < X86_64_HDA_SPIN_LIMIT; ++i)
    {
        status = mmio_read8(mmio, X86_64_HDA_REG_RIRBSTS);
        audio_state.codec_last_rirb_status = status;
        if ((status & X86_64_HDA_RIRBSTS_OVERRUN) != 0U)
        {
            mmio_write8(mmio, X86_64_HDA_REG_RIRBSTS,
                        X86_64_HDA_RIRBSTS_RESPONSE_INTERRUPT | X86_64_HDA_RIRBSTS_OVERRUN);
            return 0U;
        }

        current_rirb_wp = mmio_read16(mmio, X86_64_HDA_REG_RIRBWP) & 0x00FFU;
        audio_state.codec_last_rirb_wp_after = current_rirb_wp;
        if (current_rirb_wp != initial_rirb_wp)
        {
            *response = rirb[current_rirb_wp * 2U];
            mmio_write8(mmio, X86_64_HDA_REG_RIRBSTS,
                        X86_64_HDA_RIRBSTS_RESPONSE_INTERRUPT | X86_64_HDA_RIRBSTS_OVERRUN);
            audio_state.codec_responses_observed++;
            audio_state.codec_response_observed = 1U;
            return 1U;
        }
    }

    return audio_issue_immediate_codec_verb(codec, node, verb, payload, response);
}

static u32 audio_widget_type(u32 widget_caps)
{
    return (widget_caps >> 20U) & 0x0FU;
}

static u32 audio_first_output_stream_base(void)
{
    u32 input_streams = (audio_state.global_capabilities >> 8U) & 0x0FU;
    return X86_64_HDA_STREAM_DESCRIPTOR_BASE +
           (input_streams * X86_64_HDA_STREAM_DESCRIPTOR_BYTES);
}

static void audio_enumerate_codec_topology(void)
{
    u32 codec;
    u32 response;
    u32 function_start;
    u32 function_count;

    if (audio_state.command_ring_ready == 0U)
    {
        return;
    }

    codec = audio_codec_address_from_state();
    audio_state.codec_address = codec;

    if (audio_issue_codec_verb(codec, 0U, X86_64_HDA_VERB_GET_PARAMETER,
                               X86_64_HDA_PARAM_VENDOR_ID, &response) == 0U)
    {
        return;
    }
    audio_state.codec_vendor_response = response;

    if (audio_issue_codec_verb(codec, 0U, X86_64_HDA_VERB_GET_PARAMETER,
                               X86_64_HDA_PARAM_NODE_COUNT, &response) == 0U)
    {
        return;
    }
    audio_state.codec_root_node_response = response;
    function_start = (response >> 16U) & 0xFFU;
    function_count = response & 0xFFU;
    audio_state.codec_function_group_start = function_start;
    audio_state.codec_function_group_count = function_count;

    for (u32 i = 0U; i < function_count; ++i)
    {
        u32 node = function_start + i;
        if (audio_issue_codec_verb(codec, node, X86_64_HDA_VERB_GET_PARAMETER,
                                   X86_64_HDA_PARAM_FUNCTION_GROUP_TYPE, &response) == 0U)
        {
            continue;
        }
        if ((response & 0xFFU) == X86_64_HDA_FUNCTION_GROUP_AUDIO)
        {
            audio_state.codec_function_group_node = node;
            audio_state.codec_function_group_type = response;
            audio_state.codec_audio_function_group_found = 1U;
            break;
        }
    }

    if (audio_state.codec_audio_function_group_found == 0U)
    {
        return;
    }

    if (audio_issue_codec_verb(codec, audio_state.codec_function_group_node,
                               X86_64_HDA_VERB_GET_PARAMETER,
                               X86_64_HDA_PARAM_NODE_COUNT, &response) == 0U)
    {
        return;
    }
    audio_state.codec_widget_start = (response >> 16U) & 0xFFU;
    audio_state.codec_widget_count = response & 0xFFU;
    audio_state.codec_topology_ready =
        ((audio_state.codec_vendor_response != 0U) &&
         (audio_state.codec_function_group_count != 0U) &&
         (audio_state.codec_audio_function_group_found != 0U) &&
         (audio_state.codec_widget_count != 0U))
            ? 1U
            : 0U;
}

static void audio_enumerate_output_widgets(void)
{
    u32 codec = audio_state.codec_address;

    if ((audio_state.codec_topology_ready == 0U) ||
        (audio_state.codec_widget_count == 0U)) {
        return;
    }

    for (u32 i = 0U; i < audio_state.codec_widget_count; ++i) {
        u32 node = audio_state.codec_widget_start + i;
        u32 response = 0U;
        u32 type;

        if (audio_issue_codec_verb(codec, node, X86_64_HDA_VERB_GET_PARAMETER,
                                   X86_64_HDA_PARAM_AUDIO_WIDGET_CAPS, &response) == 0U) {
            continue;
        }

        audio_state.codec_widgets_scanned++;
        audio_state.codec_last_widget_node = node;
        audio_state.codec_last_widget_caps = response;
        type = audio_widget_type(response);

        if ((type == X86_64_HDA_WIDGET_TYPE_AUDIO_OUTPUT) &&
            (audio_state.codec_output_widget_found == 0U)) {
            audio_state.codec_output_widget_node = node;
            audio_state.codec_output_widget_caps = response;
            audio_state.codec_output_widget_found = 1U;
        }

        if ((type == X86_64_HDA_WIDGET_TYPE_PIN_COMPLEX) &&
            (audio_state.codec_pin_widget_found == 0U)) {
            audio_state.codec_pin_widget_node = node;
            audio_state.codec_pin_widget_caps = response;
            audio_state.codec_pin_widget_found = 1U;
        }
    }

    audio_state.codec_output_path_ready =
        ((audio_state.codec_widgets_scanned != 0U) &&
         (audio_state.codec_output_widget_found != 0U) &&
         (audio_state.codec_pin_widget_found != 0U)) ? 1U : 0U;
}

static void audio_program_output_stream(void)
{
    u64 mmio = audio_state.mmio_virtual_address;
    u32 stream_base;
    volatile u32 *bdl_words;
    u32 stream_control;

    if ((audio_state.codec_output_path_ready == 0U) ||
        (mmio == 0ULL)) {
        return;
    }

    audio_state.output_stream_index = 0U;
    audio_state.output_stream_tag = X86_64_HDA_STREAM_TAG;
    audio_state.output_stream_base = audio_first_output_stream_base();
    stream_base = audio_state.output_stream_base;

    if (audio_state.output_bdl_page == 0ULL) {
        audio_state.output_bdl_page = x86_64_pmm_alloc_page();
    }
    if (audio_state.output_buffer_page == 0ULL) {
        audio_state.output_buffer_page = x86_64_pmm_alloc_page();
    }
    if ((audio_state.output_bdl_page == X86_64_PMM_INVALID_PAGE) ||
        (audio_state.output_buffer_page == X86_64_PMM_INVALID_PAGE) ||
        (audio_state.output_bdl_page == 0ULL) ||
        (audio_state.output_buffer_page == 0ULL)) {
        audio_state.output_bdl_page = 0ULL;
        audio_state.output_buffer_page = 0ULL;
        return;
    }

    audio_state.output_bdl_virtual_address = X86_64_DIRECT_MAP_BASE + audio_state.output_bdl_page;
    audio_state.output_buffer_virtual_address = X86_64_DIRECT_MAP_BASE + audio_state.output_buffer_page;
    audio_state.output_buffer_bytes = X86_64_HDA_OUTPUT_BUFFER_BYTES;
    clear_page(audio_state.output_bdl_page);
    clear_page(audio_state.output_buffer_page);
    audio_state.output_bdl_allocated = 1U;

    mmio_write8(mmio, stream_base + X86_64_HDA_STREAM_CTL,
                mmio_read8(mmio, stream_base + X86_64_HDA_STREAM_CTL) &
                    (u8)~X86_64_HDA_STREAM_CTL_RUN);
    audio_state.output_stream_stopped =
        hda_wait8(stream_base + X86_64_HDA_STREAM_CTL,
                  X86_64_HDA_STREAM_CTL_RUN,
                  0U);

    mmio_write8(mmio, stream_base + X86_64_HDA_STREAM_CTL,
                X86_64_HDA_STREAM_CTL_SRST);
    (void)hda_wait8(stream_base + X86_64_HDA_STREAM_CTL,
                    X86_64_HDA_STREAM_CTL_SRST,
                    X86_64_HDA_STREAM_CTL_SRST);
    mmio_write8(mmio, stream_base + X86_64_HDA_STREAM_CTL, 0U);
    audio_state.output_stream_reset_ready =
        hda_wait8(stream_base + X86_64_HDA_STREAM_CTL,
                  X86_64_HDA_STREAM_CTL_SRST,
                  0U);

    if ((audio_state.output_stream_stopped == 0U) ||
        (audio_state.output_stream_reset_ready == 0U)) {
        return;
    }

    mmio_write8(mmio, stream_base + X86_64_HDA_STREAM_STS,
                X86_64_HDA_STREAM_STATUS_CLEAR);

    bdl_words = (volatile u32 *)audio_state.output_bdl_virtual_address;
    bdl_words[0] = lower32(audio_state.output_buffer_page);
    bdl_words[1] = upper32(audio_state.output_buffer_page);
    bdl_words[2] = X86_64_HDA_OUTPUT_BUFFER_BYTES;
    bdl_words[3] = X86_64_HDA_BDL_IOC;
    __asm__ volatile ("" ::: "memory");

    audio_state.output_bdl_programmed =
        ((bdl_words[0] == lower32(audio_state.output_buffer_page)) &&
         (bdl_words[1] == upper32(audio_state.output_buffer_page)) &&
         (bdl_words[2] == X86_64_HDA_OUTPUT_BUFFER_BYTES) &&
         (bdl_words[3] == X86_64_HDA_BDL_IOC)) ? 1U : 0U;

    mmio_write32(mmio, stream_base + X86_64_HDA_STREAM_CBL,
                 X86_64_HDA_OUTPUT_BUFFER_BYTES);
    mmio_write16(mmio, stream_base + X86_64_HDA_STREAM_LVI, 0U);
    mmio_write32(mmio, stream_base + X86_64_HDA_STREAM_BDPL,
                 lower32(audio_state.output_bdl_page));
    mmio_write32(mmio, stream_base + X86_64_HDA_STREAM_BDPU,
                 upper32(audio_state.output_bdl_page));

    audio_state.output_buffer_programmed =
        ((mmio_read32(mmio, stream_base + X86_64_HDA_STREAM_CBL) == X86_64_HDA_OUTPUT_BUFFER_BYTES) &&
         (mmio_read16(mmio, stream_base + X86_64_HDA_STREAM_LVI) == 0U) &&
         (mmio_read32(mmio, stream_base + X86_64_HDA_STREAM_BDPL) == lower32(audio_state.output_bdl_page)) &&
         (mmio_read32(mmio, stream_base + X86_64_HDA_STREAM_BDPU) == upper32(audio_state.output_bdl_page))) ? 1U : 0U;

    mmio_write16(mmio, stream_base + X86_64_HDA_STREAM_FORMAT,
                 X86_64_HDA_OUTPUT_FORMAT_48K_16_STEREO);
    audio_state.output_format_programmed =
        (mmio_read16(mmio, stream_base + X86_64_HDA_STREAM_FORMAT) ==
         X86_64_HDA_OUTPUT_FORMAT_48K_16_STEREO) ? 1U : 0U;

    stream_control = ((X86_64_HDA_STREAM_TAG & 0x0FU) << X86_64_HDA_STREAM_TAG_SHIFT);
    mmio_write32(mmio, stream_base + X86_64_HDA_STREAM_CTL, stream_control);

    audio_state.output_stream_ready =
        ((audio_state.output_bdl_allocated != 0U) &&
         (audio_state.output_bdl_programmed != 0U) &&
         (audio_state.output_buffer_programmed != 0U) &&
         (audio_state.output_format_programmed != 0U)) ? 1U : 0U;
}

static void audio_fill_output_test_tone(void)
{
    volatile u16 *samples = (volatile u16 *)audio_state.output_buffer_virtual_address;
    u32 sample_count = audio_state.output_buffer_bytes / 2U;

    if ((audio_state.output_buffer_virtual_address == 0ULL) ||
        (audio_state.output_buffer_bytes == 0U)) {
        return;
    }

    for (u32 i = 0U; i + 1U < sample_count; i += 2U) {
        u16 sample = (((i / 2U) % X86_64_HDA_OUTPUT_TEST_TONE_PERIOD) <
                      (X86_64_HDA_OUTPUT_TEST_TONE_PERIOD / 2U)) ?
            X86_64_HDA_OUTPUT_TEST_TONE_HIGH :
            X86_64_HDA_OUTPUT_TEST_TONE_LOW;

        samples[i] = sample;
        samples[i + 1U] = sample;
    }

    __asm__ volatile ("" ::: "memory");
    audio_state.output_test_tone_filled = 1U;
}

static void audio_program_codec_output_path(void)
{
    u32 response = 0U;
    u32 stream_channel_payload;

    if ((audio_state.output_stream_ready == 0U) ||
        (audio_state.codec_output_widget_found == 0U) ||
        (audio_state.codec_pin_widget_found == 0U)) {
        return;
    }

    stream_channel_payload = (audio_state.output_stream_tag & 0x0FU) << 4U;

    audio_state.output_converter_stream_set =
        audio_issue_codec_verb(audio_state.codec_address,
                               audio_state.codec_output_widget_node,
                               X86_64_HDA_VERB_SET_STREAM_CHANNEL,
                               stream_channel_payload,
                               &response);

    audio_state.output_converter_format_set =
        audio_issue_immediate_codec_verb16(audio_state.codec_address,
                                           audio_state.codec_output_widget_node,
                                           X86_64_HDA_VERB_SET_CONVERTER_FORMAT,
                                           X86_64_HDA_OUTPUT_FORMAT_48K_16_STEREO,
                                           &response);

    audio_state.output_pin_output_enabled =
        audio_issue_codec_verb(audio_state.codec_address,
                               audio_state.codec_pin_widget_node,
                               X86_64_HDA_VERB_SET_PIN_WIDGET_CONTROL,
                               X86_64_HDA_PIN_CONTROL_OUTPUT_ENABLE,
                               &response);

    audio_state.output_eapd_enabled =
        audio_issue_codec_verb(audio_state.codec_address,
                               audio_state.codec_pin_widget_node,
                               X86_64_HDA_VERB_SET_EAPD_BTL_ENABLE,
                               X86_64_HDA_EAPD_ENABLE,
                               &response);

    audio_state.output_codec_programming_ready =
        ((audio_state.output_converter_stream_set != 0U) &&
         (audio_state.output_converter_format_set != 0U) &&
         (audio_state.output_pin_output_enabled != 0U)) ? 1U : 0U;
}

static void audio_start_output_stream(void)
{
    u64 mmio = audio_state.mmio_virtual_address;
    u32 stream_base = audio_state.output_stream_base;
    u32 stream_control;
    u32 lpib_before;
    u32 lpib_after;

    if ((audio_state.output_codec_programming_ready == 0U) ||
        (audio_state.output_test_tone_filled == 0U) ||
        (stream_base == 0U)) {
        return;
    }

    lpib_before = mmio_read32(mmio, stream_base + X86_64_HDA_STREAM_LPIB);
    audio_state.output_stream_lpib_before = lpib_before;

    stream_control = ((audio_state.output_stream_tag & 0x0FU) << X86_64_HDA_STREAM_TAG_SHIFT) |
                     X86_64_HDA_STREAM_CTL_RUN;
    mmio_write32(mmio, stream_base + X86_64_HDA_STREAM_CTL, stream_control);

    audio_state.output_stream_started = 1U;

    lpib_after = lpib_before;
    for (u32 i = 0U; i < X86_64_HDA_OUTPUT_LPIB_SAMPLE_SPINS; ++i) {
        lpib_after = mmio_read32(mmio, stream_base + X86_64_HDA_STREAM_LPIB);
        if (lpib_after != lpib_before) {
            break;
        }
    }

    audio_state.output_stream_run_latched =
        ((mmio_read8(mmio, stream_base + X86_64_HDA_STREAM_CTL) &
          X86_64_HDA_STREAM_CTL_RUN) != 0U) ? 1U : 0U;
    audio_state.output_stream_lpib_after = lpib_after;
    audio_state.output_stream_lpib = lpib_after;
    audio_state.output_stream_lpib_sampled = 1U;
    audio_state.output_stream_lpib_advanced =
        (lpib_after != lpib_before) ? 1U : 0U;
    audio_state.output_runtime_ready =
        ((audio_state.output_stream_started != 0U) &&
         (audio_state.output_stream_run_latched != 0U) &&
         (audio_state.output_stream_lpib_sampled != 0U)) ? 1U : 0U;
}

static void audio_initialize_hda_command_engine(void)
{
    audio_reset_controller();
    audio_allocate_command_rings();
    audio_program_command_rings();
    audio_enumerate_codec_topology();
    audio_enumerate_output_widgets();
    audio_program_output_stream();
    audio_fill_output_test_tone();
    audio_program_codec_output_path();
    audio_start_output_stream();
    audio_state.driver_foundation_ready =
        ((audio_state.controller_found != 0U) &&
         (audio_state.mmio_bar_ready != 0U) &&
         (audio_state.mmio_mapped != 0U) &&
         (audio_state.memory_space_enabled != 0U) &&
         (audio_state.bus_master_enabled != 0U) &&
         (audio_state.registers_read != 0U) &&
         (audio_state.global_capabilities != 0U) &&
         (audio_state.version_major != 0U) &&
         (audio_state.controller_reset_ready != 0U) &&
         (audio_state.command_ring_ready != 0U) &&
         (audio_state.codec_probe_command_issued != 0U) &&
         (audio_state.codec_topology_ready != 0U) &&
         (audio_state.codec_output_path_ready != 0U) &&
         (audio_state.output_stream_ready != 0U) &&
         (audio_state.output_test_tone_filled != 0U) &&
         (audio_state.output_codec_programming_ready != 0U)) ? 1U : 0U;
}

static void audio_apply_mapping_and_report(const struct x86_64_paging_builder_state *builder)
{
    audio_scan_pci();

    if ((builder != 0) &&
        (audio_state.mmio_bar_ready != 0U) &&
        (mmio_in_builder_window(builder, audio_state.mmio_base) != 0U))
    {
        audio_state.mmio_virtual_address =
            builder->ahci_mmio_virtual_base +
            (audio_state.mmio_base - builder->ahci_mmio_physical_base);
        audio_state.mmio_mapped = 1U;
        audio_read_hda_registers();
        audio_initialize_hda_command_engine();
    }

    x86_64_serial_write_line("x86_64 audio foundation online");
    x86_64_serial_write_u32("Audio PCI ready: ", audio_state.pci_ready);
    x86_64_serial_write_u32("Audio controllers: ", audio_state.controllers);
    x86_64_serial_write_u32("Audio HDA controller found: ", audio_state.controller_found);
    x86_64_serial_write_u32("Audio HDA bus: ", audio_state.bus);
    x86_64_serial_write_u32("Audio HDA device: ", audio_state.device);
    x86_64_serial_write_u32("Audio HDA function: ", audio_state.function);
    x86_64_serial_write_hex32("Audio HDA vendor: 0x", audio_state.vendor_id);
    x86_64_serial_write_hex32("Audio HDA device id: 0x", audio_state.device_id);
    x86_64_serial_write_hex32("Audio HDA BAR0 raw: 0x", audio_state.bar0_raw);
    x86_64_serial_write_u32("Audio HDA BAR0 memory: ", audio_state.bar0_memory);
    x86_64_serial_write_u32("Audio HDA BAR0 64-bit: ", audio_state.bar0_64bit);
    x86_64_serial_write_hex64("Audio HDA MMIO base: 0x", audio_state.mmio_base);
    x86_64_serial_write_hex64("Audio HDA MMIO virtual: 0x", audio_state.mmio_virtual_address);
    x86_64_serial_write_u32("Audio HDA memory space enabled: ", audio_state.memory_space_enabled);
    x86_64_serial_write_u32("Audio HDA bus master enabled: ", audio_state.bus_master_enabled);
    x86_64_serial_write_u32("Audio HDA interrupt line: ", audio_state.interrupt_line);
    x86_64_serial_write_u32("Audio HDA interrupt pin: ", audio_state.interrupt_pin);
    x86_64_serial_write_u32("Audio HDA MMIO BAR ready: ", audio_state.mmio_bar_ready);
    x86_64_serial_write_u32("Audio HDA MMIO mapped: ", audio_state.mmio_mapped);
    x86_64_serial_write_u32("Audio HDA registers read: ", audio_state.registers_read);
    x86_64_serial_write_hex32("Audio HDA GCAP: 0x", audio_state.global_capabilities);
    x86_64_serial_write_u32("Audio HDA version major: ", audio_state.version_major);
    x86_64_serial_write_u32("Audio HDA version minor: ", audio_state.version_minor);
    x86_64_serial_write_u32("Audio HDA output payload: ", audio_state.output_payload_capability);
    x86_64_serial_write_u32("Audio HDA input payload: ", audio_state.input_payload_capability);
    x86_64_serial_write_hex32("Audio HDA GCTL: 0x", audio_state.global_control);
    x86_64_serial_write_hex32("Audio HDA STATESTS: 0x", audio_state.state_status);
    x86_64_serial_write_hex32("Audio HDA INTCTL: 0x", audio_state.interrupt_control);
    x86_64_serial_write_hex32("Audio HDA INTSTS: 0x", audio_state.interrupt_status);
    x86_64_serial_write_u32("Audio HDA CORB size register: ", audio_state.corb_size);
    x86_64_serial_write_u32("Audio HDA RIRB size register: ", audio_state.rirb_size);
    x86_64_serial_write_u32("Audio HDA codec status known: ", audio_state.codec_status_known);
    x86_64_serial_write_u32("Audio HDA controller reset attempted: ", audio_state.controller_reset_attempted);
    x86_64_serial_write_u32("Audio HDA controller reset ready: ", audio_state.controller_reset_ready);
    x86_64_serial_write_hex64("Audio HDA CORB page: 0x", audio_state.corb_page);
    x86_64_serial_write_hex64("Audio HDA RIRB page: 0x", audio_state.rirb_page);
    x86_64_serial_write_u32("Audio HDA CORB entries: ", audio_state.corb_entries);
    x86_64_serial_write_u32("Audio HDA RIRB entries: ", audio_state.rirb_entries);
    x86_64_serial_write_u32("Audio HDA ring pages allocated: ", audio_state.ring_pages_allocated);
    x86_64_serial_write_u32("Audio HDA CORB base programmed: ", audio_state.corb_base_programmed);
    x86_64_serial_write_u32("Audio HDA RIRB base programmed: ", audio_state.rirb_base_programmed);
    x86_64_serial_write_u32("Audio HDA CORB size selected: ", audio_state.corb_size_selected);
    x86_64_serial_write_u32("Audio HDA RIRB size selected: ", audio_state.rirb_size_selected);
    x86_64_serial_write_u32("Audio HDA CORB read pointer reset: ", audio_state.corb_read_pointer_reset);
    x86_64_serial_write_u32("Audio HDA RIRB write pointer reset: ", audio_state.rirb_write_pointer_reset);
    x86_64_serial_write_u32("Audio HDA CORB running: ", audio_state.corb_running);
    x86_64_serial_write_u32("Audio HDA RIRB running: ", audio_state.rirb_running);
    x86_64_serial_write_u32("Audio HDA command ring ready: ", audio_state.command_ring_ready);
    x86_64_serial_write_u32("Audio HDA codec probe command issued: ", audio_state.codec_probe_command_issued);
    x86_64_serial_write_u32("Audio HDA codec response observed: ", audio_state.codec_response_observed);
    x86_64_serial_write_u32("Audio HDA codec address: ", audio_state.codec_address);
    x86_64_serial_write_u32("Audio HDA codec commands issued: ", audio_state.codec_commands_issued);
    x86_64_serial_write_u32("Audio HDA codec responses observed: ", audio_state.codec_responses_observed);
    x86_64_serial_write_u32("Audio HDA last CORB WP: ", audio_state.codec_last_corb_wp);
    x86_64_serial_write_u32("Audio HDA last CORB RP: ", audio_state.codec_last_corb_rp);
    x86_64_serial_write_u32("Audio HDA last RIRB WP before: ", audio_state.codec_last_rirb_wp_before);
    x86_64_serial_write_u32("Audio HDA last RIRB WP after: ", audio_state.codec_last_rirb_wp_after);
    x86_64_serial_write_hex32("Audio HDA last RIRB status: 0x", audio_state.codec_last_rirb_status);
    x86_64_serial_write_u32("Audio HDA immediate commands issued: ", audio_state.codec_immediate_commands_issued);
    x86_64_serial_write_u32("Audio HDA immediate responses observed: ", audio_state.codec_immediate_responses_observed);
    x86_64_serial_write_hex32("Audio HDA immediate last status: 0x", audio_state.codec_immediate_last_status);
    x86_64_serial_write_hex32("Audio HDA codec vendor response: 0x", audio_state.codec_vendor_response);
    x86_64_serial_write_hex32("Audio HDA codec revision response: 0x", audio_state.codec_revision_response);
    x86_64_serial_write_hex32("Audio HDA root node response: 0x", audio_state.codec_root_node_response);
    x86_64_serial_write_u32("Audio HDA function group start: ", audio_state.codec_function_group_start);
    x86_64_serial_write_u32("Audio HDA function group count: ", audio_state.codec_function_group_count);
    x86_64_serial_write_u32("Audio HDA audio function group node: ", audio_state.codec_function_group_node);
    x86_64_serial_write_hex32("Audio HDA audio function group type: 0x", audio_state.codec_function_group_type);
    x86_64_serial_write_u32("Audio HDA audio function group found: ", audio_state.codec_audio_function_group_found);
    x86_64_serial_write_u32("Audio HDA widget start: ", audio_state.codec_widget_start);
    x86_64_serial_write_u32("Audio HDA widget count: ", audio_state.codec_widget_count);
    x86_64_serial_write_u32("Audio HDA widgets scanned: ", audio_state.codec_widgets_scanned);
    x86_64_serial_write_u32("Audio HDA last widget node: ", audio_state.codec_last_widget_node);
    x86_64_serial_write_hex32("Audio HDA last widget caps: 0x", audio_state.codec_last_widget_caps);
    x86_64_serial_write_u32("Audio HDA output widget node: ", audio_state.codec_output_widget_node);
    x86_64_serial_write_hex32("Audio HDA output widget caps: 0x", audio_state.codec_output_widget_caps);
    x86_64_serial_write_u32("Audio HDA output widget found: ", audio_state.codec_output_widget_found);
    x86_64_serial_write_u32("Audio HDA pin widget node: ", audio_state.codec_pin_widget_node);
    x86_64_serial_write_hex32("Audio HDA pin widget caps: 0x", audio_state.codec_pin_widget_caps);
    x86_64_serial_write_u32("Audio HDA pin widget found: ", audio_state.codec_pin_widget_found);
    x86_64_serial_write_u32("Audio HDA output path ready: ", audio_state.codec_output_path_ready);
    x86_64_serial_write_u32("Audio HDA output stream index: ", audio_state.output_stream_index);
    x86_64_serial_write_u32("Audio HDA output stream tag: ", audio_state.output_stream_tag);
    x86_64_serial_write_u32("Audio HDA output stream base: ", audio_state.output_stream_base);
    x86_64_serial_write_hex64("Audio HDA output BDL page: 0x", audio_state.output_bdl_page);
    x86_64_serial_write_hex64("Audio HDA output buffer page: 0x", audio_state.output_buffer_page);
    x86_64_serial_write_u32("Audio HDA output buffer bytes: ", audio_state.output_buffer_bytes);
    x86_64_serial_write_u32("Audio HDA output stream stopped: ", audio_state.output_stream_stopped);
    x86_64_serial_write_u32("Audio HDA output stream reset ready: ", audio_state.output_stream_reset_ready);
    x86_64_serial_write_u32("Audio HDA output BDL allocated: ", audio_state.output_bdl_allocated);
    x86_64_serial_write_u32("Audio HDA output BDL programmed: ", audio_state.output_bdl_programmed);
    x86_64_serial_write_u32("Audio HDA output buffer programmed: ", audio_state.output_buffer_programmed);
    x86_64_serial_write_u32("Audio HDA output format programmed: ", audio_state.output_format_programmed);
    x86_64_serial_write_u32("Audio HDA output test tone filled: ", audio_state.output_test_tone_filled);
    x86_64_serial_write_u32("Audio HDA output converter stream set: ", audio_state.output_converter_stream_set);
    x86_64_serial_write_u32("Audio HDA output converter format set: ", audio_state.output_converter_format_set);
    x86_64_serial_write_u32("Audio HDA output pin enabled: ", audio_state.output_pin_output_enabled);
    x86_64_serial_write_u32("Audio HDA output EAPD enabled: ", audio_state.output_eapd_enabled);
    x86_64_serial_write_u32("Audio HDA output codec programming ready: ", audio_state.output_codec_programming_ready);
    x86_64_serial_write_u32("Audio HDA output stream started: ", audio_state.output_stream_started);
    x86_64_serial_write_u32("Audio HDA output stream RUN latched: ", audio_state.output_stream_run_latched);
    x86_64_serial_write_u32("Audio HDA output stream LPIB: ", audio_state.output_stream_lpib);
    x86_64_serial_write_u32("Audio HDA output stream LPIB sampled: ", audio_state.output_stream_lpib_sampled);
    x86_64_serial_write_u32("Audio HDA output stream LPIB before: ", audio_state.output_stream_lpib_before);
    x86_64_serial_write_u32("Audio HDA output stream LPIB after: ", audio_state.output_stream_lpib_after);
    x86_64_serial_write_u32("Audio HDA output stream LPIB advanced: ", audio_state.output_stream_lpib_advanced);
    x86_64_serial_write_u32("Audio HDA output stream ready: ", audio_state.output_stream_ready);
    x86_64_serial_write_u32("Audio HDA output runtime ready: ", audio_state.output_runtime_ready);
    x86_64_serial_write_u32("Audio HDA codec topology ready: ", audio_state.codec_topology_ready);
    x86_64_serial_write_u32("Audio driver foundation ready: ", audio_state.driver_foundation_ready);
}

static void read_nvme_registers(struct x86_64_storage_hw_state *state)
{
    u32 cap_low;
    u32 cap_high;

    if ((state->nvme_mmio_mapped == 0U) ||
        (state->nvme_mmio_virtual_address == 0ULL))
    {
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
         (state->nvme_version != 0U))
            ? 1U
            : 0U;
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
    state->xhci_controller_found = 0U;
    state->xhci_bar0_raw = 0U;
    state->xhci_bar1_raw = 0U;
    state->xhci_bar0_memory = 0U;
    state->xhci_bar0_64bit = 0U;
    state->xhci_mmio_base = 0ULL;
    state->xhci_mmio_bar_ready = 0U;

    if (pci_state == 0)
    {
        return;
    }

    state->pci_ready = pci_state->initialized;
    state->pci_devices = pci_state->devices_found;
    state->storage_controllers = pci_state->storage_controllers;
    state->ahci_controllers = pci_state->ahci_controllers;
    state->nvme_controllers = pci_state->nvme_controllers;

    if (pci_state->first_ahci_found != 0U)
    {
        state->ahci_controller_found = 1U;
        state->ahci_bar5_raw = pci_state->first_ahci.bar5;
        if (ahci_bar_is_memory(state->ahci_bar5_raw) != 0U)
        {
            state->ahci_mmio_base = (u64)(state->ahci_bar5_raw & X86_64_PCI_BAR_MEM_MASK);
            state->ahci_mmio_bar_ready = 1U;
        }
    }

    if (pci_state->first_nvme_found != 0U)
    {
        state->nvme_controller_found = 1U;
        state->nvme_bar0_raw = pci_state->first_nvme.bar0;
        state->nvme_bar1_raw = pci_state->first_nvme.bar1;
        state->nvme_bar0_memory = ahci_bar_is_memory(state->nvme_bar0_raw);
        state->nvme_bar0_64bit = bar_is_64bit_memory(state->nvme_bar0_raw);
        state->nvme_memory_space_enabled =
            ((pci_state->first_nvme.command & X86_64_PCI_COMMAND_MEMORY_SPACE) != 0U) ? 1U : 0U;
        state->nvme_bus_master_enabled =
            ((pci_state->first_nvme.command & X86_64_PCI_COMMAND_BUS_MASTER) != 0U) ? 1U : 0U;
        if (state->nvme_bar0_memory != 0U)
        {
            state->nvme_mmio_base = nvme_bar_base(state->nvme_bar0_raw,
                                                  state->nvme_bar1_raw);
            state->nvme_mmio_bar_ready = (state->nvme_mmio_base != 0ULL) ? 1U : 0U;
        }
    }

    if (pci_state->first_xhci_found != 0U)
    {
        state->xhci_controller_found = 1U;
        state->xhci_bar0_raw = pci_state->first_xhci.bar0;
        state->xhci_bar1_raw = pci_state->first_xhci.bar1;
        state->xhci_bar0_memory = ahci_bar_is_memory(state->xhci_bar0_raw);
        state->xhci_bar0_64bit = bar_is_64bit_memory(state->xhci_bar0_raw);
        state->xhci_mmio_base = pci_state->usb_xhci_mmio_base;
        state->xhci_mmio_bar_ready =
            ((state->xhci_bar0_memory != 0U) &&
             (state->xhci_mmio_base != 0ULL)) ? 1U : 0U;
    }

    state->initialized = 1U;
    x86_64_storage_hw_publish_state(state);
}

void x86_64_storage_hw_apply_ahci_mapping(struct x86_64_storage_hw_state *state,
                                          const struct x86_64_paging_builder_state *builder)
{
    if ((state == 0) || (builder == 0))
    {
        return;
    }

    if ((state->ahci_mmio_bar_ready != 0U) &&
        (mmio_in_builder_window(builder, state->ahci_mmio_base) != 0U))
    {
        state->ahci_mmio_virtual_address =
            builder->ahci_mmio_virtual_base +
            (state->ahci_mmio_base - builder->ahci_mmio_physical_base);
        state->ahci_mmio_mapped = 1U;
    }

    if ((state->nvme_mmio_bar_ready != 0U) &&
        (mmio_in_builder_window(builder, state->nvme_mmio_base) != 0U))
    {
        state->nvme_mmio_virtual_address =
            builder->ahci_mmio_virtual_base +
            (state->nvme_mmio_base - builder->ahci_mmio_physical_base);
        state->nvme_mmio_mapped = 1U;
        read_nvme_registers(state);
    }

    x86_64_pci_apply_e1000_mmio_mapping(builder);
    x86_64_pci_apply_xhci_mmio_mapping(builder);
    audio_apply_mapping_and_report(builder);
    x86_64_storage_hw_publish_state(state);
}

void x86_64_storage_hw_publish_state(const struct x86_64_storage_hw_state *state)
{
    if (state == (const struct x86_64_storage_hw_state *)0) {
        return;
    }

    published_storage_hw_state = *state;
}

const struct x86_64_storage_hw_state *x86_64_storage_hw_get_state(void)
{
    return &published_storage_hw_state;
}

void x86_64_audio_get_runtime_status(struct x86_64_audio_runtime_status *status)
{
    if (status == (struct x86_64_audio_runtime_status *)0) {
        return;
    }

    status->hda_controller_found = audio_state.controller_found;
    status->hda_controller_ready =
        ((audio_state.controller_found != 0U) &&
         (audio_state.mmio_bar_ready != 0U) &&
         (audio_state.mmio_mapped != 0U) &&
         (audio_state.controller_reset_ready != 0U) &&
         (audio_state.command_ring_ready != 0U)) ? 1U : 0U;
    status->codec_topology_ready = audio_state.codec_topology_ready;
    status->output_path_ready = audio_state.codec_output_path_ready;
    status->output_stream_ready = audio_state.output_stream_ready;
    status->output_runtime_ready = audio_state.output_runtime_ready;
    status->stream_started = audio_state.output_stream_started;
    status->run_latched = audio_state.output_stream_run_latched;
    status->lpib_sampled = audio_state.output_stream_lpib_sampled;
    status->lpib_before = audio_state.output_stream_lpib_before;
    status->lpib_after = audio_state.output_stream_lpib_after;
    status->lpib_advanced = audio_state.output_stream_lpib_advanced;
    status->driver_foundation_ready = audio_state.driver_foundation_ready;
}
