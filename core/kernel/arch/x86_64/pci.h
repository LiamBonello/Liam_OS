#ifndef LIAM_OS_X86_64_PCI_H
#define LIAM_OS_X86_64_PCI_H

#include "types.h"

#define X86_64_PCI_VENDOR_NONE 0xFFFFU
#define X86_64_E1000_RX_DESCRIPTOR_COUNT 16U
#define X86_64_E1000_TX_DESCRIPTOR_COUNT 16U

struct x86_64_paging_builder_state;

struct x86_64_pci_device_ref {
    u8 bus;
    u8 device;
    u8 function;
    u16 vendor_id;
    u16 device_id;
    u16 command;
    u16 status;
    u8 class_code;
    u8 subclass;
    u8 prog_if;
    u8 interrupt_line;
    u8 interrupt_pin;
    u32 bar0;
    u32 bar1;
    u32 bar5;
};

struct x86_64_pci_state {
    u32 initialized;
    u32 config_io_ready;
    u32 devices_found;
    u32 multifunction_devices;
    u32 storage_controllers;
    u32 ahci_controllers;
    u32 nvme_controllers;
    u32 network_controllers;
    u32 ethernet_controllers;
    u32 e1000_controllers;
    u32 network_mmio_ready;
    u32 network_io_ready;
    u32 network_bar0_memory;
    u32 network_bar0_io;
    u32 network_bar0_64bit;
    u32 network_bar0_prefetchable;
    u32 network_bar0_base;
    u32 network_bar1_raw;
    u32 network_bar1_io;
    u32 network_io_base;
    u32 network_command_mem_enabled;
    u32 network_command_io_enabled;
    u32 network_command_bus_master_enabled;
    u32 network_interrupt_line;
    u32 network_interrupt_pin;
    u32 network_pci_transport_ready;
    u64 network_mmio_virtual_address;
    u32 network_mmio_mapped;
    u32 network_register_mmio_ready;
    u32 network_registers_read;
    u32 network_ctrl_register;
    u32 network_status_register;
    u32 network_mac_low;
    u32 network_mac_high;
    u32 network_mac_ready;
    u32 network_link_state_known;
    u32 network_link_up;
    u32 network_rx_descriptor_count;
    u32 network_tx_descriptor_count;
    u64 network_rx_ring_physical_address;
    u64 network_rx_ring_virtual_address;
    u64 network_tx_ring_physical_address;
    u64 network_tx_ring_virtual_address;
    u32 network_rx_packet_buffers_allocated;
    u32 network_tx_packet_buffers_allocated;
    u64 network_rx_packet_buffer_pages[X86_64_E1000_RX_DESCRIPTOR_COUNT];
    u64 network_tx_packet_buffer_pages[X86_64_E1000_TX_DESCRIPTOR_COUNT];
    u32 network_rx_ring_allocated;
    u32 network_tx_ring_allocated;
    u32 network_rx_head_initialized;
    u32 network_rx_tail_initialized;
    u32 network_tx_head_initialized;
    u32 network_tx_tail_initialized;
    u32 network_rx_ring_programmed;
    u32 network_tx_ring_programmed;
    u32 network_rx_enabled;
    u32 network_tx_enabled;
    u32 network_tx_packet_queued;
    u32 network_tx_descriptor_command_set;
    u32 network_tx_tail_advanced;
    u32 network_tx_completion_observed;
    u32 network_rx_poll_ready;
    u32 network_rx_descriptors_inspected;
    u32 network_rx_packets_observed;
    u32 network_ring_foundation_ready;
    u32 network_driver_foundation_ready;
    u32 serial_bus_controllers;
    u32 usb_controllers;
    u32 usb_uhci_controllers;
    u32 usb_ohci_controllers;
    u32 usb_ehci_controllers;
    u32 usb_xhci_controllers;
    u32 first_ahci_found;
    u32 first_nvme_found;
    u32 first_network_found;
    u32 first_ethernet_found;
    u32 first_e1000_found;
    u32 first_usb_found;
    u32 first_xhci_found;
    u32 usb_hid_foundation_ready;
    u32 usb_hid_boot_keyboard_ready;
    u32 usb_hid_boot_mouse_ready;
    u32 usb_xhci_bar0_memory;
    u32 usb_xhci_bar0_64bit;
    u64 usb_xhci_mmio_base;
    u32 usb_xhci_bar1_raw;
    u32 usb_xhci_memory_space_enabled;
    u32 usb_xhci_bus_master_enabled;
    u64 usb_xhci_mmio_virtual_address;
    u32 usb_xhci_mmio_mapped;
    u32 usb_xhci_register_mmio_ready;
    u32 usb_xhci_registers_read;
    u32 usb_xhci_cap_length;
    u32 usb_xhci_hci_version;
    u32 usb_xhci_hcs_params1;
    u32 usb_xhci_hcs_params2;
    u32 usb_xhci_hcc_params1;
    u32 usb_xhci_max_slots;
    u32 usb_xhci_max_ports;
    u32 usb_xhci_scratchpad_buffers;
    u32 usb_xhci_context_size_64;
    u32 usb_xhci_usb_command;
    u32 usb_xhci_usb_status;
    u32 usb_xhci_ports_scanned;
    u32 usb_xhci_ports_connected;
    u32 usb_xhci_ports_enabled;
    u32 usb_xhci_operational_ready;
    u32 usb_xhci_register_foundation_ready;
    struct x86_64_pci_device_ref first_ahci;
    struct x86_64_pci_device_ref first_nvme;
    struct x86_64_pci_device_ref first_network;
    struct x86_64_pci_device_ref first_ethernet;
    struct x86_64_pci_device_ref first_e1000;
    struct x86_64_pci_device_ref first_usb;
    struct x86_64_pci_device_ref first_xhci;
};

void x86_64_pci_scan(struct x86_64_pci_state *state);
void x86_64_pci_apply_e1000_mmio_mapping(const struct x86_64_paging_builder_state *builder);
void x86_64_pci_apply_xhci_mmio_mapping(const struct x86_64_paging_builder_state *builder);
const struct x86_64_pci_state *x86_64_pci_get_state(void);

#endif
