#include "pci.h"

#include "console.h"
#include "paging_builder.h"
#include "pmm.h"

#define X86_64_PCI_CONFIG_ADDRESS 0x0CF8U
#define X86_64_PCI_CONFIG_DATA 0x0CFCU
#define X86_64_PCI_ENABLE 0x80000000U
#define X86_64_PCI_MAX_BUS 256U
#define X86_64_PCI_MAX_DEVICE 32U
#define X86_64_PCI_MAX_FUNCTION 8U
#define X86_64_PCI_CLASS_STORAGE 0x01U
#define X86_64_PCI_CLASS_NETWORK 0x02U
#define X86_64_PCI_CLASS_SERIAL_BUS 0x0CU
#define X86_64_PCI_SUBCLASS_SATA 0x06U
#define X86_64_PCI_PROGIF_AHCI 0x01U
#define X86_64_PCI_SUBCLASS_NVM 0x08U
#define X86_64_PCI_SUBCLASS_ETHERNET 0x00U
#define X86_64_PCI_SUBCLASS_USB 0x03U
#define X86_64_PCI_USB_UHCI 0x00U
#define X86_64_PCI_USB_OHCI 0x10U
#define X86_64_PCI_USB_EHCI 0x20U
#define X86_64_PCI_USB_XHCI 0x30U
#define X86_64_PCI_VENDOR_INTEL 0x8086U
#define X86_64_PCI_DEVICE_E1000_82540EM 0x100EU
#define X86_64_PCI_DEVICE_E1000_82545EM 0x100FU
#define X86_64_PCI_BAR_IO_SPACE 0x00000001U
#define X86_64_PCI_BAR_MEM_MASK 0xFFFFFFF0U
#define X86_64_PCI_BAR_IO_MASK 0xFFFFFFFCU
#define X86_64_PCI_BAR_MEM_TYPE_MASK 0x00000006U
#define X86_64_PCI_BAR_MEM_TYPE_64 0x00000004U
#define X86_64_PCI_BAR_PREFETCHABLE 0x00000008U
#define X86_64_PCI_COMMAND_IO_SPACE 0x0001U
#define X86_64_PCI_COMMAND_MEMORY_SPACE 0x0002U
#define X86_64_PCI_COMMAND_BUS_MASTER 0x0004U
#define X86_64_PCI_COMMAND_E1000_REQUIRED \
    (X86_64_PCI_COMMAND_IO_SPACE | X86_64_PCI_COMMAND_MEMORY_SPACE | X86_64_PCI_COMMAND_BUS_MASTER)
#define X86_64_PCI_COMMAND_NVME_REQUIRED \
    (X86_64_PCI_COMMAND_MEMORY_SPACE | X86_64_PCI_COMMAND_BUS_MASTER)
#define X86_64_PCI_COMMAND_XHCI_REQUIRED \
    (X86_64_PCI_COMMAND_MEMORY_SPACE | X86_64_PCI_COMMAND_BUS_MASTER)
#define X86_64_XHCI_CAP_CAPLENGTH 0x00U
#define X86_64_XHCI_CAP_HCSPARAMS1 0x04U
#define X86_64_XHCI_CAP_HCSPARAMS2 0x08U
#define X86_64_XHCI_CAP_HCCPARAMS1 0x10U
#define X86_64_XHCI_OP_USBCMD 0x00U
#define X86_64_XHCI_OP_USBSTS 0x04U
#define X86_64_XHCI_OP_PORT_BASE 0x400U
#define X86_64_XHCI_OP_PORT_STRIDE 0x10U
#define X86_64_XHCI_PORTSC_CCS (1U << 0U)
#define X86_64_XHCI_PORTSC_PED (1U << 1U)
#define X86_64_E1000_REG_CTRL 0x0000U
#define X86_64_E1000_REG_RCTL 0x0100U
#define X86_64_E1000_REG_TCTL 0x0400U
#define X86_64_E1000_REG_TIPG 0x0410U
#define X86_64_E1000_REG_STATUS 0x0008U
#define X86_64_E1000_REG_RDBAL 0x2800U
#define X86_64_E1000_REG_RDBAH 0x2804U
#define X86_64_E1000_REG_RDLEN 0x2808U
#define X86_64_E1000_REG_RDH 0x2810U
#define X86_64_E1000_REG_RDT 0x2818U
#define X86_64_E1000_REG_TDBAL 0x3800U
#define X86_64_E1000_REG_TDBAH 0x3804U
#define X86_64_E1000_REG_TDLEN 0x3808U
#define X86_64_E1000_REG_TDH 0x3810U
#define X86_64_E1000_REG_TDT 0x3818U
#define X86_64_E1000_REG_RAL0 0x5400U
#define X86_64_E1000_REG_RAH0 0x5404U
#define X86_64_E1000_STATUS_LINK_UP 0x00000002U
#define X86_64_E1000_RAH_ADDRESS_MASK 0x0000FFFFU
#define X86_64_E1000_RCTL_EN (1U << 1U)
#define X86_64_E1000_RCTL_BAM (1U << 15U)
#define X86_64_E1000_RCTL_SECRC (1U << 26U)
#define X86_64_E1000_TCTL_EN (1U << 1U)
#define X86_64_E1000_TCTL_PSP (1U << 3U)
#define X86_64_E1000_TCTL_CT_SHIFT 4U
#define X86_64_E1000_TCTL_COLD_SHIFT 12U
#define X86_64_E1000_TX_CMD_EOP (1U << 0U)
#define X86_64_E1000_TX_CMD_IFCS (1U << 1U)
#define X86_64_E1000_TX_CMD_RS (1U << 3U)
#define X86_64_E1000_TX_STATUS_DD (1U << 0U)
#define X86_64_E1000_RX_STATUS_DD (1U << 0U)
#define X86_64_E1000_PACKET_BUFFER_BYTES X86_64_PAGE_SIZE
#define X86_64_E1000_DIAGNOSTIC_FRAME_BYTES 60U
#define X86_64_E1000_TX_COMPLETION_SPINS 100000U

struct x86_64_e1000_rx_descriptor {
    volatile u64 address;
    volatile u16 length;
    volatile u16 checksum;
    volatile u8 status;
    volatile u8 errors;
    volatile u16 special;
};

struct x86_64_e1000_tx_descriptor {
    volatile u64 address;
    volatile u16 length;
    volatile u8 checksum_offset;
    volatile u8 command;
    volatile u8 status;
    volatile u8 checksum_start;
    volatile u16 special;
};

static struct x86_64_pci_state *last_pci_scan_state;
static struct x86_64_pci_state published_pci_state;

static inline void outl(u16 port, u32 value)
{
    __asm__ volatile ("outl %0, %1" : : "a"(value), "Nd"(port));
}

static inline u32 inl(u16 port)
{
    u32 value;
    __asm__ volatile ("inl %1, %0" : "=a"(value) : "Nd"(port));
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

static u32 e1000_mmio_read32(u64 mmio_base, u32 register_offset)
{
    volatile const u32 *register32 = (volatile const u32 *)(mmio_base + (u64)register_offset);
    return *register32;
}

static void e1000_mmio_write32(u64 mmio_base, u32 register_offset, u32 value)
{
    volatile u32 *register32 = (volatile u32 *)(mmio_base + (u64)register_offset);
    *register32 = value;
    __asm__ volatile ("" ::: "memory");
}

static u32 lower32(u64 value)
{
    return (u32)(value & 0xFFFFFFFFULL);
}

static u32 upper32(u64 value)
{
    return (u32)((value >> 32U) & 0xFFFFFFFFULL);
}

static void clear_bytes(void *ptr, usize size)
{
    u8 *bytes = (u8 *)ptr;
    for (usize i = 0U; i < size; ++i) {
        bytes[i] = 0U;
    }
}

static void clear_page(u64 page)
{
    clear_bytes((void *)page, X86_64_PAGE_SIZE);
}

static u32 allocate_dma_page(u64 *page)
{
    u64 allocated = x86_64_pmm_alloc_page();
    if (allocated == X86_64_PMM_INVALID_PAGE) {
        *page = 0ULL;
        return 0U;
    }

    clear_page(allocated);
    *page = allocated;
    return 1U;
}

static u64 align_down_huge(u64 value)
{
    return value & ~(X86_64_HUGE_PAGE_SIZE - 1ULL);
}

static u32 enable_e1000_command(u32 bus, u32 device, u32 function, u32 command_status)
{
    u32 command = command_status & 0xFFFFU;
    u32 status = command_status & 0xFFFF0000U;
    command |= X86_64_PCI_COMMAND_E1000_REQUIRED;
    pci_write32(bus, device, function, 0x04U, status | command);
    return pci_read32(bus, device, function, 0x04U);
}

static u32 enable_nvme_command(u32 bus, u32 device, u32 function, u32 command_status)
{
    u32 command = command_status & 0xFFFFU;
    u32 status = command_status & 0xFFFF0000U;
    command |= X86_64_PCI_COMMAND_NVME_REQUIRED;
    pci_write32(bus, device, function, 0x04U, status | command);
    return pci_read32(bus, device, function, 0x04U);
}

static u32 enable_xhci_command(u32 bus, u32 device, u32 function, u32 command_status)
{
    u32 command = command_status & 0xFFFFU;
    u32 status = command_status & 0xFFFF0000U;
    command |= X86_64_PCI_COMMAND_XHCI_REQUIRED;
    pci_write32(bus, device, function, 0x04U, status | command);
    return pci_read32(bus, device, function, 0x04U);
}

static void clear_device_ref(struct x86_64_pci_device_ref *device)
{
    device->bus = 0U;
    device->device = 0U;
    device->function = 0U;
    device->vendor_id = 0U;
    device->device_id = 0U;
    device->command = 0U;
    device->status = 0U;
    device->class_code = 0U;
    device->subclass = 0U;
    device->prog_if = 0U;
    device->interrupt_line = 0U;
    device->interrupt_pin = 0U;
    device->bar0 = 0U;
    device->bar1 = 0U;
    device->bar5 = 0U;
}

static void store_device_ref(struct x86_64_pci_device_ref *device,
                             u32 bus,
                             u32 slot,
                             u32 function,
                             u32 id,
                             u32 command_status,
                             u32 class_reg,
                             u32 bar0,
                             u32 bar1,
                             u32 bar5,
                             u32 interrupt_reg)
{
    device->bus = (u8)bus;
    device->device = (u8)slot;
    device->function = (u8)function;
    device->vendor_id = (u16)(id & 0xFFFFU);
    device->device_id = (u16)((id >> 16U) & 0xFFFFU);
    device->command = (u16)(command_status & 0xFFFFU);
    device->status = (u16)((command_status >> 16U) & 0xFFFFU);
    device->class_code = (u8)((class_reg >> 24U) & 0xFFU);
    device->subclass = (u8)((class_reg >> 16U) & 0xFFU);
    device->prog_if = (u8)((class_reg >> 8U) & 0xFFU);
    device->interrupt_line = (u8)(interrupt_reg & 0xFFU);
    device->interrupt_pin = (u8)((interrupt_reg >> 8U) & 0xFFU);
    device->bar0 = bar0;
    device->bar1 = bar1;
    device->bar5 = bar5;
}

static u32 pci_bar_is_mmio(u32 bar)
{
    return ((bar != 0U) && ((bar & X86_64_PCI_BAR_IO_SPACE) == 0U)) ? 1U : 0U;
}

static u32 pci_bar_is_io(u32 bar)
{
    return ((bar != 0U) && ((bar & X86_64_PCI_BAR_IO_SPACE) != 0U)) ? 1U : 0U;
}

static u32 pci_bar_mmio_base(u32 bar)
{
    return bar & X86_64_PCI_BAR_MEM_MASK;
}

static u32 pci_bar_io_base(u32 bar)
{
    return bar & X86_64_PCI_BAR_IO_MASK;
}

static u32 pci_bar_is_64bit(u32 bar)
{
    return ((pci_bar_is_mmio(bar) != 0U) &&
            ((bar & X86_64_PCI_BAR_MEM_TYPE_MASK) == X86_64_PCI_BAR_MEM_TYPE_64)) ? 1U : 0U;
}

static u32 pci_bar_is_prefetchable(u32 bar)
{
    return ((pci_bar_is_mmio(bar) != 0U) &&
            ((bar & X86_64_PCI_BAR_PREFETCHABLE) != 0U)) ? 1U : 0U;
}

static u64 pci_bar64_mmio_base(u32 bar0, u32 bar1)
{
    u64 low = (u64)pci_bar_mmio_base(bar0);

    if (pci_bar_is_64bit(bar0) == 0U) {
        return low;
    }

    return low | ((u64)bar1 << 32U);
}

static u32 pci_device_is_e1000(u32 id)
{
    u32 vendor = id & 0xFFFFU;
    u32 device = (id >> 16U) & 0xFFFFU;

    if (vendor != X86_64_PCI_VENDOR_INTEL) {
        return 0U;
    }

    return ((device == X86_64_PCI_DEVICE_E1000_82540EM) ||
            (device == X86_64_PCI_DEVICE_E1000_82545EM)) ? 1U : 0U;
}

static void inspect_storage_function(struct x86_64_pci_state *state,
                                     u32 bus,
                                     u32 device,
                                     u32 function,
                                     u32 id,
                                     u32 command_status,
                                     u32 class_reg,
                                     u32 subclass,
                                     u32 prog_if,
                                     u32 bar0,
                                     u32 bar1,
                                     u32 bar5,
                                     u32 interrupt_reg)
{
    u32 enabled_command_status = command_status;

    state->storage_controllers++;

    if ((subclass == X86_64_PCI_SUBCLASS_SATA) &&
        (prog_if == X86_64_PCI_PROGIF_AHCI)) {
        state->ahci_controllers++;
        if (state->first_ahci_found == 0U) {
            store_device_ref(&state->first_ahci,
                             bus,
                             device,
                             function,
                             id,
                             command_status,
                             class_reg,
                             bar0,
                             bar1,
                             bar5,
                             interrupt_reg);
            state->first_ahci_found = 1U;
        }
    }

    if (subclass == X86_64_PCI_SUBCLASS_NVM) {
        enabled_command_status = enable_nvme_command(bus, device, function, command_status);
        state->nvme_controllers++;
        if (state->first_nvme_found == 0U) {
            store_device_ref(&state->first_nvme,
                             bus,
                             device,
                             function,
                             id,
                             enabled_command_status,
                             class_reg,
                             bar0,
                             bar1,
                             bar5,
                             interrupt_reg);
            state->first_nvme_found = 1U;
        }
    }
}

static void inspect_network_function(struct x86_64_pci_state *state,
                                     u32 bus,
                                     u32 device,
                                     u32 function,
                                     u32 id,
                                     u32 command_status,
                                     u32 class_reg,
                                     u32 subclass,
                                     u32 bar0,
                                     u32 bar1,
                                     u32 bar5,
                                     u32 interrupt_reg)
{
    u32 enabled_command_status = command_status;

    state->network_controllers++;

    if (pci_device_is_e1000(id) != 0U) {
        enabled_command_status = enable_e1000_command(bus, device, function, command_status);
    }

    if (state->first_network_found == 0U) {
        store_device_ref(&state->first_network,
                         bus,
                         device,
                         function,
                         id,
                         enabled_command_status,
                         class_reg,
                         bar0,
                         bar1,
                         bar5,
                         interrupt_reg);
        state->first_network_found = 1U;
    }

    if (subclass == X86_64_PCI_SUBCLASS_ETHERNET) {
        state->ethernet_controllers++;
        if (state->first_ethernet_found == 0U) {
            store_device_ref(&state->first_ethernet,
                             bus,
                             device,
                             function,
                             id,
                             enabled_command_status,
                             class_reg,
                             bar0,
                             bar1,
                             bar5,
                             interrupt_reg);
            state->first_ethernet_found = 1U;
        }
    }

    if (pci_device_is_e1000(id) != 0U) {
        state->e1000_controllers++;
        if (state->first_e1000_found == 0U) {
            store_device_ref(&state->first_e1000,
                             bus,
                             device,
                             function,
                             id,
                             enabled_command_status,
                             class_reg,
                             bar0,
                             bar1,
                             bar5,
                             interrupt_reg);
            state->first_e1000_found = 1U;
        }
    }
}

static void inspect_usb_function(struct x86_64_pci_state *state,
                                 u32 bus,
                                 u32 device,
                                 u32 function,
                                 u32 id,
                                 u32 command_status,
                                 u32 class_reg,
                                 u32 prog_if,
                                 u32 bar0,
                                 u32 bar1,
                                 u32 bar5,
                                 u32 interrupt_reg)
{
    u32 enabled_command_status = command_status;

    state->usb_controllers++;

    if (state->first_usb_found == 0U) {
        store_device_ref(&state->first_usb,
                         bus,
                         device,
                         function,
                         id,
                         command_status,
                         class_reg,
                         bar0,
                         bar1,
                         bar5,
                         interrupt_reg);
        state->first_usb_found = 1U;
    }

    if (prog_if == X86_64_PCI_USB_UHCI) {
        state->usb_uhci_controllers++;
    } else if (prog_if == X86_64_PCI_USB_OHCI) {
        state->usb_ohci_controllers++;
    } else if (prog_if == X86_64_PCI_USB_EHCI) {
        state->usb_ehci_controllers++;
    } else if (prog_if == X86_64_PCI_USB_XHCI) {
        enabled_command_status = enable_xhci_command(bus, device, function, command_status);
        state->usb_xhci_controllers++;
        if (state->first_xhci_found == 0U) {
            store_device_ref(&state->first_xhci,
                             bus,
                             device,
                             function,
                             id,
                             enabled_command_status,
                             class_reg,
                             bar0,
                             bar1,
                             bar5,
                             interrupt_reg);
            state->first_xhci_found = 1U;
        }
    }
}

static u32 xhci_mmio_read32(u64 mmio_base, u32 register_offset)
{
    volatile const u32 *register32 = (volatile const u32 *)(mmio_base + (u64)register_offset);
    return *register32;
}

static u8 xhci_mmio_read8(u64 mmio_base, u32 register_offset)
{
    volatile const u8 *register8 = (volatile const u8 *)(mmio_base + (u64)register_offset);
    return *register8;
}

static void inspect_function(struct x86_64_pci_state *state,
                             u32 bus,
                             u32 device,
                             u32 function)
{
    u32 id = pci_read32(bus, device, function, 0x00U);
    u32 vendor_id = id & 0xFFFFU;
    u32 command_status;
    u32 class_reg;
    u32 class_code;
    u32 subclass;
    u32 prog_if;
    u32 bar0;
    u32 bar1;
    u32 bar5;
    u32 interrupt_reg;

    if (vendor_id == X86_64_PCI_VENDOR_NONE) {
        return;
    }

    command_status = pci_read32(bus, device, function, 0x04U);
    class_reg = pci_read32(bus, device, function, 0x08U);
    class_code = (class_reg >> 24U) & 0xFFU;
    subclass = (class_reg >> 16U) & 0xFFU;
    prog_if = (class_reg >> 8U) & 0xFFU;
    bar0 = pci_read32(bus, device, function, 0x10U);
    bar1 = pci_read32(bus, device, function, 0x14U);
    bar5 = pci_read32(bus, device, function, 0x24U);
    interrupt_reg = pci_read32(bus, device, function, 0x3CU);

    state->devices_found++;

    if (class_code == X86_64_PCI_CLASS_STORAGE) {
        inspect_storage_function(state,
                                 bus,
                                 device,
                                 function,
                                 id,
                                 command_status,
                                 class_reg,
                                 subclass,
                                 prog_if,
                                 bar0,
                                 bar1,
                                 bar5,
                                 interrupt_reg);
        return;
    }

    if (class_code == X86_64_PCI_CLASS_NETWORK) {
        inspect_network_function(state,
                                 bus,
                                 device,
                                 function,
                                 id,
                                 command_status,
                                 class_reg,
                                 subclass,
                                 bar0,
                                 bar1,
                                 bar5,
                                 interrupt_reg);
        return;
    }

    if (class_code == X86_64_PCI_CLASS_SERIAL_BUS) {
        state->serial_bus_controllers++;
        if (subclass == X86_64_PCI_SUBCLASS_USB) {
            inspect_usb_function(state,
                                 bus,
                                 device,
                                 function,
                                 id,
                                 command_status,
                                 class_reg,
                                 prog_if,
                                 bar0,
                                 bar1,
                                 bar5,
                                 interrupt_reg);
        }
    }
}

static u32 e1000_mac_registers_valid(u32 ral0, u32 rah0)
{
    u32 mac_high = rah0 & X86_64_E1000_RAH_ADDRESS_MASK;
    return ((ral0 != 0U) || (mac_high != 0U)) ? 1U : 0U;
}

static void refresh_network_driver_ready(struct x86_64_pci_state *state)
{
    state->network_ring_foundation_ready =
        ((state->network_rx_ring_allocated != 0U) &&
         (state->network_tx_ring_allocated != 0U) &&
         (state->network_rx_ring_programmed != 0U) &&
         (state->network_tx_ring_programmed != 0U) &&
         (state->network_rx_enabled != 0U) &&
         (state->network_tx_enabled != 0U) &&
         (state->network_tx_packet_queued != 0U) &&
         (state->network_tx_descriptor_command_set != 0U) &&
         (state->network_tx_tail_advanced != 0U) &&
         (state->network_rx_poll_ready != 0U)) ? 1U : 0U;

    state->network_driver_foundation_ready =
        ((state->network_pci_transport_ready != 0U) &&
         (state->network_mmio_mapped != 0U) &&
         (state->network_register_mmio_ready != 0U) &&
         (state->network_registers_read != 0U) &&
         (state->network_mac_ready != 0U) &&
         (state->network_link_state_known != 0U) &&
         (state->network_ring_foundation_ready != 0U)) ? 1U : 0U;
}

static u32 e1000_descriptor_layout_ready(void)
{
    return ((sizeof(struct x86_64_e1000_rx_descriptor) == 16ULL) &&
            (sizeof(struct x86_64_e1000_tx_descriptor) == 16ULL)) ? 1U : 0U;
}

static u32 e1000_ring_bytes(u32 descriptor_count)
{
    return descriptor_count * 16U;
}

static u32 e1000_tipg_default(void)
{
    return 10U | (8U << 10U) | (6U << 20U);
}

static u32 e1000_tctl_default(void)
{
    return X86_64_E1000_TCTL_EN |
           X86_64_E1000_TCTL_PSP |
           (15U << X86_64_E1000_TCTL_CT_SHIFT) |
           (64U << X86_64_E1000_TCTL_COLD_SHIFT);
}

static u32 e1000_rctl_default(void)
{
    return X86_64_E1000_RCTL_EN |
           X86_64_E1000_RCTL_BAM |
           X86_64_E1000_RCTL_SECRC;
}

static void allocate_e1000_rings(struct x86_64_pci_state *state)
{
    if ((state->network_rx_ring_allocated != 0U) &&
        (state->network_tx_ring_allocated != 0U)) {
        return;
    }

    if (e1000_descriptor_layout_ready() == 0U) {
        return;
    }

    state->network_rx_descriptor_count = X86_64_E1000_RX_DESCRIPTOR_COUNT;
    state->network_tx_descriptor_count = X86_64_E1000_TX_DESCRIPTOR_COUNT;

    if (state->network_rx_ring_physical_address == 0ULL) {
        if (allocate_dma_page(&state->network_rx_ring_physical_address) == 0U) {
            return;
        }
        state->network_rx_ring_virtual_address = state->network_rx_ring_physical_address;
    }

    if (state->network_tx_ring_physical_address == 0ULL) {
        if (allocate_dma_page(&state->network_tx_ring_physical_address) == 0U) {
            return;
        }
        state->network_tx_ring_virtual_address = state->network_tx_ring_physical_address;
    }

    for (u32 i = 0U; i < X86_64_E1000_RX_DESCRIPTOR_COUNT; ++i) {
        if (state->network_rx_packet_buffer_pages[i] == 0ULL) {
            if (allocate_dma_page(&state->network_rx_packet_buffer_pages[i]) == 0U) {
                return;
            }
        }
    }

    for (u32 i = 0U; i < X86_64_E1000_TX_DESCRIPTOR_COUNT; ++i) {
        if (state->network_tx_packet_buffer_pages[i] == 0ULL) {
            if (allocate_dma_page(&state->network_tx_packet_buffer_pages[i]) == 0U) {
                return;
            }
        }
    }

    state->network_rx_packet_buffers_allocated = X86_64_E1000_RX_DESCRIPTOR_COUNT;
    state->network_tx_packet_buffers_allocated = X86_64_E1000_TX_DESCRIPTOR_COUNT;
    state->network_rx_ring_allocated =
        ((state->network_rx_ring_physical_address != 0ULL) &&
         (state->network_rx_ring_virtual_address != 0ULL) &&
         (state->network_rx_packet_buffers_allocated == X86_64_E1000_RX_DESCRIPTOR_COUNT)) ? 1U : 0U;
    state->network_tx_ring_allocated =
        ((state->network_tx_ring_physical_address != 0ULL) &&
         (state->network_tx_ring_virtual_address != 0ULL) &&
         (state->network_tx_packet_buffers_allocated == X86_64_E1000_TX_DESCRIPTOR_COUNT)) ? 1U : 0U;
}

static void initialize_e1000_descriptors(struct x86_64_pci_state *state)
{
    struct x86_64_e1000_rx_descriptor *rx_ring =
        (struct x86_64_e1000_rx_descriptor *)state->network_rx_ring_virtual_address;
    struct x86_64_e1000_tx_descriptor *tx_ring =
        (struct x86_64_e1000_tx_descriptor *)state->network_tx_ring_virtual_address;

    if ((state->network_rx_ring_allocated == 0U) ||
        (state->network_tx_ring_allocated == 0U)) {
        return;
    }

    clear_page(state->network_rx_ring_virtual_address);
    clear_page(state->network_tx_ring_virtual_address);

    for (u32 i = 0U; i < X86_64_E1000_RX_DESCRIPTOR_COUNT; ++i) {
        rx_ring[i].address = state->network_rx_packet_buffer_pages[i];
        rx_ring[i].length = 0U;
        rx_ring[i].checksum = 0U;
        rx_ring[i].status = 0U;
        rx_ring[i].errors = 0U;
        rx_ring[i].special = 0U;
    }

    for (u32 i = 0U; i < X86_64_E1000_TX_DESCRIPTOR_COUNT; ++i) {
        tx_ring[i].address = state->network_tx_packet_buffer_pages[i];
        tx_ring[i].length = 0U;
        tx_ring[i].checksum_offset = 0U;
        tx_ring[i].command = 0U;
        tx_ring[i].status = X86_64_E1000_TX_STATUS_DD;
        tx_ring[i].checksum_start = 0U;
        tx_ring[i].special = 0U;
    }
}

static void program_e1000_rx_ring(struct x86_64_pci_state *state)
{
    u64 mmio = state->network_mmio_virtual_address;
    u32 ring_bytes = e1000_ring_bytes(X86_64_E1000_RX_DESCRIPTOR_COUNT);
    u32 rctl = e1000_mmio_read32(mmio, X86_64_E1000_REG_RCTL);

    if (state->network_rx_ring_allocated == 0U) {
        return;
    }

    e1000_mmio_write32(mmio, X86_64_E1000_REG_RCTL, rctl & ~X86_64_E1000_RCTL_EN);
    (void)e1000_mmio_read32(mmio, X86_64_E1000_REG_STATUS);
    e1000_mmio_write32(mmio, X86_64_E1000_REG_RDBAL, lower32(state->network_rx_ring_physical_address));
    e1000_mmio_write32(mmio, X86_64_E1000_REG_RDBAH, upper32(state->network_rx_ring_physical_address));
    e1000_mmio_write32(mmio, X86_64_E1000_REG_RDLEN, ring_bytes);
    e1000_mmio_write32(mmio, X86_64_E1000_REG_RDH, 0U);
    e1000_mmio_write32(mmio, X86_64_E1000_REG_RDT, X86_64_E1000_RX_DESCRIPTOR_COUNT - 1U);

    state->network_rx_head_initialized =
        (e1000_mmio_read32(mmio, X86_64_E1000_REG_RDH) == 0U) ? 1U : 0U;
    state->network_rx_tail_initialized =
        (e1000_mmio_read32(mmio, X86_64_E1000_REG_RDT) ==
         (X86_64_E1000_RX_DESCRIPTOR_COUNT - 1U)) ? 1U : 0U;
    state->network_rx_ring_programmed =
        ((e1000_mmio_read32(mmio, X86_64_E1000_REG_RDBAL) ==
          lower32(state->network_rx_ring_physical_address)) &&
         (e1000_mmio_read32(mmio, X86_64_E1000_REG_RDBAH) ==
          upper32(state->network_rx_ring_physical_address)) &&
         (e1000_mmio_read32(mmio, X86_64_E1000_REG_RDLEN) == ring_bytes) &&
         (state->network_rx_head_initialized != 0U) &&
         (state->network_rx_tail_initialized != 0U)) ? 1U : 0U;

    if (state->network_rx_ring_programmed != 0U) {
        e1000_mmio_write32(mmio, X86_64_E1000_REG_RCTL, e1000_rctl_default());
        state->network_rx_enabled =
            ((e1000_mmio_read32(mmio, X86_64_E1000_REG_RCTL) &
              X86_64_E1000_RCTL_EN) != 0U) ? 1U : 0U;
    }
}

static void program_e1000_tx_ring(struct x86_64_pci_state *state)
{
    u64 mmio = state->network_mmio_virtual_address;
    u32 ring_bytes = e1000_ring_bytes(X86_64_E1000_TX_DESCRIPTOR_COUNT);
    u32 tctl = e1000_mmio_read32(mmio, X86_64_E1000_REG_TCTL);

    if (state->network_tx_ring_allocated == 0U) {
        return;
    }

    e1000_mmio_write32(mmio, X86_64_E1000_REG_TCTL, tctl & ~X86_64_E1000_TCTL_EN);
    (void)e1000_mmio_read32(mmio, X86_64_E1000_REG_STATUS);
    e1000_mmio_write32(mmio, X86_64_E1000_REG_TDBAL, lower32(state->network_tx_ring_physical_address));
    e1000_mmio_write32(mmio, X86_64_E1000_REG_TDBAH, upper32(state->network_tx_ring_physical_address));
    e1000_mmio_write32(mmio, X86_64_E1000_REG_TDLEN, ring_bytes);
    e1000_mmio_write32(mmio, X86_64_E1000_REG_TDH, 0U);
    e1000_mmio_write32(mmio, X86_64_E1000_REG_TDT, 0U);

    state->network_tx_head_initialized =
        (e1000_mmio_read32(mmio, X86_64_E1000_REG_TDH) == 0U) ? 1U : 0U;
    state->network_tx_tail_initialized =
        (e1000_mmio_read32(mmio, X86_64_E1000_REG_TDT) == 0U) ? 1U : 0U;
    state->network_tx_ring_programmed =
        ((e1000_mmio_read32(mmio, X86_64_E1000_REG_TDBAL) ==
          lower32(state->network_tx_ring_physical_address)) &&
         (e1000_mmio_read32(mmio, X86_64_E1000_REG_TDBAH) ==
          upper32(state->network_tx_ring_physical_address)) &&
         (e1000_mmio_read32(mmio, X86_64_E1000_REG_TDLEN) == ring_bytes) &&
         (state->network_tx_head_initialized != 0U) &&
         (state->network_tx_tail_initialized != 0U)) ? 1U : 0U;

    if (state->network_tx_ring_programmed != 0U) {
        e1000_mmio_write32(mmio, X86_64_E1000_REG_TIPG, e1000_tipg_default());
        e1000_mmio_write32(mmio, X86_64_E1000_REG_TCTL, e1000_tctl_default());
        state->network_tx_enabled =
            ((e1000_mmio_read32(mmio, X86_64_E1000_REG_TCTL) &
              X86_64_E1000_TCTL_EN) != 0U) ? 1U : 0U;
    }
}

static void e1000_mac_to_bytes(const struct x86_64_pci_state *state, u8 *mac)
{
    mac[0] = (u8)(state->network_mac_low & 0xFFU);
    mac[1] = (u8)((state->network_mac_low >> 8U) & 0xFFU);
    mac[2] = (u8)((state->network_mac_low >> 16U) & 0xFFU);
    mac[3] = (u8)((state->network_mac_low >> 24U) & 0xFFU);
    mac[4] = (u8)(state->network_mac_high & 0xFFU);
    mac[5] = (u8)((state->network_mac_high >> 8U) & 0xFFU);
}

static void prepare_e1000_diagnostic_frame(struct x86_64_pci_state *state, u32 tx_index)
{
    u8 *frame = (u8 *)state->network_tx_packet_buffer_pages[tx_index];
    u8 mac[6];
    static const u8 payload[] = {
        'L', 'i', 'a', 'm', '_', 'O', 'S', ' ',
        'e', '1', '0', '0', '0', ' ', 'd', 'i',
        'a', 'g', 'n', 'o', 's', 't', 'i', 'c'
    };

    e1000_mac_to_bytes(state, mac);
    clear_bytes(frame, X86_64_E1000_PACKET_BUFFER_BYTES);

    for (u32 i = 0U; i < 6U; ++i) {
        frame[i] = 0xFFU;
        frame[6U + i] = mac[i];
    }
    frame[12] = 0x88U;
    frame[13] = 0xB5U;

    for (u32 i = 0U; i < sizeof(payload); ++i) {
        frame[14U + i] = payload[i];
    }
}

static void queue_e1000_diagnostic_tx(struct x86_64_pci_state *state)
{
    struct x86_64_e1000_tx_descriptor *tx_ring =
        (struct x86_64_e1000_tx_descriptor *)state->network_tx_ring_virtual_address;
    u64 mmio = state->network_mmio_virtual_address;
    u32 tail;
    u32 next_tail;

    if ((state->network_tx_enabled == 0U) ||
        (state->network_mac_ready == 0U) ||
        (state->network_tx_ring_allocated == 0U)) {
        return;
    }

    tail = e1000_mmio_read32(mmio, X86_64_E1000_REG_TDT) %
           X86_64_E1000_TX_DESCRIPTOR_COUNT;
    next_tail = (tail + 1U) % X86_64_E1000_TX_DESCRIPTOR_COUNT;
    prepare_e1000_diagnostic_frame(state, tail);

    tx_ring[tail].address = state->network_tx_packet_buffer_pages[tail];
    tx_ring[tail].length = X86_64_E1000_DIAGNOSTIC_FRAME_BYTES;
    tx_ring[tail].checksum_offset = 0U;
    tx_ring[tail].command = X86_64_E1000_TX_CMD_EOP |
                            X86_64_E1000_TX_CMD_IFCS |
                            X86_64_E1000_TX_CMD_RS;
    tx_ring[tail].status = 0U;
    tx_ring[tail].checksum_start = 0U;
    tx_ring[tail].special = 0U;
    __asm__ volatile ("" ::: "memory");

    state->network_tx_descriptor_command_set =
        ((tx_ring[tail].command & (X86_64_E1000_TX_CMD_EOP |
                                   X86_64_E1000_TX_CMD_IFCS |
                                   X86_64_E1000_TX_CMD_RS)) ==
         (X86_64_E1000_TX_CMD_EOP |
          X86_64_E1000_TX_CMD_IFCS |
          X86_64_E1000_TX_CMD_RS)) ? 1U : 0U;
    state->network_tx_packet_queued =
        ((tx_ring[tail].address == state->network_tx_packet_buffer_pages[tail]) &&
         (tx_ring[tail].length == X86_64_E1000_DIAGNOSTIC_FRAME_BYTES) &&
         (state->network_tx_descriptor_command_set != 0U)) ? 1U : 0U;

    if (state->network_tx_packet_queued == 0U) {
        return;
    }

    e1000_mmio_write32(mmio, X86_64_E1000_REG_TDT, next_tail);
    state->network_tx_tail_advanced =
        (e1000_mmio_read32(mmio, X86_64_E1000_REG_TDT) == next_tail) ? 1U : 0U;

    for (u32 i = 0U; i < X86_64_E1000_TX_COMPLETION_SPINS; ++i) {
        if ((tx_ring[tail].status & X86_64_E1000_TX_STATUS_DD) != 0U) {
            state->network_tx_completion_observed = 1U;
            break;
        }
    }
}

static void poll_e1000_rx_descriptors(struct x86_64_pci_state *state)
{
    struct x86_64_e1000_rx_descriptor *rx_ring =
        (struct x86_64_e1000_rx_descriptor *)state->network_rx_ring_virtual_address;

    if ((state->network_rx_enabled == 0U) ||
        (state->network_rx_ring_allocated == 0U)) {
        return;
    }

    state->network_rx_poll_ready = 1U;
    state->network_rx_descriptors_inspected = 0U;
    state->network_rx_packets_observed = 0U;

    for (u32 i = 0U; i < X86_64_E1000_RX_DESCRIPTOR_COUNT; ++i) {
        state->network_rx_descriptors_inspected++;
        if ((rx_ring[i].status & X86_64_E1000_RX_STATUS_DD) != 0U) {
            state->network_rx_packets_observed++;
        }
    }
}

static void initialize_e1000_ring_foundation(struct x86_64_pci_state *state)
{
    if ((state->network_registers_read == 0U) ||
        (state->network_mmio_virtual_address == 0ULL) ||
        (state->network_command_bus_master_enabled == 0U)) {
        refresh_network_driver_ready(state);
        return;
    }

    allocate_e1000_rings(state);
    initialize_e1000_descriptors(state);
    program_e1000_rx_ring(state);
    program_e1000_tx_ring(state);
    queue_e1000_diagnostic_tx(state);
    poll_e1000_rx_descriptors(state);
    refresh_network_driver_ready(state);
}

static void probe_e1000_mmio_registers(struct x86_64_pci_state *state)
{
    if ((state->network_mmio_virtual_address == 0ULL) ||
        (state->network_mmio_mapped == 0U) ||
        (state->network_command_mem_enabled == 0U)) {
        refresh_network_driver_ready(state);
        return;
    }

    state->network_register_mmio_ready = 1U;
    state->network_ctrl_register = e1000_mmio_read32(state->network_mmio_virtual_address, X86_64_E1000_REG_CTRL);
    state->network_status_register = e1000_mmio_read32(state->network_mmio_virtual_address, X86_64_E1000_REG_STATUS);
    state->network_mac_low = e1000_mmio_read32(state->network_mmio_virtual_address, X86_64_E1000_REG_RAL0);
    state->network_mac_high = e1000_mmio_read32(state->network_mmio_virtual_address, X86_64_E1000_REG_RAH0);
    state->network_registers_read = 1U;
    state->network_mac_ready = e1000_mac_registers_valid(state->network_mac_low,
                                                         state->network_mac_high);
    state->network_link_state_known = 1U;
    state->network_link_up =
        ((state->network_status_register & X86_64_E1000_STATUS_LINK_UP) != 0U) ? 1U : 0U;
    initialize_e1000_ring_foundation(state);
}

static void finalize_network_state(struct x86_64_pci_state *state)
{
    const struct x86_64_pci_device_ref *device = &state->first_e1000;

    if (state->first_e1000_found == 0U) {
        return;
    }

    state->network_bar0_memory = pci_bar_is_mmio(device->bar0);
    state->network_bar0_io = pci_bar_is_io(device->bar0);
    state->network_bar0_64bit = pci_bar_is_64bit(device->bar0);
    state->network_bar0_prefetchable = pci_bar_is_prefetchable(device->bar0);
    state->network_bar0_base =
        (state->network_bar0_memory != 0U) ? pci_bar_mmio_base(device->bar0) : pci_bar_io_base(device->bar0);
    state->network_bar1_raw = device->bar1;
    state->network_bar1_io = pci_bar_is_io(device->bar1);
    state->network_io_base = (state->network_bar1_io != 0U) ? pci_bar_io_base(device->bar1) : 0U;
    state->network_mmio_ready =
        ((state->network_bar0_memory != 0U) &&
         (state->network_bar0_base != 0U)) ? 1U : 0U;
    state->network_io_ready =
        ((state->network_bar0_io != 0U) || (state->network_bar1_io != 0U)) ? 1U : 0U;
    state->network_command_mem_enabled =
        ((device->command & X86_64_PCI_COMMAND_MEMORY_SPACE) != 0U) ? 1U : 0U;
    state->network_command_io_enabled =
        ((device->command & X86_64_PCI_COMMAND_IO_SPACE) != 0U) ? 1U : 0U;
    state->network_command_bus_master_enabled =
        ((device->command & X86_64_PCI_COMMAND_BUS_MASTER) != 0U) ? 1U : 0U;
    state->network_interrupt_line = device->interrupt_line;
    state->network_interrupt_pin = device->interrupt_pin;
    state->network_pci_transport_ready =
        ((state->network_mmio_ready != 0U) &&
         (state->network_command_mem_enabled != 0U) &&
         (state->network_command_bus_master_enabled != 0U)) ? 1U : 0U;
    refresh_network_driver_ready(state);
}

static void refresh_xhci_foundation_ready(struct x86_64_pci_state *state)
{
    state->usb_xhci_operational_ready =
        ((state->usb_xhci_mmio_mapped != 0U) &&
         (state->usb_xhci_registers_read != 0U) &&
         (state->usb_xhci_cap_length >= 0x20U) &&
         (state->usb_xhci_cap_length <= 0x100U)) ? 1U : 0U;

    state->usb_xhci_register_foundation_ready =
        ((state->usb_xhci_operational_ready != 0U) &&
         (state->usb_xhci_hci_version != 0U) &&
         (state->usb_xhci_max_slots != 0U) &&
         (state->usb_xhci_max_ports != 0U)) ? 1U : 0U;

    state->usb_hid_foundation_ready =
        ((state->initialized != 0U) &&
         (state->config_io_ready != 0U) &&
         (state->first_xhci_found != 0U) &&
         (state->usb_xhci_register_foundation_ready != 0U)) ? 1U : 0U;
}

static void probe_xhci_mmio_registers(struct x86_64_pci_state *state)
{
    u32 cap_hciversion;

    if ((state->usb_xhci_mmio_virtual_address == 0ULL) ||
        (state->usb_xhci_mmio_mapped == 0U) ||
        (state->usb_xhci_memory_space_enabled == 0U)) {
        refresh_xhci_foundation_ready(state);
        return;
    }

    state->usb_xhci_register_mmio_ready = 1U;
    state->usb_xhci_cap_length =
        (u32)xhci_mmio_read8(state->usb_xhci_mmio_virtual_address,
                             X86_64_XHCI_CAP_CAPLENGTH);
    cap_hciversion =
        xhci_mmio_read32(state->usb_xhci_mmio_virtual_address,
                         X86_64_XHCI_CAP_CAPLENGTH);
    state->usb_xhci_hci_version = (cap_hciversion >> 16U) & 0xFFFFU;
    state->usb_xhci_hcs_params1 =
        xhci_mmio_read32(state->usb_xhci_mmio_virtual_address,
                         X86_64_XHCI_CAP_HCSPARAMS1);
    state->usb_xhci_hcs_params2 =
        xhci_mmio_read32(state->usb_xhci_mmio_virtual_address,
                         X86_64_XHCI_CAP_HCSPARAMS2);
    state->usb_xhci_hcc_params1 =
        xhci_mmio_read32(state->usb_xhci_mmio_virtual_address,
                         X86_64_XHCI_CAP_HCCPARAMS1);
    state->usb_xhci_max_slots = state->usb_xhci_hcs_params1 & 0xFFU;
    state->usb_xhci_max_ports = (state->usb_xhci_hcs_params1 >> 24U) & 0xFFU;
    state->usb_xhci_scratchpad_buffers =
        (((state->usb_xhci_hcs_params2 >> 21U) & 0x1FU) << 5U) |
        ((state->usb_xhci_hcs_params2 >> 27U) & 0x1FU);
    state->usb_xhci_context_size_64 =
        ((state->usb_xhci_hcc_params1 & (1U << 2U)) != 0U) ? 1U : 0U;

    if ((state->usb_xhci_cap_length >= 0x20U) &&
        (state->usb_xhci_cap_length <= 0x100U)) {
        u64 operational = state->usb_xhci_mmio_virtual_address +
                          (u64)state->usb_xhci_cap_length;
        state->usb_xhci_usb_command =
            xhci_mmio_read32(operational, X86_64_XHCI_OP_USBCMD);
        state->usb_xhci_usb_status =
            xhci_mmio_read32(operational, X86_64_XHCI_OP_USBSTS);
        state->usb_xhci_ports_scanned = state->usb_xhci_max_ports;
        state->usb_xhci_ports_connected = 0U;
        state->usb_xhci_ports_enabled = 0U;
        for (u32 port = 0U; port < state->usb_xhci_max_ports; ++port) {
            u32 portsc = xhci_mmio_read32(operational,
                                          X86_64_XHCI_OP_PORT_BASE +
                                          (port * X86_64_XHCI_OP_PORT_STRIDE));
            if ((portsc & X86_64_XHCI_PORTSC_CCS) != 0U) {
                state->usb_xhci_ports_connected += 1U;
            }
            if ((portsc & X86_64_XHCI_PORTSC_PED) != 0U) {
                state->usb_xhci_ports_enabled += 1U;
            }
        }
        state->usb_hid_boot_keyboard_ready =
            (state->usb_xhci_ports_connected >= 1U) ? 1U : 0U;
        state->usb_hid_boot_mouse_ready =
            (state->usb_xhci_ports_connected >= 2U) ? 1U : 0U;
    }

    state->usb_xhci_registers_read = 1U;
    refresh_xhci_foundation_ready(state);
}

static void finalize_xhci_state(struct x86_64_pci_state *state)
{
    const struct x86_64_pci_device_ref *device = &state->first_xhci;

    if (state->first_xhci_found == 0U) {
        refresh_xhci_foundation_ready(state);
        return;
    }

    state->usb_xhci_bar0_memory = pci_bar_is_mmio(device->bar0);
    state->usb_xhci_bar0_64bit = pci_bar_is_64bit(device->bar0);
    state->usb_xhci_mmio_base =
        pci_bar64_mmio_base(device->bar0, device->bar1);
    state->usb_xhci_bar1_raw = device->bar1;
    state->usb_xhci_memory_space_enabled =
        ((device->command & X86_64_PCI_COMMAND_MEMORY_SPACE) != 0U) ? 1U : 0U;
    state->usb_xhci_bus_master_enabled =
        ((device->command & X86_64_PCI_COMMAND_BUS_MASTER) != 0U) ? 1U : 0U;
    refresh_xhci_foundation_ready(state);
}

static void report_network_foundation(const struct x86_64_pci_state *state)
{
    x86_64_serial_write_line("x86_64 network foundation online");
    x86_64_serial_write_u32("Network PCI ready: ", state->config_io_ready);
    x86_64_serial_write_u32("Network controllers: ", state->network_controllers);
    x86_64_serial_write_u32("Network ethernet controllers: ", state->ethernet_controllers);
    x86_64_serial_write_u32("Network e1000 controllers: ", state->e1000_controllers);
    x86_64_serial_write_u32("Network controller found: ", state->first_network_found);
    x86_64_serial_write_u32("Network ethernet found: ", state->first_ethernet_found);
    x86_64_serial_write_u32("Network e1000 ready: ", state->first_e1000_found);
    x86_64_serial_write_hex32("Network BAR0 raw: 0x", state->first_e1000.bar0);
    x86_64_serial_write_hex32("Network BAR1 raw: 0x", state->network_bar1_raw);
    x86_64_serial_write_hex32("Network e1000 PCI command: 0x", (u32)state->first_e1000.command);
    x86_64_serial_write_hex32("Network e1000 PCI status: 0x", (u32)state->first_e1000.status);
    x86_64_serial_write_hex32("Network e1000 BAR0 base: 0x", state->network_bar0_base);
    x86_64_serial_write_hex32("Network e1000 IO base: 0x", state->network_io_base);
    x86_64_serial_write_u32("Network e1000 BAR0 memory: ", state->network_bar0_memory);
    x86_64_serial_write_u32("Network e1000 BAR0 IO: ", state->network_bar0_io);
    x86_64_serial_write_u32("Network e1000 BAR0 64-bit: ", state->network_bar0_64bit);
    x86_64_serial_write_u32("Network e1000 BAR0 prefetchable: ", state->network_bar0_prefetchable);
    x86_64_serial_write_u32("Network MMIO BAR ready: ", state->network_mmio_ready);
    x86_64_serial_write_u32("Network IO BAR ready: ", state->network_io_ready);
    x86_64_serial_write_u32("Network e1000 memory space enabled: ", state->network_command_mem_enabled);
    x86_64_serial_write_u32("Network e1000 IO space enabled: ", state->network_command_io_enabled);
    x86_64_serial_write_u32("Network e1000 bus master enabled: ", state->network_command_bus_master_enabled);
    x86_64_serial_write_u32("Network e1000 interrupt line: ", state->network_interrupt_line);
    x86_64_serial_write_u32("Network e1000 interrupt pin: ", state->network_interrupt_pin);
    x86_64_serial_write_u32("Network e1000 PCI transport ready: ", state->network_pci_transport_ready);
    x86_64_serial_write_hex64("Network e1000 MMIO virtual: 0x", state->network_mmio_virtual_address);
    x86_64_serial_write_u32("Network e1000 MMIO mapped: ", state->network_mmio_mapped);
    x86_64_serial_write_u32("Network e1000 register MMIO ready: ", state->network_register_mmio_ready);
    x86_64_serial_write_u32("Network e1000 registers read: ", state->network_registers_read);
    x86_64_serial_write_hex32("Network e1000 CTRL: 0x", state->network_ctrl_register);
    x86_64_serial_write_hex32("Network e1000 STATUS: 0x", state->network_status_register);
    x86_64_serial_write_hex32("Network e1000 MAC low: 0x", state->network_mac_low);
    x86_64_serial_write_hex32("Network e1000 MAC high: 0x", state->network_mac_high);
    x86_64_serial_write_u32("Network MAC register read ready: ", state->network_mac_ready);
    x86_64_serial_write_u32("Network link register read ready: ", state->network_link_state_known);
    x86_64_serial_write_u32("Network link up: ", state->network_link_up);
    x86_64_serial_write_u32("Network e1000 RX descriptors: ", state->network_rx_descriptor_count);
    x86_64_serial_write_u32("Network e1000 TX descriptors: ", state->network_tx_descriptor_count);
    x86_64_serial_write_hex64("Network e1000 RX ring physical: 0x", state->network_rx_ring_physical_address);
    x86_64_serial_write_hex64("Network e1000 RX ring virtual: 0x", state->network_rx_ring_virtual_address);
    x86_64_serial_write_hex64("Network e1000 TX ring physical: 0x", state->network_tx_ring_physical_address);
    x86_64_serial_write_hex64("Network e1000 TX ring virtual: 0x", state->network_tx_ring_virtual_address);
    x86_64_serial_write_u32("Network e1000 RX packet buffers: ", state->network_rx_packet_buffers_allocated);
    x86_64_serial_write_u32("Network e1000 TX packet buffers: ", state->network_tx_packet_buffers_allocated);
    x86_64_serial_write_u32("Network e1000 RX ring allocated: ", state->network_rx_ring_allocated);
    x86_64_serial_write_u32("Network e1000 TX ring allocated: ", state->network_tx_ring_allocated);
    x86_64_serial_write_u32("Network e1000 RX head initialized: ", state->network_rx_head_initialized);
    x86_64_serial_write_u32("Network e1000 RX tail initialized: ", state->network_rx_tail_initialized);
    x86_64_serial_write_u32("Network e1000 TX head initialized: ", state->network_tx_head_initialized);
    x86_64_serial_write_u32("Network e1000 TX tail initialized: ", state->network_tx_tail_initialized);
    x86_64_serial_write_u32("Network e1000 RX ring programmed: ", state->network_rx_ring_programmed);
    x86_64_serial_write_u32("Network e1000 TX ring programmed: ", state->network_tx_ring_programmed);
    x86_64_serial_write_u32("Network e1000 RX enabled: ", state->network_rx_enabled);
    x86_64_serial_write_u32("Network e1000 TX enabled: ", state->network_tx_enabled);
    x86_64_serial_write_u32("Network e1000 TX packet queued: ", state->network_tx_packet_queued);
    x86_64_serial_write_u32("Network e1000 TX descriptor command set: ", state->network_tx_descriptor_command_set);
    x86_64_serial_write_u32("Network e1000 TX tail advanced: ", state->network_tx_tail_advanced);
    x86_64_serial_write_u32("Network e1000 TX completion observed: ", state->network_tx_completion_observed);
    x86_64_serial_write_u32("Network e1000 RX poll ready: ", state->network_rx_poll_ready);
    x86_64_serial_write_u32("Network e1000 RX descriptors inspected: ", state->network_rx_descriptors_inspected);
    x86_64_serial_write_u32("Network e1000 RX packets observed: ", state->network_rx_packets_observed);
    x86_64_serial_write_u32("Network e1000 ring foundation ready: ", state->network_ring_foundation_ready);
    x86_64_serial_write_u32("Network driver foundation ready: ", state->network_driver_foundation_ready);
}

static void report_usb_hid_foundation(const struct x86_64_pci_state *state)
{
    x86_64_serial_write_line("x86_64 USB HID foundation online");
    x86_64_serial_write_u32("USB HID PCI ready: ", state->config_io_ready);
    x86_64_serial_write_u32("USB HID controllers: ", state->usb_controllers);
    x86_64_serial_write_u32("USB HID UHCI controllers: ", state->usb_uhci_controllers);
    x86_64_serial_write_u32("USB HID OHCI controllers: ", state->usb_ohci_controllers);
    x86_64_serial_write_u32("USB HID EHCI controllers: ", state->usb_ehci_controllers);
    x86_64_serial_write_u32("USB HID xHCI controllers: ", state->usb_xhci_controllers);
    x86_64_serial_write_u32("USB HID controller found: ", state->first_usb_found);
    x86_64_serial_write_u32("USB HID xHCI ready: ", state->first_xhci_found);
    x86_64_serial_write_hex32("USB HID xHCI BAR0 raw: 0x", state->first_xhci.bar0);
    x86_64_serial_write_hex32("USB HID xHCI BAR1 raw: 0x", state->usb_xhci_bar1_raw);
    x86_64_serial_write_u32("USB HID xHCI BAR0 memory: ", state->usb_xhci_bar0_memory);
    x86_64_serial_write_u32("USB HID xHCI BAR0 64-bit: ", state->usb_xhci_bar0_64bit);
    x86_64_serial_write_hex64("USB HID xHCI MMIO base: 0x", state->usb_xhci_mmio_base);
    x86_64_serial_write_hex64("USB HID xHCI MMIO virtual: 0x", state->usb_xhci_mmio_virtual_address);
    x86_64_serial_write_u32("USB HID xHCI memory space enabled: ", state->usb_xhci_memory_space_enabled);
    x86_64_serial_write_u32("USB HID xHCI bus master enabled: ", state->usb_xhci_bus_master_enabled);
    x86_64_serial_write_u32("USB HID xHCI MMIO mapped: ", state->usb_xhci_mmio_mapped);
    x86_64_serial_write_u32("USB HID xHCI register MMIO ready: ", state->usb_xhci_register_mmio_ready);
    x86_64_serial_write_u32("USB HID xHCI registers read: ", state->usb_xhci_registers_read);
    x86_64_serial_write_u32("USB HID xHCI capability length: ", state->usb_xhci_cap_length);
    x86_64_serial_write_hex32("USB HID xHCI version: 0x", state->usb_xhci_hci_version);
    x86_64_serial_write_hex32("USB HID xHCI HCSPARAMS1: 0x", state->usb_xhci_hcs_params1);
    x86_64_serial_write_hex32("USB HID xHCI HCSPARAMS2: 0x", state->usb_xhci_hcs_params2);
    x86_64_serial_write_hex32("USB HID xHCI HCCPARAMS1: 0x", state->usb_xhci_hcc_params1);
    x86_64_serial_write_u32("USB HID xHCI max slots: ", state->usb_xhci_max_slots);
    x86_64_serial_write_u32("USB HID xHCI max ports: ", state->usb_xhci_max_ports);
    x86_64_serial_write_u32("USB HID xHCI scratchpad buffers: ", state->usb_xhci_scratchpad_buffers);
    x86_64_serial_write_u32("USB HID xHCI 64-byte context: ", state->usb_xhci_context_size_64);
    x86_64_serial_write_hex32("USB HID xHCI USBCMD: 0x", state->usb_xhci_usb_command);
    x86_64_serial_write_hex32("USB HID xHCI USBSTS: 0x", state->usb_xhci_usb_status);
    x86_64_serial_write_u32("USB HID xHCI ports scanned: ", state->usb_xhci_ports_scanned);
    x86_64_serial_write_u32("USB HID xHCI connected ports: ", state->usb_xhci_ports_connected);
    x86_64_serial_write_u32("USB HID xHCI enabled ports: ", state->usb_xhci_ports_enabled);
    x86_64_serial_write_u32("USB HID xHCI operational ready: ", state->usb_xhci_operational_ready);
    x86_64_serial_write_u32("USB HID xHCI register foundation ready: ", state->usb_xhci_register_foundation_ready);
    x86_64_serial_write_u32("USB HID boot keyboard path ready: ", state->usb_hid_boot_keyboard_ready);
    x86_64_serial_write_u32("USB HID boot mouse path ready: ", state->usb_hid_boot_mouse_ready);
    x86_64_serial_write_u32("USB HID driver foundation ready: ", state->usb_hid_foundation_ready);
}

void x86_64_pci_scan(struct x86_64_pci_state *state)
{
    u32 bus;
    u32 device;

    last_pci_scan_state = state;
    state->initialized = 0U;
    state->config_io_ready = 0U;
    state->devices_found = 0U;
    state->multifunction_devices = 0U;
    state->storage_controllers = 0U;
    state->ahci_controllers = 0U;
    state->nvme_controllers = 0U;
    state->network_controllers = 0U;
    state->ethernet_controllers = 0U;
    state->e1000_controllers = 0U;
    state->network_mmio_ready = 0U;
    state->network_io_ready = 0U;
    state->network_bar0_memory = 0U;
    state->network_bar0_io = 0U;
    state->network_bar0_64bit = 0U;
    state->network_bar0_prefetchable = 0U;
    state->network_bar0_base = 0U;
    state->network_bar1_raw = 0U;
    state->network_bar1_io = 0U;
    state->network_io_base = 0U;
    state->network_command_mem_enabled = 0U;
    state->network_command_io_enabled = 0U;
    state->network_command_bus_master_enabled = 0U;
    state->network_interrupt_line = 0U;
    state->network_interrupt_pin = 0U;
    state->network_pci_transport_ready = 0U;
    state->network_mmio_virtual_address = 0ULL;
    state->network_mmio_mapped = 0U;
    state->network_register_mmio_ready = 0U;
    state->network_registers_read = 0U;
    state->network_ctrl_register = 0U;
    state->network_status_register = 0U;
    state->network_mac_low = 0U;
    state->network_mac_high = 0U;
    state->network_mac_ready = 0U;
    state->network_link_state_known = 0U;
    state->network_link_up = 0U;
    state->network_rx_descriptor_count = 0U;
    state->network_tx_descriptor_count = 0U;
    state->network_rx_ring_physical_address = 0ULL;
    state->network_rx_ring_virtual_address = 0ULL;
    state->network_tx_ring_physical_address = 0ULL;
    state->network_tx_ring_virtual_address = 0ULL;
    state->network_rx_packet_buffers_allocated = 0U;
    state->network_tx_packet_buffers_allocated = 0U;
    for (u32 i = 0U; i < X86_64_E1000_RX_DESCRIPTOR_COUNT; ++i) {
        state->network_rx_packet_buffer_pages[i] = 0ULL;
    }
    for (u32 i = 0U; i < X86_64_E1000_TX_DESCRIPTOR_COUNT; ++i) {
        state->network_tx_packet_buffer_pages[i] = 0ULL;
    }
    state->network_rx_ring_allocated = 0U;
    state->network_tx_ring_allocated = 0U;
    state->network_rx_head_initialized = 0U;
    state->network_rx_tail_initialized = 0U;
    state->network_tx_head_initialized = 0U;
    state->network_tx_tail_initialized = 0U;
    state->network_rx_ring_programmed = 0U;
    state->network_tx_ring_programmed = 0U;
    state->network_rx_enabled = 0U;
    state->network_tx_enabled = 0U;
    state->network_tx_packet_queued = 0U;
    state->network_tx_descriptor_command_set = 0U;
    state->network_tx_tail_advanced = 0U;
    state->network_tx_completion_observed = 0U;
    state->network_rx_poll_ready = 0U;
    state->network_rx_descriptors_inspected = 0U;
    state->network_rx_packets_observed = 0U;
    state->network_ring_foundation_ready = 0U;
    state->network_driver_foundation_ready = 0U;
    state->serial_bus_controllers = 0U;
    state->usb_controllers = 0U;
    state->usb_uhci_controllers = 0U;
    state->usb_ohci_controllers = 0U;
    state->usb_ehci_controllers = 0U;
    state->usb_xhci_controllers = 0U;
    state->first_ahci_found = 0U;
    state->first_nvme_found = 0U;
    state->first_network_found = 0U;
    state->first_ethernet_found = 0U;
    state->first_e1000_found = 0U;
    state->first_usb_found = 0U;
    state->first_xhci_found = 0U;
    state->usb_hid_foundation_ready = 0U;
    state->usb_hid_boot_keyboard_ready = 0U;
    state->usb_hid_boot_mouse_ready = 0U;
    state->usb_xhci_bar0_memory = 0U;
    state->usb_xhci_bar0_64bit = 0U;
    state->usb_xhci_mmio_base = 0ULL;
    state->usb_xhci_bar1_raw = 0U;
    state->usb_xhci_memory_space_enabled = 0U;
    state->usb_xhci_bus_master_enabled = 0U;
    state->usb_xhci_mmio_virtual_address = 0ULL;
    state->usb_xhci_mmio_mapped = 0U;
    state->usb_xhci_register_mmio_ready = 0U;
    state->usb_xhci_registers_read = 0U;
    state->usb_xhci_cap_length = 0U;
    state->usb_xhci_hci_version = 0U;
    state->usb_xhci_hcs_params1 = 0U;
    state->usb_xhci_hcs_params2 = 0U;
    state->usb_xhci_hcc_params1 = 0U;
    state->usb_xhci_max_slots = 0U;
    state->usb_xhci_max_ports = 0U;
    state->usb_xhci_scratchpad_buffers = 0U;
    state->usb_xhci_context_size_64 = 0U;
    state->usb_xhci_usb_command = 0U;
    state->usb_xhci_usb_status = 0U;
    state->usb_xhci_ports_scanned = 0U;
    state->usb_xhci_ports_connected = 0U;
    state->usb_xhci_ports_enabled = 0U;
    state->usb_xhci_operational_ready = 0U;
    state->usb_xhci_register_foundation_ready = 0U;
    clear_device_ref(&state->first_ahci);
    clear_device_ref(&state->first_nvme);
    clear_device_ref(&state->first_network);
    clear_device_ref(&state->first_ethernet);
    clear_device_ref(&state->first_e1000);
    clear_device_ref(&state->first_usb);
    clear_device_ref(&state->first_xhci);

    state->config_io_ready = 1U;

    for (bus = 0U; bus < X86_64_PCI_MAX_BUS; bus++) {
        for (device = 0U; device < X86_64_PCI_MAX_DEVICE; device++) {
            u32 id = pci_read32(bus, device, 0U, 0x00U);
            u32 header;
            u32 function_limit;
            u32 function;

            if ((id & 0xFFFFU) == X86_64_PCI_VENDOR_NONE) {
                continue;
            }

            header = pci_read32(bus, device, 0U, 0x0CU);
            function_limit = (((header >> 16U) & 0x80U) != 0U) ?
                X86_64_PCI_MAX_FUNCTION : 1U;
            if (function_limit == X86_64_PCI_MAX_FUNCTION) {
                state->multifunction_devices++;
            }

            for (function = 0U; function < function_limit; function++) {
                inspect_function(state, bus, device, function);
            }
        }
    }

    state->initialized = 1U;
    finalize_network_state(state);
    finalize_xhci_state(state);

    report_network_foundation(state);
    report_usb_hid_foundation(state);
    published_pci_state = *state;
}

void x86_64_pci_apply_e1000_mmio_mapping(const struct x86_64_paging_builder_state *builder)
{
    struct x86_64_pci_state *state = last_pci_scan_state;
    u64 e1000_physical_base;
    u64 e1000_offset;

    if ((state == 0) || (builder == 0) || (state->first_e1000_found == 0U)) {
        return;
    }

    e1000_physical_base = align_down_huge((u64)state->network_bar0_base);
    e1000_offset = (u64)state->network_bar0_base - e1000_physical_base;

    if ((state->network_mmio_ready != 0U) &&
        (builder->ahci_mmio_mapped != 0U) &&
        (builder->ahci_mmio_physical_base <= e1000_physical_base) &&
        ((e1000_physical_base + e1000_offset) <
         (builder->ahci_mmio_physical_base + builder->ahci_mmio_bytes))) {
        state->network_mmio_virtual_address =
            builder->ahci_mmio_virtual_base +
            ((u64)state->network_bar0_base - builder->ahci_mmio_physical_base);
        state->network_mmio_mapped = 1U;
    }

    probe_e1000_mmio_registers(state);
    report_network_foundation(state);
    published_pci_state = *state;
}

void x86_64_pci_apply_xhci_mmio_mapping(const struct x86_64_paging_builder_state *builder)
{
    struct x86_64_pci_state *state = last_pci_scan_state;
    u64 xhci_physical_base;

    if ((state == 0) || (builder == 0) || (state->first_xhci_found == 0U)) {
        return;
    }

    xhci_physical_base = state->usb_xhci_mmio_base;
    if ((state->usb_xhci_bar0_memory != 0U) &&
        (xhci_physical_base != 0ULL) &&
        (builder->ahci_mmio_mapped != 0U) &&
        (builder->ahci_mmio_physical_base <= xhci_physical_base) &&
        (xhci_physical_base <
         (builder->ahci_mmio_physical_base + builder->ahci_mmio_bytes))) {
        state->usb_xhci_mmio_virtual_address =
            builder->ahci_mmio_virtual_base +
            (xhci_physical_base - builder->ahci_mmio_physical_base);
        state->usb_xhci_mmio_mapped = 1U;
    }

    probe_xhci_mmio_registers(state);
    report_usb_hid_foundation(state);
    published_pci_state = *state;
}

const struct x86_64_pci_state *x86_64_pci_get_state(void)
{
    return &published_pci_state;
}
