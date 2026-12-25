#include "gpt.h"

#define SECTOR X86_64_BLOCK_SECTOR_SIZE
#define ENTRY_SIZE 128U
#define ARRAY_SECTORS (X86_64_GPT_MAX_PARTITIONS * ENTRY_SIZE / SECTOR)
#define HEADER_SIZE 92U

struct gpt_header {
    u64 first_usable;
    u64 last_usable;
    u64 array_lba;
    u32 array_crc;
    u8 disk_guid[X86_64_GPT_GUID_SIZE];
};

static u32 le32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static u64 le64(const u8 *p)
{
    return (u64)le32(p) | ((u64)le32(p + 4U) << 32);
}

static u32 equal(const u8 *a, const u8 *b, usize size)
{
    for (usize i = 0U; i < size; ++i) {
        if (a[i] != b[i]) return 0U;
    }
    return 1U;
}

static u32 zero(const u8 *p, usize size)
{
    for (usize i = 0U; i < size; ++i) {
        if (p[i] != 0U) return 0U;
    }
    return 1U;
}

static u32 hex_digit(char c)
{
    if (c >= '0' && c <= '9') return (u32)(c - '0');
    if (c >= 'a' && c <= 'f') return (u32)(c - 'a') + 10U;
    if (c >= 'A' && c <= 'F') return (u32)(c - 'A') + 10U;
    return 16U;
}

u32 x86_64_gpt_parse_guid(const char *text, u8 *guid)
{
    static const u8 wire_order[16] = {3,2,1,0,5,4,7,6,8,9,10,11,12,13,14,15};
    u8 parsed[16];
    u32 pos = 0U;
    if (!text || !guid) return 0U;
    for (u32 i = 0; i < 16U; ++i) {
        if (i == 4U || i == 6U || i == 8U || i == 10U) {
            if (text[pos++] != '-') return 0U;
        }
        u32 high = hex_digit(text[pos++]);
        if (high > 15U) return 0U;
        u32 low = hex_digit(text[pos++]);
        if (low > 15U) return 0U;
        parsed[wire_order[i]] = (u8)((high << 4U) | low);
    }
    if (text[pos] != 0 || zero(parsed, 16U)) return 0U;
    for (u32 i = 0; i < 16U; ++i) guid[i] = parsed[i];
    return 1U;
}

static u32 crc_update(u32 crc, const u8 *data, usize length)
{
    for (usize i = 0U; i < length; ++i) {
        crc ^= data[i];
        for (u32 bit = 0U; bit < 8U; ++bit) {
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xedb88320U : 0U);
        }
    }
    return crc;
}

u32 x86_64_gpt_crc32(const void *data, usize length)
{
    return ~crc_update(0xffffffffU, (const u8 *)data, length);
}

static u32 valid_protective_mbr(const u8 *s, u64 sectors)
{
    u32 count = 0U;
    u64 size = sectors - 1U;
    if (size > 0xffffffffULL) size = 0xffffffffULL;
    if (s[510] != 0x55U || s[511] != 0xaaU) return 0U;
    for (u32 i = 0U; i < 4U; ++i) {
        const u8 *e = s + 446U + i * 16U;
        if (zero(e, 16U)) continue;
        if (e[0] != 0U || e[4] != 0xeeU || le32(e + 8U) != 1U ||
            le32(e + 12U) != size) return 0U;
        ++count;
    }
    return count == 1U;
}

static u32 parse_header(u8 *s, u64 current, u64 alternate, u64 sectors,
                        struct gpt_header *h)
{
    static const u8 signature[] = {'E','F','I',' ','P','A','R','T'};
    if (!equal(s, signature, sizeof(signature)) || le32(s+8U) != 0x00010000U ||
        le32(s+12U) != HEADER_SIZE || le32(s+20U) != 0U ||
        le64(s+24U) != current || le64(s+32U) != alternate ||
        le32(s+80U) != X86_64_GPT_MAX_PARTITIONS || le32(s+84U) != ENTRY_SIZE ||
        !zero(s+HEADER_SIZE, SECTOR-HEADER_SIZE)) return 0U;
    u32 crc = le32(s+16U);
    for (u32 i = 16U; i < 20U; ++i) s[i] = 0U;
    if (x86_64_gpt_crc32(s, HEADER_SIZE) != crc) return 0U;
    h->first_usable = le64(s+40U);
    h->last_usable = le64(s+48U);
    h->array_lba = le64(s+72U);
    h->array_crc = le32(s+88U);
    for (u32 i = 0U; i < X86_64_GPT_GUID_SIZE; ++i) h->disk_guid[i] = s[56U+i];

    if (zero(h->disk_guid, X86_64_GPT_GUID_SIZE) ||
        h->first_usable < 2U + ARRAY_SECTORS ||
        h->last_usable < h->first_usable ||
        h->last_usable >= sectors - 1U - ARRAY_SECTORS) return 0U;
    if (current == 1U) {
        if (h->array_lba < 2U || h->array_lba > h->first_usable - ARRAY_SECTORS)
            return 0U;
    } else {
        if (h->array_lba <= h->last_usable ||
            h->array_lba > current - ARRAY_SECTORS) return 0U;
    }
    return 1U;
}

u32 x86_64_gpt_read(x86_64_block_read_sector_fn read_sector, void *context,
                    u64 disk_sectors, struct x86_64_gpt_table *table)
{
    u8 primary[SECTOR], backup[SECTOR];
    struct gpt_header a, b;
    u32 crc = 0xffffffffU, count = 0U;
    if (table == 0) return 0U;
    table->valid = 0U;
    table->count = 0U;
    table->disk_sectors = 0U;
    if (read_sector == 0 || disk_sectors < 4U + 2U * ARRAY_SECTORS ||
        !read_sector(context, 0U, primary) ||
        !valid_protective_mbr(primary, disk_sectors) ||
        !read_sector(context, 1U, primary) ||
        !read_sector(context, disk_sectors-1U, backup) ||
        !parse_header(primary, 1U, disk_sectors-1U, disk_sectors, &a) ||
        !parse_header(backup, disk_sectors-1U, 1U, disk_sectors, &b) ||
        a.first_usable != b.first_usable || a.last_usable != b.last_usable ||
        a.array_crc != b.array_crc ||
        !equal(a.disk_guid, b.disk_guid, X86_64_GPT_GUID_SIZE)) return 0U;

    for (u32 sector = 0U; sector < ARRAY_SECTORS; ++sector) {
        if (!read_sector(context, a.array_lba + sector, primary) ||
            !read_sector(context, b.array_lba + sector, backup) ||
            !equal(primary, backup, SECTOR)) return 0U;
        crc = crc_update(crc, primary, SECTOR);
        for (u32 offset = 0U; offset < SECTOR; offset += ENTRY_SIZE) {
            const u8 *e = primary + offset;
            if (zero(e, X86_64_GPT_GUID_SIZE)) continue;
            u64 first = le64(e + 32U), last = le64(e + 40U);
            if (zero(e + 16U, X86_64_GPT_GUID_SIZE) || first < a.first_usable ||
                last < first || last > a.last_usable) return 0U;
            for (u32 i = 0U; i < count; ++i) {
                const struct x86_64_gpt_partition *p = &table->partitions[i];
                if ((first <= p->last_lba && last >= p->first_lba) ||
                    equal(e+16U, p->unique_guid, X86_64_GPT_GUID_SIZE)) return 0U;
            }
            struct x86_64_gpt_partition *p = &table->partitions[count++];
            for (u32 i = 0U; i < X86_64_GPT_GUID_SIZE; ++i) {
                p->type_guid[i] = e[i];
                p->unique_guid[i] = e[16U+i];
            }
            p->first_lba = first;
            p->last_lba = last;
        }
    }
    if (~crc != a.array_crc) return 0U;
    table->count = count;
    table->disk_sectors = disk_sectors;
    table->valid = 1U;
    return 1U;
}

u32 x86_64_gpt_partition_read(const struct x86_64_gpt_table *table, u32 index,
                              x86_64_block_read_sector_fn read_sector,
                              void *context, u64 relative_lba, void *buffer)
{
    if (table == 0 || table->valid != 1U || index >= table->count ||
        index >= X86_64_GPT_MAX_PARTITIONS || read_sector == 0 || buffer == 0)
        return 0U;
    const struct x86_64_gpt_partition *p = &table->partitions[index];
    if (p->first_lba > p->last_lba || p->last_lba >= table->disk_sectors ||
        relative_lba > p->last_lba - p->first_lba) return 0U;
    return read_sector(context, p->first_lba + relative_lba, buffer);
}
