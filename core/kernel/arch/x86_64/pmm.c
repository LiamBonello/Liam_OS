#include "pmm.h"
#include "userland.h"

/* Every allocator client must be able to access its page through the current
 * identity window. The user-code aperture replaces one identity huge page.
 * Separate eligibility and free bitmaps make frees of holes/reservations fail. */
#define BITMAP_WORDS (X86_64_PMM_MAX_TRACKED_PAGES / 64ULL)
static u64 eligible[BITMAP_WORDS];
static u64 available[BITMAP_WORDS];
static u64 highest_free_word;
static struct x86_64_pmm_state pmm_state;

static u64 bit_for(u64 index)
{
    return 1ULL << (index % 64ULL);
}

static u32 overlaps(u64 start, u64 end, u64 other_start, u64 other_end)
{
    return other_start < other_end && start < other_end && other_start < end;
}

static u32 reserved_page(u64 page, const struct x86_64_boot_summary *boot_info, u64 fb_start, u64 fb_end)
{
    const u64 end = page + X86_64_PAGE_SIZE;
    const u64 boot_start = boot_info->boot_info_addr;
    if (overlaps(page, end, fb_start, fb_end) ||
        overlaps(page, end, boot_start, boot_start + boot_info->total_size) ||
        overlaps(page, end, X86_64_USER_CODE_BASE,
                 X86_64_USER_CODE_BASE + X86_64_HUGE_PAGE_SIZE)) {
        return 1U;
    }
    for (u32 i = 0U; i < boot_info->memory_region_count && i < X86_64_MEMORY_REGION_MAX; ++i) {
        const struct x86_64_memory_region *region = &boot_info->memory_regions[i];
        if (region->type == X86_64_MEMORY_REGION_AVAILABLE) {
            continue;
        }
        u64 region_end = region->base + region->length;
        if (region_end < region->base) {
            region_end = ~0ULL;
        }
        if (overlaps(page, end, region->base, region_end)) {
            return 1U;
        }
    }
    return 0U;
}

static void add_dropped(u64 count)
{
    u32 remaining = ~0U - pmm_state.dropped_pages;
    pmm_state.dropped_pages += count > remaining ? remaining : (u32)count;
}

void x86_64_pmm_init(const struct x86_64_boot_summary *boot_info,
                    const struct x86_64_memory_layout *layout)
{
    /* Avoid a compiler-generated libc memset in this freestanding kernel. */
    volatile u8 *state_bytes = (volatile u8 *)&pmm_state;
    for (usize i = 0; i < sizeof(pmm_state); ++i) {
        state_bytes[i] = 0U;
    }
    highest_free_word = 0ULL;
    for (u64 i = 0; i < BITMAP_WORDS; ++i) {
        eligible[i] = available[i] = 0ULL;
    }
    u64 reserved_below = layout->kernel_end;
    if (reserved_below < X86_64_KERNEL_LOAD_BASE) {
        reserved_below = X86_64_KERNEL_LOAD_BASE;
    }
    const u64 limit = X86_64_BOOTSTRAP_IDENTITY_MAP_BYTES;
    u64 fb_start = 0ULL, fb_end = 0ULL;
    if (boot_info->framebuffer_rgb_format_ok && x86_64_framebuffer_geometry_valid(boot_info)) {
        fb_start = boot_info->framebuffer_addr;
        fb_end = fb_start + (u64)boot_info->framebuffer_pitch * boot_info->framebuffer_height;
    }
    for (u32 i = 0U; i < boot_info->memory_region_count && i < X86_64_MEMORY_REGION_MAX; ++i) {
        const struct x86_64_memory_region *region = &boot_info->memory_regions[i];
        if (region->type != X86_64_MEMORY_REGION_AVAILABLE) {
            continue;
        }
        u64 end = region->base + region->length;
        u64 start = region->base > reserved_below ? region->base : reserved_below;
        if (end < region->base || end <= start) {
            continue;
        }
        if (end > limit) {
            const u64 clipped_start = start > limit ? start : limit;
            add_dropped((end - clipped_start) / X86_64_PAGE_SIZE);
            end = limit;
        }
        if (start >= end) {
            continue;
        }
        start = (start + X86_64_PAGE_SIZE - 1ULL) & ~(X86_64_PAGE_SIZE - 1ULL);
        for (u64 page = start; page < end && end - page >= X86_64_PAGE_SIZE;
             page += X86_64_PAGE_SIZE) {
            u64 index = page / X86_64_PAGE_SIZE;
            u64 word = index / 64ULL;
            u64 bit = bit_for(index);
            if ((eligible[word] & bit) || reserved_page(page, boot_info, fb_start, fb_end)) {
                continue;
            }
            eligible[word] |= bit;
            available[word] |= bit;
            ++pmm_state.tracked_pages;
            if (pmm_state.lowest_page == 0ULL || page < pmm_state.lowest_page) {
                pmm_state.lowest_page = page;
            }
            if (page > pmm_state.highest_page) {
                pmm_state.highest_page = page;
                highest_free_word = word;
            }
        }
    }
    pmm_state.free_pages = pmm_state.tracked_pages;
    pmm_state.initialized = 1U;
}

u64 x86_64_pmm_alloc_page(void)
{
    if (!pmm_state.initialized || !pmm_state.free_pages) {
        return X86_64_PMM_INVALID_PAGE;
    }
    while (!available[highest_free_word] && highest_free_word > 0ULL) {
        --highest_free_word;
    }
    u64 word = available[highest_free_word];
    if (!word) {
        return X86_64_PMM_INVALID_PAGE;
    }
    u64 bit_index = 63ULL - (u64)__builtin_clzll(word);
    available[highest_free_word] &= ~(1ULL << bit_index);
    --pmm_state.free_pages;
    return (highest_free_word * 64ULL + bit_index) * X86_64_PAGE_SIZE;
}

u32 x86_64_pmm_free_page(u64 page)
{
    if (!pmm_state.initialized || !page ||
        page >= X86_64_BOOTSTRAP_IDENTITY_MAP_BYTES ||
        (page & (X86_64_PAGE_SIZE - 1ULL))) {
        return 0U;
    }
    u64 index = page / X86_64_PAGE_SIZE;
    u64 word = index / 64ULL;
    u64 bit = bit_for(index);
    if (!(eligible[word] & bit)) {
        return 0U;
    }
    if (available[word] & bit) {
        ++pmm_state.duplicate_free_rejects;
        return 0U;
    }
    available[word] |= bit;
    if (word > highest_free_word) {
        highest_free_word = word;
    }
    ++pmm_state.free_pages;
    return 1U;
}

const struct x86_64_pmm_state *x86_64_pmm_get_state(void)
{
    return &pmm_state;
}
