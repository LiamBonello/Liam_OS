#include "acpi.h"

#define X86_64_ACPI_RSDP_SIGNATURE_BYTES 8U
#define X86_64_ACPI_RSDP_V1_BYTES 20U
#define X86_64_ACPI_RSDP_V2_MIN_BYTES 36U
#define X86_64_ACPI_EBDA_SEGMENT_POINTER 0x40EULL
#define X86_64_ACPI_EBDA_MAX_BYTES 1024U
#define X86_64_ACPI_BIOS_SEARCH_BASE 0x000E0000ULL
#define X86_64_ACPI_BIOS_SEARCH_LIMIT 0x00100000ULL
#define X86_64_ACPI_SCAN_STEP 16ULL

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
    state->power_management_ready = 0U;
}
