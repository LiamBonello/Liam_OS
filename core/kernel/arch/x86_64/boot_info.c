#include "boot_info.h"

#define MULTIBOOT2_BOOTLOADER_MAGIC 0x36D76289U
#define MULTIBOOT2_TAG_TYPE_END 0U
#define MULTIBOOT2_TAG_TYPE_CMDLINE 1U
#define MULTIBOOT2_TAG_TYPE_BOOT_LOADER_NAME 2U
#define MULTIBOOT2_TAG_TYPE_BASIC_MEMINFO 4U
#define MULTIBOOT2_TAG_TYPE_MMAP 6U
#define MULTIBOOT2_TAG_TYPE_FRAMEBUFFER 8U

#define X86_64_EXCEPTION_TEST_FLAG "liam.x86_64.exception_test=ud2"
#define X86_64_IRQ_TEST_FLAG "liam.x86_64.irq_test=32"
#define X86_64_INTERACTIVE_SHELL_FLAG "liam.x86_64.shell=interactive"
#define X86_64_STORAGE_SMOKE_FLAG "liam.x86_64.storage=disposable-smoke"

u32 x86_64_exception_self_test_requested = 0U;
u32 x86_64_irq_self_test_requested = 0U;
u32 x86_64_shell_interactive_requested = 0U;

struct multiboot2_info_header {
    u32 total_size;
    u32 reserved;
};

struct multiboot2_tag {
    u32 type;
    u32 size;
};

struct multiboot2_basic_meminfo_tag {
    u32 type;
    u32 size;
    u32 mem_lower;
    u32 mem_upper;
};

struct multiboot2_mmap_tag {
    u32 type;
    u32 size;
    u32 entry_size;
    u32 entry_version;
};

struct multiboot2_mmap_entry {
    u64 base_addr;
    u64 length;
    u32 type;
    u32 reserved;
};

struct multiboot2_framebuffer_tag {
    u32 type;
    u32 size;
    u64 framebuffer_addr;
    u32 framebuffer_pitch;
    u32 framebuffer_width;
    u32 framebuffer_height;
    u8 framebuffer_bpp;
    u8 framebuffer_type;
    u16 reserved;
};

static u32 align8(u32 value)
{
    return (value + 7U) & ~7U;
}

static void zero_summary(struct x86_64_boot_summary *summary)
{
    u8 *bytes = (u8 *)summary;
    for (usize i = 0; i < sizeof(*summary); ++i) {
        bytes[i] = 0U;
    }
}

static void copy_bounded_string(char *destination, u32 destination_size, const char *source, u32 source_size)
{
    u32 i = 0;
    for (; i + 1U < destination_size && i < source_size && source[i] != '\0'; ++i) {
        destination[i] = source[i];
    }
    destination[i] = '\0';
}

static u32 bounded_string_contains(const char *haystack, u32 haystack_size, const char *needle)
{
    for (u32 i = 0; i < haystack_size && haystack[i] != '\0'; ++i) {
        u32 matched = 1U;

        for (u32 j = 0; needle[j] != '\0'; ++j) {
            if (i + j >= haystack_size || haystack[i + j] == '\0' || haystack[i + j] != needle[j]) {
                matched = 0U;
                break;
            }
        }

        if (matched != 0U) {
            return 1U;
        }
    }

    return 0U;
}

/* Destructive diagnostics require an exact, complete command-line token. */
static u32 storage_smoke_token_present(const char *line, u32 size)
{
    const char flag[] = X86_64_STORAGE_SMOKE_FLAG;
    const u32 length = sizeof(flag) - 1U;
    if (size == 0U || size > X86_64_BOOT_COMMAND_LINE_MAX || line[size - 1U] != '\0') {
        return 0U;
    }

    for (u32 i = 0U; i < size && line[i] != '\0'; ++i) {
        if (i != 0U && line[i - 1U] != ' ' && line[i - 1U] != '\t') {
            continue;
        }
        if (length >= size - i) {
            break;
        }
        u32 j = 0U;
        while (j < length && line[i + j] == flag[j]) {
            ++j;
        }
        if (j == length && (line[i + j] == '\0' ||
                            line[i + j] == ' ' || line[i + j] == '\t')) {
            return 1U;
        }
    }
    return 0U;
}

static void retain_memory_region(const struct multiboot2_mmap_entry *mmap_entry, struct x86_64_boot_summary *summary)
{
    if (summary->memory_region_count >= X86_64_MEMORY_REGION_MAX) {
        return;
    }

    struct x86_64_memory_region *region = &summary->memory_regions[summary->memory_region_count++];
    region->base = mmap_entry->base_addr;
    region->length = mmap_entry->length;
    region->type = mmap_entry->type;
}

static void parse_mmap_tag(const struct multiboot2_mmap_tag *tag, struct x86_64_boot_summary *summary)
{
    if (tag->entry_size < sizeof(struct multiboot2_mmap_entry) || tag->size < sizeof(*tag)) {
        return;
    }

    const u8 *entry = (const u8 *)(tag + 1);
    const u8 *end = ((const u8 *)tag) + tag->size;

    summary->mmap_found = 1U;

    while (entry + tag->entry_size <= end) {
        const struct multiboot2_mmap_entry *mmap_entry = (const struct multiboot2_mmap_entry *)entry;

        ++summary->mmap_entry_count;
        retain_memory_region(mmap_entry, summary);

        if (mmap_entry->type == X86_64_MEMORY_REGION_AVAILABLE) {
            summary->usable_memory_bytes += mmap_entry->length;
        }

        entry += tag->entry_size;
    }
}

static void parse_framebuffer_tag(const struct multiboot2_framebuffer_tag *tag,
                                  struct x86_64_boot_summary *summary)
{
    if (tag->size < sizeof(*tag)) {
        return;
    }

    summary->framebuffer_found = 1U;
    summary->framebuffer_addr = tag->framebuffer_addr;
    summary->framebuffer_pitch = tag->framebuffer_pitch;
    summary->framebuffer_width = tag->framebuffer_width;
    summary->framebuffer_height = tag->framebuffer_height;
    summary->framebuffer_bpp = tag->framebuffer_bpp;
    summary->framebuffer_type = tag->framebuffer_type;
    summary->framebuffer_rgb_format_ok = 0U;

    if (tag->framebuffer_type == X86_64_FRAMEBUFFER_TYPE_RGB &&
        tag->size >= sizeof(*tag) + 6U) {
        const u8 *color_info = ((const u8 *)tag) + sizeof(*tag);
        summary->framebuffer_red_field_position = color_info[0];
        summary->framebuffer_red_mask_size = color_info[1];
        summary->framebuffer_green_field_position = color_info[2];
        summary->framebuffer_green_mask_size = color_info[3];
        summary->framebuffer_blue_field_position = color_info[4];
        summary->framebuffer_blue_mask_size = color_info[5];
        summary->framebuffer_rgb_format_ok =
            ((summary->framebuffer_addr != 0ULL) &&
             (summary->framebuffer_width != 0U) &&
             (summary->framebuffer_height != 0U) &&
             (summary->framebuffer_pitch != 0U) &&
             (summary->framebuffer_bpp >= 24U) &&
             (summary->framebuffer_red_mask_size != 0U) &&
             (summary->framebuffer_green_mask_size != 0U) &&
             (summary->framebuffer_blue_mask_size != 0U)) ? 1U : 0U;
    }
}

void x86_64_boot_info_parse(u32 magic, u32 boot_info_addr, struct x86_64_boot_summary *summary)
{
    x86_64_exception_self_test_requested = 0U;
    x86_64_irq_self_test_requested = 0U;
    x86_64_shell_interactive_requested = 0U;
    zero_summary(summary);
    summary->magic = magic;
    summary->boot_info_addr = boot_info_addr;

    if (magic != MULTIBOOT2_BOOTLOADER_MAGIC || boot_info_addr == 0U) {
        return;
    }

    summary->multiboot2_valid = 1U;

    const struct multiboot2_info_header *header = (const struct multiboot2_info_header *)(u64)boot_info_addr;
    summary->total_size = header->total_size;

    if (header->total_size < sizeof(*header)) {
        summary->multiboot2_valid = 0U;
        return;
    }

    u32 offset = sizeof(*header);
    u32 end_tag_seen = 0U;

    while (offset + sizeof(struct multiboot2_tag) <= header->total_size) {
        const struct multiboot2_tag *tag = (const struct multiboot2_tag *)(u64)(boot_info_addr + offset);

        if (tag->type == MULTIBOOT2_TAG_TYPE_END) {
            end_tag_seen = (tag->size == sizeof(*tag)) ? 1U : 0U;
            break;
        }

        if (tag->size < sizeof(*tag)) {
            summary->multiboot2_valid = 0U;
            break;
        }

        if (tag->size > header->total_size - offset || tag->size > 0xFFFFFFF8U) {
            summary->multiboot2_valid = 0U;
            break;
        }

        if (tag->type == MULTIBOOT2_TAG_TYPE_CMDLINE) {
            const char *command_line = (const char *)(tag + 1);
            const u32 command_line_size = tag->size - sizeof(*tag);
            summary->storage_smoke_requested = storage_smoke_token_present(command_line, command_line_size);
            summary->command_line_found = 1U;
            copy_bounded_string(summary->command_line, X86_64_BOOT_COMMAND_LINE_MAX,
                                command_line, command_line_size);
            summary->exception_test_requested = bounded_string_contains(
                summary->command_line, X86_64_BOOT_COMMAND_LINE_MAX, X86_64_EXCEPTION_TEST_FLAG);
            summary->irq_test_requested = bounded_string_contains(
                summary->command_line, X86_64_BOOT_COMMAND_LINE_MAX, X86_64_IRQ_TEST_FLAG);
            summary->shell_interactive_requested = bounded_string_contains(
                summary->command_line, X86_64_BOOT_COMMAND_LINE_MAX, X86_64_INTERACTIVE_SHELL_FLAG);
            x86_64_exception_self_test_requested = summary->exception_test_requested;
            x86_64_irq_self_test_requested = summary->irq_test_requested;
            x86_64_shell_interactive_requested = summary->shell_interactive_requested;
        } else if (tag->type == MULTIBOOT2_TAG_TYPE_BOOT_LOADER_NAME) {
            const char *name = (const char *)(tag + 1);
            summary->bootloader_name_found = 1U;
            copy_bounded_string(summary->bootloader_name, X86_64_BOOTLOADER_NAME_MAX,
                                name, tag->size - sizeof(*tag));
        } else if (tag->type == MULTIBOOT2_TAG_TYPE_BASIC_MEMINFO) {
            const struct multiboot2_basic_meminfo_tag *meminfo = (const struct multiboot2_basic_meminfo_tag *)tag;
            if (meminfo->size >= sizeof(*meminfo)) {
                summary->basic_meminfo_found = 1U;
                summary->mem_lower_kib = meminfo->mem_lower;
                summary->mem_upper_kib = meminfo->mem_upper;
            }
        } else if (tag->type == MULTIBOOT2_TAG_TYPE_MMAP) {
            parse_mmap_tag((const struct multiboot2_mmap_tag *)tag, summary);
        } else if (tag->type == MULTIBOOT2_TAG_TYPE_FRAMEBUFFER) {
            parse_framebuffer_tag((const struct multiboot2_framebuffer_tag *)tag, summary);
        }

        offset += align8(tag->size);
    }

    if (end_tag_seen == 0U) {
        summary->storage_smoke_requested = 0U;
    }
    if (summary->multiboot2_valid == 0U) {
        summary->exception_test_requested = 0U;
        summary->irq_test_requested = 0U;
        summary->shell_interactive_requested = 0U;
        summary->storage_smoke_requested = 0U;
        x86_64_exception_self_test_requested = 0U;
        x86_64_irq_self_test_requested = 0U;
        x86_64_shell_interactive_requested = 0U;
    }
}
