#include <assert.h>
#include <stdio.h>
#include "pmm.h"
#include "user_access.h"
#include "mmio_layout.h"

static u64 tables[4][512];

static const u64 *mock_map(u64 physical, void *context)
{
    (void)context;
    if (physical < 4096ULL || physical > 16384ULL || physical % 4096ULL) {
        return NULL;
    }
    return tables[physical / 4096ULL - 1ULL];
}

static void test_user_access(void)
{
    const u64 va = X86_64_USER_CODE_BASE;
    tables[0][0] = 8192ULL | 7ULL;
    tables[1][0] = 12288ULL | 7ULL;
    tables[2][2] = 16384ULL | 7ULL;
    tables[3][0] = 20480ULL | 5ULL;
    tables[3][1] = 24576ULL | 7ULL;
    assert(x86_64_user_access_range_ok(4096, va, 4096, 0, mock_map, NULL));
    assert(!x86_64_user_access_range_ok(4096, va, 1, 1, mock_map, NULL));
    assert(x86_64_user_access_range_ok(4096, va + 4096, 4096, 1, mock_map, NULL));
    assert(x86_64_user_access_range_ok(4096, va + 4095, 2, 0, mock_map, NULL));
    assert(!x86_64_user_access_range_ok(4096, va + 4095, 2, 1, mock_map, NULL));
    assert(!x86_64_user_access_range_ok(4096, va + 8191, 2, 0, mock_map, NULL));
    assert(!x86_64_user_access_range_ok(4096, va, ~0ULL, 0, mock_map, NULL));
    assert(!x86_64_user_access_range_ok(4096, X86_64_USER_CANONICAL_LIMIT, 1, 0, mock_map, NULL));
    assert(!x86_64_user_access_range_ok(4096, va - 1, 1, 0, mock_map, NULL));
    assert(x86_64_user_access_range_ok(4096, 0, 0, 1, mock_map, NULL));
    tables[2][2] = 16384ULL | 3ULL;
    assert(!x86_64_user_access_range_ok(4096, va, 1, 0, mock_map, NULL));
    tables[2][2] = 16384ULL | 5ULL;
    assert(!x86_64_user_access_range_ok(4096, va + 4096, 1, 1, mock_map, NULL));
    tables[2][2] = 16384ULL | 7ULL | 128ULL;
    assert(!x86_64_user_access_range_ok(4096, va, 1, 0, mock_map, NULL));
    tables[2][2] = 32768ULL | 7ULL;
    assert(!x86_64_user_access_range_ok(4096, va, 1, 0, mock_map, NULL));
}

static void test_pmm(void)
{
    struct x86_64_boot_summary info = {0};
    struct x86_64_memory_layout layout = {.kernel_end = 0x200000ULL};
    info.boot_info_addr = 0x200800U;
    info.total_size = 4096U;
    info.memory_region_count = 5U;
    info.memory_regions[0] = (struct x86_64_memory_region){0x200000, 0x4000, 1};
    info.memory_regions[1] = (struct x86_64_memory_region){0x203800, 1, 2};
    info.memory_regions[2] = (struct x86_64_memory_region){0x400000, 0x201000, 1};
    info.memory_regions[3] = (struct x86_64_memory_region){0x3FFFF000, 0x100000000ULL, 1};
    info.memory_regions[4] = info.memory_regions[0]; /* overlapping entries */
    x86_64_pmm_init(&info, &layout);
    assert(x86_64_pmm_get_state()->tracked_pages == 3);
    assert(x86_64_pmm_get_state()->dropped_pages > 0);
    assert(!x86_64_pmm_free_page(0x200000));
    assert(!x86_64_pmm_free_page(0x203000));
    assert(!x86_64_pmm_free_page(0x400000));
    assert(!x86_64_pmm_free_page(0x80000000));
    assert(!x86_64_pmm_free_page(0x800000));
    assert(x86_64_pmm_alloc_page() == 0x3FFFF000);
    assert(x86_64_pmm_alloc_page() == 0x600000);
    assert(x86_64_pmm_alloc_page() == 0x202000);
    assert(!x86_64_pmm_alloc_page());
    assert(x86_64_pmm_free_page(0x600000));
    assert(!x86_64_pmm_free_page(0x600000));
    assert(x86_64_pmm_get_state()->duplicate_free_rejects == 1);
    assert(x86_64_pmm_alloc_page() == 0x600000);
    assert(!x86_64_pmm_alloc_page());
}

static void test_framebuffer_reservation(void)
{
    struct x86_64_boot_summary info = {0};
    struct x86_64_memory_layout layout = {.kernel_end = 0x200000ULL};
    info.memory_region_count = 1U;
    info.memory_regions[0] = (struct x86_64_memory_region){0x200000, 0x4000, 1};
    info.framebuffer_rgb_format_ok = 1;
    info.framebuffer_type = X86_64_FRAMEBUFFER_TYPE_RGB;
    info.framebuffer_addr = 0x200800;
    info.framebuffer_width = 32; info.framebuffer_height = 32;
    info.framebuffer_bpp = 32; info.framebuffer_pitch = 128;
    info.framebuffer_red_field_position = 16; info.framebuffer_red_mask_size = 8;
    info.framebuffer_green_field_position = 8; info.framebuffer_green_mask_size = 8;
    info.framebuffer_blue_mask_size = 8;
    x86_64_pmm_init(&info, &layout);
    assert(x86_64_pmm_get_state()->tracked_pages == 2);
    assert(!x86_64_pmm_free_page(0x200000));
    assert(!x86_64_pmm_free_page(0x201000));
    assert(x86_64_pmm_alloc_page() == 0x203000);
    assert(x86_64_pmm_alloc_page() == 0x202000);
    assert(!x86_64_pmm_alloc_page());
}

static void test_sparse_mmio(void)
{
    u64 pd[512] = {0};
    struct x86_64_mmio_slot slots[X86_64_MMIO_SLOT_COUNT] = {0};
    assert(x86_64_mmio_map_slot(&slots[X86_64_MMIO_AHCI], pd, X86_64_MMIO_AHCI, 0x81080000ULL));
    assert(x86_64_mmio_map_slot(&slots[X86_64_MMIO_XHCI], pd, X86_64_MMIO_XHCI, 0xC000004000ULL));
    assert(x86_64_mmio_map_slot(&slots[X86_64_MMIO_NVME], pd, X86_64_MMIO_NVME, 0xC0001FF000ULL) == 2);
    assert(x86_64_mmio_slot_address(&slots[X86_64_MMIO_XHCI], 0xC000004000ULL) == X86_64_MMIO_VIRTUAL_BASE + 4ULL * X86_64_HUGE_PAGE_SIZE + 0x4000);
    assert(!x86_64_mmio_slot_address(&slots[X86_64_MMIO_XHCI], 0x81080000ULL));
    assert(pd[4] == (0xC000000000ULL | X86_64_MMIO_FLAGS));
    assert(pd[2] == (0xC000000000ULL | X86_64_MMIO_FLAGS));
    assert(pd[3] == (0xC000200000ULL | X86_64_MMIO_FLAGS));
    assert(!(pd[4] & 4ULL));
    assert(!pd[5] && !pd[6] && !pd[511]);
    assert(!x86_64_mmio_map_slot(&slots[X86_64_MMIO_HDA], pd, X86_64_MMIO_HDA, 0));
    assert(!x86_64_mmio_map_slot(&slots[X86_64_MMIO_HDA], pd, X86_64_MMIO_HDA, ~0ULL));
    assert(!x86_64_mmio_map_slot(&slots[X86_64_MMIO_HDA], pd, X86_64_MMIO_SLOT_COUNT, 0x81080000));
    assert(!pd[8]);
}

int main(void)
{
    test_sparse_mmio();
    test_user_access();
    test_pmm();
    test_framebuffer_reservation();
    puts("Memory safety host regression passed");
    return 0;
}
