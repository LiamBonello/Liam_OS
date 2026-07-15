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
    u32 power_management_ready;
};

void x86_64_acpi_probe(struct x86_64_acpi_state *state);

#endif
