#ifndef LIAM_OS_X86_64_BOOT_INFO_H
#define LIAM_OS_X86_64_BOOT_INFO_H

#include "types.h"

#define X86_64_BOOTLOADER_NAME_MAX 64U
#define X86_64_BOOT_COMMAND_LINE_MAX 128U
#define X86_64_MEMORY_REGION_MAX 32U
#define X86_64_MEMORY_REGION_AVAILABLE 1U
#define X86_64_FRAMEBUFFER_TYPE_INDEXED 0U
#define X86_64_FRAMEBUFFER_TYPE_RGB 1U
#define X86_64_FRAMEBUFFER_TYPE_EGA_TEXT 2U

extern u32 x86_64_exception_self_test_requested;
extern u32 x86_64_irq_self_test_requested;
extern u32 x86_64_shell_interactive_requested;

struct x86_64_memory_region {
    u64 base;
    u64 length;
    u32 type;
};

struct x86_64_boot_summary {
    u32 magic;
    u32 boot_info_addr;
    u32 multiboot2_valid;
    u32 total_size;
    u32 command_line_found;
    char command_line[X86_64_BOOT_COMMAND_LINE_MAX];
    u32 exception_test_requested;
    u32 irq_test_requested;
    u32 shell_interactive_requested;
    u32 storage_smoke_requested;
    u32 installed_root_requested;
    u8 installed_root_guid[16];
    u32 bootloader_name_found;
    char bootloader_name[X86_64_BOOTLOADER_NAME_MAX];
    u32 basic_meminfo_found;
    u32 mem_lower_kib;
    u32 mem_upper_kib;
    u32 mmap_found;
    u32 mmap_entry_count;
    u32 memory_region_count;
    u64 usable_memory_bytes;
    u32 framebuffer_found;
    u32 framebuffer_rgb_format_ok;
    u64 framebuffer_addr;
    u32 framebuffer_pitch;
    u32 framebuffer_width;
    u32 framebuffer_height;
    u8 framebuffer_bpp;
    u8 framebuffer_type;
    u8 framebuffer_red_field_position;
    u8 framebuffer_red_mask_size;
    u8 framebuffer_green_field_position;
    u8 framebuffer_green_mask_size;
    u8 framebuffer_blue_field_position;
    u8 framebuffer_blue_mask_size;
    struct x86_64_memory_region memory_regions[X86_64_MEMORY_REGION_MAX];
};

/* Validate real-world GOP geometries before mapping or touching video memory.
   Bounds also keep rendering and huge-page calculations predictable. */
static inline u32 x86_64_framebuffer_geometry_valid(const struct x86_64_boot_summary *s)
{
    if (!s || s->framebuffer_type != X86_64_FRAMEBUFFER_TYPE_RGB ||
        s->framebuffer_addr < 0x100000ULL || s->framebuffer_addr >= (1ULL << 52U) ||
        (s->framebuffer_bpp != 24U && s->framebuffer_bpp != 32U) ||
        !s->framebuffer_width || s->framebuffer_width > 8192U ||
        !s->framebuffer_height || s->framebuffer_height > 8192U ||
        s->framebuffer_pitch > 65536U ||
        (u64)s->framebuffer_pitch < (u64)s->framebuffer_width * (s->framebuffer_bpp / 8U)) return 0U;
    u64 bytes = (u64)s->framebuffer_pitch * s->framebuffer_height;
    if (bytes > 128ULL * 1024ULL * 1024ULL || bytes > (1ULL << 52U) - s->framebuffer_addr) return 0U;
    const u8 positions[3] = {s->framebuffer_red_field_position, s->framebuffer_green_field_position, s->framebuffer_blue_field_position};
    const u8 widths[3] = {s->framebuffer_red_mask_size, s->framebuffer_green_mask_size, s->framebuffer_blue_mask_size};
    u64 used = 0ULL;
    for (u32 i = 0; i < 3U; ++i) {
        if (!widths[i] || widths[i] > 16U || positions[i] >= s->framebuffer_bpp ||
            (u32)positions[i] + widths[i] > s->framebuffer_bpp) return 0U;
        u64 mask = ((1ULL << widths[i]) - 1ULL) << positions[i];
        if (used & mask) return 0U;
        used |= mask;
    }
    return 1U;
}

void x86_64_boot_info_parse(u32 magic, u32 boot_info_addr, struct x86_64_boot_summary *summary);

#endif
