#ifndef LIAM_OS_X86_64_USER_ACCESS_H
#define LIAM_OS_X86_64_USER_ACCESS_H

#include "userland.h"
#include "paging_plan.h"

#define X86_64_USER_PTE_ADDRESS 0x000FFFFFFFFFF000ULL
#define X86_64_USER_PTE_PRESENT 1ULL
#define X86_64_USER_PTE_WRITE 2ULL
#define X86_64_USER_PTE_USER 4ULL
#define X86_64_USER_PTE_HUGE 128ULL

typedef const u64 *(*x86_64_user_table_map_fn)(u64 physical, void *context);

/* Check effective permissions at every level, including both endpoints of
 * every touched page. User mappings currently use only 4 KiB pages. */
static inline u32 x86_64_user_access_range_ok(u64 cr3, u64 address, u64 size, u32 write,
                                             x86_64_user_table_map_fn map, void *context)
{
    if (!size) {
        return 1U;
    }
    if (address < X86_64_USER_CODE_BASE || address >= X86_64_USER_CANONICAL_LIMIT ||
        size > X86_64_USER_CANONICAL_LIMIT - address) {
        return 0U;
    }
    u64 last = (address + size - 1ULL) & ~(X86_64_PAGE_SIZE - 1ULL);
    u64 page = address & ~(X86_64_PAGE_SIZE - 1ULL);
    u64 required = X86_64_USER_PTE_PRESENT | X86_64_USER_PTE_USER;
    if (write) {
        required |= X86_64_USER_PTE_WRITE;
    }
    for (;;) {
        u64 physical = cr3 & X86_64_USER_PTE_ADDRESS;
        for (u32 shift = 39U;; shift -= 9U) {
            const u64 *table = map(physical, context);
            if (!table) {
                return 0U;
            }
            u64 entry = table[(page >> shift) & 511ULL];
            if ((entry & required) != required ||
                (shift != 12U && (entry & X86_64_USER_PTE_HUGE))) {
                return 0U;
            }
            if (shift == 12U) {
                break;
            }
            physical = entry & X86_64_USER_PTE_ADDRESS;
        }
        if (page == last) {
            return 1U;
        }
        page += X86_64_PAGE_SIZE;
    }
}

static inline const u64 *x86_64_user_map_table(u64 physical, void *context)
{
    (void)context;
    if (!physical || physical >= X86_64_BOOTSTRAP_IDENTITY_MAP_BYTES ||
        (physical & (X86_64_PAGE_SIZE - 1ULL))) {
        return (const u64 *)0;
    }
    return (const u64 *)(X86_64_DIRECT_MAP_BASE + physical);
}

static inline u32 x86_64_user_access_current(u64 address, u64 size, u32 write)
{
    u64 cr3;
    __asm__ volatile ("movq %%cr3, %0" : "=r"(cr3));
    return x86_64_user_access_range_ok(cr3, address, size, write, x86_64_user_map_table, (void *)0);
}

#endif
