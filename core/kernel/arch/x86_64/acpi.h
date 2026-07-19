#ifndef LIAM_OS_X86_64_ACPI_H
#define LIAM_OS_X86_64_ACPI_H

#include "types.h"

struct x86_64_acpi_state {
    u32 initialized;
    u32 ebda_scanned;
    u32 bios_area_scanned;
    u32 rsdp_found;
    u32 checksum_ok;
    u32 extended_checksum_ok;
    u32 revision;
    u32 rsdt_address;
    u64 xsdt_address;
    u32 table_pointer_ready;
    u32 discovery_ready;
    u32 sdt_checksum_ok;
    u32 fadt_found;
    u32 fadt_checksum_ok;
    u32 fadt_revision;
    u32 fadt_length;
    u32 preferred_pm_profile;
    u32 sci_interrupt;
    u32 smi_command_port;
    u32 acpi_enable_value;
    u32 pm1a_event_block;
    u32 pm1a_control_block;
    u32 pm_timer_block;
    u32 pm1_event_length;
    u32 pm1_control_length;
    u32 reset_register_ready;
    u32 reset_register_space;
    u32 reset_register_bit_width;
    u32 reset_register_address_low;
    u32 reset_value;
    u32 fixed_power_button_ready;
    u32 fixed_sleep_button_ready;
    u32 power_management_ready;
};

void x86_64_acpi_probe(struct x86_64_acpi_state *state);

#endif
