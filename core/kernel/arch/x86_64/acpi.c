#include "acpi.h"

#define X86_64_ACPI_RSDP_SIGNATURE_BYTES 8U
#define X86_64_ACPI_RSDP_V1_BYTES 20U
#define X86_64_ACPI_RSDP_V2_MIN_BYTES 36U
#define X86_64_ACPI_EBDA_SEGMENT_POINTER 0x40EULL
#define X86_64_ACPI_EBDA_MAX_BYTES 1024U
#define X86_64_ACPI_BIOS_SEARCH_BASE 0x000E0000ULL
#define X86_64_ACPI_BIOS_SEARCH_LIMIT 0x00100000ULL
#define X86_64_ACPI_SCAN_STEP 16ULL
#define X86_64_ACPI_SDT_HEADER_BYTES 36U
#define X86_64_ACPI_TABLE_MAX_BYTES 65536U
#define X86_64_ACPI_FADT_PM_PROFILE_OFFSET 45U
#define X86_64_ACPI_FADT_SCI_INT_OFFSET 46U
#define X86_64_ACPI_FADT_SMI_CMD_OFFSET 48U
#define X86_64_ACPI_FADT_ACPI_ENABLE_OFFSET 52U
#define X86_64_ACPI_FADT_PM1A_EVT_OFFSET 56U
#define X86_64_ACPI_FADT_PM1A_CNT_OFFSET 64U
#define X86_64_ACPI_FADT_PM_TMR_OFFSET 76U
#define X86_64_ACPI_FADT_PM1_EVT_LEN_OFFSET 88U
#define X86_64_ACPI_FADT_PM1_CNT_LEN_OFFSET 89U
#define X86_64_ACPI_FADT_FLAGS_OFFSET 112U
#define X86_64_ACPI_FADT_RESET_REG_OFFSET 116U
#define X86_64_ACPI_FADT_RESET_VALUE_OFFSET 128U
#define X86_64_ACPI_FADT_FLAG_POWER_BUTTON_CONTROL_METHOD (1U << 4U)
#define X86_64_ACPI_FADT_FLAG_SLEEP_BUTTON_CONTROL_METHOD (1U << 5U)
#define X86_64_ACPI_FADT_FLAG_RESET_REG_SUPPORTED (1U << 10U)

struct x86_64_acpi_sdt_header {
    char signature[4];
    u32 length;
    u8 revision;
    u8 checksum;
    char oem_id[6];
    char oem_table_id[8];
    u32 oem_revision;
    u32 creator_id;
    u32 creator_revision;
} __attribute__((packed));

struct x86_64_acpi_gas {
    u8 address_space_id;
    u8 register_bit_width;
    u8 register_bit_offset;
    u8 access_size;
    u64 address;
} __attribute__((packed));

struct x86_64_acpi_rsdp {
    char signature[8];
    u8 checksum;
    char oem_id[6];
    u8 revision;
    u32 rsdt_address;
    u32 length;
    u64 xsdt_address;
    u8 extended_checksum;
    u8 reserved[3];
} __attribute__((packed));

static void clear_state(struct x86_64_acpi_state *state)
{
    u8 *bytes = (u8 *)state;
    for (usize i = 0; i < sizeof(*state); ++i) {
        bytes[i] = 0U;
    }
}

static u32 bytes_equal(const char *left, const char *right, u32 count)
{
    for (u32 i = 0U; i < count; ++i) {
        if (left[i] != right[i]) {
            return 0U;
        }
    }
    return 1U;
}

static u32 checksum_ok(const u8 *bytes, u32 count)
{
    u8 sum = 0U;
    for (u32 i = 0U; i < count; ++i) {
        sum = (u8)(sum + bytes[i]);
    }
    return (sum == 0U) ? 1U : 0U;
}

static u16 read_u16(const u8 *bytes, u32 offset)
{
    return (u16)((u16)bytes[offset] |
                 ((u16)bytes[offset + 1U] << 8U));
}

static u32 read_u32(const u8 *bytes, u32 offset)
{
    return ((u32)bytes[offset]) |
           ((u32)bytes[offset + 1U] << 8U) |
           ((u32)bytes[offset + 2U] << 16U) |
           ((u32)bytes[offset + 3U] << 24U);
}

static const struct x86_64_acpi_sdt_header *table_at(u64 address)
{
    if (address == 0ULL) {
        return (const struct x86_64_acpi_sdt_header *)0;
    }

    const struct x86_64_acpi_sdt_header *header =
        (const struct x86_64_acpi_sdt_header *)(usize)address;
    if (header->length < X86_64_ACPI_SDT_HEADER_BYTES ||
        header->length > X86_64_ACPI_TABLE_MAX_BYTES) {
        return (const struct x86_64_acpi_sdt_header *)0;
    }
    return header;
}

static u32 table_checksum_ok(const struct x86_64_acpi_sdt_header *header)
{
    if (header == (const struct x86_64_acpi_sdt_header *)0) {
        return 0U;
    }
    return checksum_ok((const u8 *)header, header->length);
}

static const struct x86_64_acpi_rsdp *scan_range(u64 base, u64 limit)
{
    if (base >= limit) {
        return (const struct x86_64_acpi_rsdp *)0;
    }

    for (u64 address = base; address + X86_64_ACPI_RSDP_V1_BYTES <= limit;
         address += X86_64_ACPI_SCAN_STEP) {
        const struct x86_64_acpi_rsdp *rsdp =
            (const struct x86_64_acpi_rsdp *)(usize)address;
        if (bytes_equal(rsdp->signature, "RSD PTR ", X86_64_ACPI_RSDP_SIGNATURE_BYTES) != 0U &&
            checksum_ok((const u8 *)rsdp, X86_64_ACPI_RSDP_V1_BYTES) != 0U) {
            return rsdp;
        }
    }

    return (const struct x86_64_acpi_rsdp *)0;
}

static u64 ebda_base(void)
{
    const u16 *segment = (const u16 *)(usize)X86_64_ACPI_EBDA_SEGMENT_POINTER;
    return ((u64)(*segment)) << 4;
}

static void retain_rsdp(struct x86_64_acpi_state *state,
                        const struct x86_64_acpi_rsdp *rsdp)
{
    if (rsdp == (const struct x86_64_acpi_rsdp *)0) {
        return;
    }

    state->rsdp_found = 1U;
    state->checksum_ok = checksum_ok((const u8 *)rsdp, X86_64_ACPI_RSDP_V1_BYTES);
    state->revision = rsdp->revision;
    state->rsdt_address = rsdp->rsdt_address;
    state->xsdt_address = 0ULL;
    state->extended_checksum_ok = 0U;

    if (rsdp->revision >= 2U &&
        rsdp->length >= X86_64_ACPI_RSDP_V2_MIN_BYTES) {
        state->xsdt_address = rsdp->xsdt_address;
        state->extended_checksum_ok = checksum_ok((const u8 *)rsdp, rsdp->length);
    }

    state->table_pointer_ready =
        ((state->checksum_ok != 0U) &&
         (state->rsdt_address != 0U ||
          (state->extended_checksum_ok != 0U && state->xsdt_address != 0ULL))) ? 1U : 0U;
}

static void retain_fadt(struct x86_64_acpi_state *state,
                        const struct x86_64_acpi_sdt_header *fadt)
{
    if (fadt == (const struct x86_64_acpi_sdt_header *)0 ||
        fadt->length < X86_64_ACPI_FADT_FLAGS_OFFSET + 4U) {
        return;
    }

    const u8 *bytes = (const u8 *)fadt;
    u32 flags = read_u32(bytes, X86_64_ACPI_FADT_FLAGS_OFFSET);

    state->fadt_found = 1U;
    state->fadt_checksum_ok = table_checksum_ok(fadt);
    state->fadt_revision = fadt->revision;
    state->fadt_length = fadt->length;
    state->preferred_pm_profile = bytes[X86_64_ACPI_FADT_PM_PROFILE_OFFSET];
    state->sci_interrupt = read_u16(bytes, X86_64_ACPI_FADT_SCI_INT_OFFSET);
    state->smi_command_port = read_u32(bytes, X86_64_ACPI_FADT_SMI_CMD_OFFSET);
    state->acpi_enable_value = bytes[X86_64_ACPI_FADT_ACPI_ENABLE_OFFSET];
    state->pm1a_event_block = read_u32(bytes, X86_64_ACPI_FADT_PM1A_EVT_OFFSET);
    state->pm1a_control_block = read_u32(bytes, X86_64_ACPI_FADT_PM1A_CNT_OFFSET);
    state->pm_timer_block = read_u32(bytes, X86_64_ACPI_FADT_PM_TMR_OFFSET);
    state->pm1_event_length = bytes[X86_64_ACPI_FADT_PM1_EVT_LEN_OFFSET];
    state->pm1_control_length = bytes[X86_64_ACPI_FADT_PM1_CNT_LEN_OFFSET];
    if (fadt->length >= X86_64_ACPI_FADT_RESET_VALUE_OFFSET + 1U) {
        const struct x86_64_acpi_gas *reset =
            (const struct x86_64_acpi_gas *)(const void *)(bytes + X86_64_ACPI_FADT_RESET_REG_OFFSET);
        state->reset_register_space = reset->address_space_id;
        state->reset_register_bit_width = reset->register_bit_width;
        state->reset_register_address_low = (u32)(reset->address & 0xFFFFFFFFULL);
        state->reset_value = bytes[X86_64_ACPI_FADT_RESET_VALUE_OFFSET];
        state->reset_register_ready =
            (((flags & X86_64_ACPI_FADT_FLAG_RESET_REG_SUPPORTED) != 0U) &&
             (reset->address != 0ULL) &&
             (reset->register_bit_width >= 8U)) ? 1U : 0U;
    }
    state->fixed_power_button_ready =
        (((flags & X86_64_ACPI_FADT_FLAG_POWER_BUTTON_CONTROL_METHOD) == 0U) &&
         (state->pm1a_event_block != 0U) &&
         (state->pm1_event_length >= 4U)) ? 1U : 0U;
    state->fixed_sleep_button_ready =
        (((flags & X86_64_ACPI_FADT_FLAG_SLEEP_BUTTON_CONTROL_METHOD) == 0U) &&
         (state->pm1a_event_block != 0U) &&
         (state->pm1_event_length >= 4U)) ? 1U : 0U;
    state->power_management_ready =
        ((state->fadt_checksum_ok != 0U) &&
         (state->sci_interrupt != 0U) &&
         (state->pm1a_event_block != 0U) &&
         (state->pm1a_control_block != 0U)) ? 1U : 0U;
}

static void find_fadt_from_rsdt(struct x86_64_acpi_state *state, u32 rsdt_address)
{
    const struct x86_64_acpi_sdt_header *rsdt = table_at((u64)rsdt_address);
    if (rsdt == (const struct x86_64_acpi_sdt_header *)0 ||
        bytes_equal(rsdt->signature, "RSDT", 4U) == 0U) {
        return;
    }

    state->sdt_checksum_ok = table_checksum_ok(rsdt);
    if (state->sdt_checksum_ok == 0U) {
        return;
    }

    u32 entries = (rsdt->length - X86_64_ACPI_SDT_HEADER_BYTES) / 4U;
    const u8 *bytes = (const u8 *)rsdt;
    for (u32 i = 0U; i < entries; ++i) {
        u32 address = read_u32(bytes, X86_64_ACPI_SDT_HEADER_BYTES + (i * 4U));
        const struct x86_64_acpi_sdt_header *table = table_at((u64)address);
        if (table != (const struct x86_64_acpi_sdt_header *)0 &&
            bytes_equal(table->signature, "FACP", 4U) != 0U) {
            retain_fadt(state, table);
            return;
        }
    }
}

static void find_fadt_from_xsdt(struct x86_64_acpi_state *state, u64 xsdt_address)
{
    const struct x86_64_acpi_sdt_header *xsdt = table_at(xsdt_address);
    if (xsdt == (const struct x86_64_acpi_sdt_header *)0 ||
        bytes_equal(xsdt->signature, "XSDT", 4U) == 0U) {
        return;
    }

    state->sdt_checksum_ok = table_checksum_ok(xsdt);
    if (state->sdt_checksum_ok == 0U) {
        return;
    }

    u32 entries = (xsdt->length - X86_64_ACPI_SDT_HEADER_BYTES) / 8U;
    const u8 *bytes = (const u8 *)xsdt;
    for (u32 i = 0U; i < entries; ++i) {
        u32 offset = X86_64_ACPI_SDT_HEADER_BYTES + (i * 8U);
        u64 address = ((u64)read_u32(bytes, offset)) |
                      ((u64)read_u32(bytes, offset + 4U) << 32U);
        const struct x86_64_acpi_sdt_header *table = table_at(address);
        if (table != (const struct x86_64_acpi_sdt_header *)0 &&
            bytes_equal(table->signature, "FACP", 4U) != 0U) {
            retain_fadt(state, table);
            return;
        }
    }
}

void x86_64_acpi_probe(struct x86_64_acpi_state *state)
{
    if (state == (struct x86_64_acpi_state *)0) {
        return;
    }

    clear_state(state);
    state->initialized = 1U;

    u64 ebda = ebda_base();
    if (ebda >= 0x80000ULL && ebda < X86_64_ACPI_BIOS_SEARCH_BASE) {
        state->ebda_scanned = 1U;
        retain_rsdp(state, scan_range(ebda, ebda + X86_64_ACPI_EBDA_MAX_BYTES));
    }

    if (state->rsdp_found == 0U) {
        state->bios_area_scanned = 1U;
        retain_rsdp(state, scan_range(X86_64_ACPI_BIOS_SEARCH_BASE,
                                      X86_64_ACPI_BIOS_SEARCH_LIMIT));
    }

    state->discovery_ready =
        ((state->initialized != 0U) &&
         ((state->ebda_scanned != 0U) || (state->bios_area_scanned != 0U))) ? 1U : 0U;

    if (state->table_pointer_ready != 0U &&
        state->extended_checksum_ok != 0U &&
        state->xsdt_address != 0ULL) {
        find_fadt_from_xsdt(state, state->xsdt_address);
    }
    if (state->fadt_found == 0U &&
        state->table_pointer_ready != 0U &&
        state->rsdt_address != 0U) {
        find_fadt_from_rsdt(state, state->rsdt_address);
    }
}
