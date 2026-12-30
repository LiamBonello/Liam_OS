#include "storage_geometry.h"

static u32 le16(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8U);
}

static u64 le64(const u8 *p)
{
    u64 v = 0U;
    for (u32 i = 0U; i < 8U; ++i) v |= (u64)p[i] << (8U*i);
    return v;
}

u64 x86_64_ata_identify_sectors(const u8 *identify, usize size)
{
    if (identify == 0 || size != 512U) return 0U;
    /* Optional integrity word, ATA's checksum signature is low byte A5. */
    if (identify[510] == 0xa5U) {
        u32 sum = 0U;
        for (u32 i = 0; i < 512U; ++i) sum += identify[i];
        if ((sum & 0xffU) != 0U) return 0U;
    }
    u32 feature = le16(identify + 83U*2U);
    u32 geometry = le16(identify + 106U*2U);
    if ((le16(identify + 49U*2U) & 0x200U) == 0U ||
        (feature & 0xc400U) != 0x4400U) return 0U;
    if ((geometry & 0xc000U) == 0x4000U && (geometry & 0x1000U) != 0U) {
        /* Larger logical sectors aren't supported by the 512-byte DMA buffer. */
        return 0U;
    }
    u64 sectors = le64(identify + 100U*2U);
    return sectors <= (1ULL << 48U) ? sectors : 0U;
}

u32 x86_64_ata_flush_ext_supported(const u8 *identify, usize size)
{
    /* IDENTIFY word 83: support bit 13, validity bits 15:14. */
    return x86_64_ata_identify_sectors(identify,size) != 0U &&
           (le16(identify+83U*2U)&0xe000U)==0x6000U;
}

u64 x86_64_nvme_identify_sectors(const u8 *identify, usize size)
{
    if (identify == 0 || size != 4096U) return 0U;
    /* This driver supports the legacy 16 formats, no extended LBA or PI. */
    u32 flbas = identify[26];
    u32 format = flbas & 0x0fU;
    if ((flbas & 0xf0U) != 0U || format > identify[25] ||
        (identify[29] & 0x07U) != 0U) return 0U;
    const u8 *lbaf = identify + 128U + format*4U;
    if (le16(lbaf) != 0U || lbaf[2] != 9U) return 0U;
    u64 sectors = le64(identify);
    u64 capacity = le64(identify+8U);
    if (capacity == 0U || capacity > sectors) return 0U;
    return sectors;
}
