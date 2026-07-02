#include "pci.h"

#include "console.h"
#include "paging_builder.h"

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
#define X86_64_E1000_REG_CTRL 0x0000U
#define X86_64_E1000_REG_STATUS 0x0008U
#define X86_64_E1000_REG_RAL0 0x5400U
#define X86_64_E1000_REG_RAH0 0x5404U
#define X86_64_E1000_STATUS_LINK_UP 0x00000002U
#define X86_64_E1000_RAH_ADDRESS_MASK 0x0000FFFFU

static struct x86_64_pci_state *last_pci_scan_state;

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
        state->nvme_controllers++;
        if (state->first_nvme_found == 0U) {
            store_device_ref(&state->first_nvme,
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
        state->usb_xhci_controllers++;
        if (state->first_xhci_found == 0U) {
            store_device_ref(&state->first_xhci,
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
            state->first_xhci_found = 1U;
        }
    }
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
    state->network_driver_foundation_ready =
        ((state->network_pci_transport_ready != 0U) &&
         (state->network_mmio_mapped != 0U) &&
         (state->network_register_mmio_ready != 0U) &&
         (state->network_registers_read != 0U) &&
         (state->network_mac_ready != 0U) &&
         (state->network_link_state_known != 0U)) ? 1U : 0U;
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
    refresh_network_driver_ready(state);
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
    x86_64_serial_write_u32("Network e1000 register IO ready: ", state->network_register_io_ready);
    x86_64_serial_write_u32("Network e1000 register MMIO ready: ", state->network_register_mmio_ready);
    x86_64_serial_write_u32("Network e1000 registers read: ", state->network_registers_read);
    x86_64_serial_write_hex32("Network e1000 CTRL: 0x", state->network_ctrl_register);
    x86_64_serial_write_hex32("Network e1000 STATUS: 0x", state->network_status_register);
    x86_64_serial_write_hex32("Network e1000 MAC low: 0x", state->network_mac_low);
    x86_64_serial_write_hex32("Network e1000 MAC high: 0x", state->network_mac_high);
    x86_64_serial_write_u32("Network MAC register read ready: ", state->network_mac_ready);
    x86_64_serial_write_u32("Network link register read ready: ", state->network_link_state_known);
    x86_64_serial_write_u32("Network link up: ", state->network_link_up);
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
    state->network_register_io_ready = 0U;
    state->network_register_mmio_ready = 0U;
    state->network_registers_read = 0U;
    state->network_ctrl_register = 0U;
    state->network_status_register = 0U;
    state->network_mac_low = 0U;
    state->network_mac_high = 0U;
    state->network_mac_ready = 0U;
    state->network_link_state_known = 0U;
    state->network_link_up = 0U;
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
    state->usb_hid_boot_keyboard_ready = (state->usb_controllers != 0U) ? 1U : 0U;
    state->usb_hid_boot_mouse_ready = (state->usb_controllers != 0U) ? 1U : 0U;
    state->usb_hid_foundation_ready =
        ((state->initialized != 0U) &&
         (state->config_io_ready != 0U) &&
         (state->usb_controllers != 0U)) ? 1U : 0U;

    report_network_foundation(state);
    report_usb_hid_foundation(state);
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
        (builder->ahci_mmio_physical_base == e1000_physical_base)) {
        state->network_mmio_virtual_address = builder->ahci_mmio_virtual_base + e1000_offset;
        state->network_mmio_mapped = 1U;
    }

    probe_e1000_mmio_registers(state);
    report_network_foundation(state);
}
