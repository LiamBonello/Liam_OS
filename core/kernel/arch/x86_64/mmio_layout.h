#ifndef LIAM_OS_X86_64_MMIO_LAYOUT_H
#define LIAM_OS_X86_64_MMIO_LAYOUT_H

#include "memory_layout.h"

#define X86_64_MMIO_VIRTUAL_BASE 0xFFFF910000000000ULL
#define X86_64_MMIO_SLOT_COUNT 5U
#define X86_64_MMIO_SLOT_PAGES 2U
/* Covers the current drivers' register/doorbell spans, not entire BARs. */
#define X86_64_MMIO_REGISTER_BYTES 0x80000ULL
#define X86_64_MMIO_ADDRESS_LIMIT (1ULL << 52U)
#define X86_64_MMIO_FLAGS (0x083ULL | 0x018ULL | (1ULL << 63U))

enum x86_64_mmio_device { X86_64_MMIO_AHCI, X86_64_MMIO_NVME, X86_64_MMIO_XHCI,
                          X86_64_MMIO_E1000, X86_64_MMIO_HDA };
struct x86_64_mmio_slot {
    u64 physical;
    u64 virtual;
    u32 pages;
};

/* A separate supervisor-only, NX, uncached window per BAR. PCI devices may be
 * hundreds of GiB apart; never map the gap as a single physical span. */
static inline u32 x86_64_mmio_map_slot(struct x86_64_mmio_slot *slot, u64 *pd,
                                      u32 device, u64 physical)
{
    *slot = (struct x86_64_mmio_slot){0};
    if (device >= X86_64_MMIO_SLOT_COUNT || !physical ||
        physical > X86_64_MMIO_ADDRESS_LIMIT - X86_64_MMIO_REGISTER_BYTES ||
        (physical & 0xFULL)) return 0U;
    u64 aligned = physical & ~(X86_64_HUGE_PAGE_SIZE - 1ULL);
    u64 offset = physical - aligned;
    u32 pages = (u32)((offset + X86_64_MMIO_REGISTER_BYTES + X86_64_HUGE_PAGE_SIZE - 1ULL) /
                      X86_64_HUGE_PAGE_SIZE);
    u32 index = device * X86_64_MMIO_SLOT_PAGES;
    if (!pages || pages > X86_64_MMIO_SLOT_PAGES || pd[index] || pd[index + 1U]) return 0U;
    for (u32 i = 0; i < pages; ++i)
        pd[index + i] = (aligned + (u64)i * X86_64_HUGE_PAGE_SIZE) | X86_64_MMIO_FLAGS;
    slot->physical = physical;
    slot->virtual = X86_64_MMIO_VIRTUAL_BASE + (u64)index * X86_64_HUGE_PAGE_SIZE + offset;
    slot->pages = pages;
    return pages;
}

static inline u64 x86_64_mmio_slot_address(const struct x86_64_mmio_slot *slot, u64 physical)
{
    return slot->pages && physical == slot->physical ? slot->virtual : 0ULL;
}
#endif
