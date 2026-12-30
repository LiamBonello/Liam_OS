#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "storage_geometry.h"

static void put16(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8U); }
static void put64(u8 *p, u64 v)
{
    for (u32 i = 0; i < 8U; ++i) p[i] = (u8)(v >> (8U*i));
}

int main(void)
{
    u8 ata[512] = {0};
    put16(ata+49U*2U, 0x0200U);
    put16(ata+83U*2U, 0x4400U);
    put16(ata+106U*2U, 0x6003U); /* 512e is still a 512-byte logical device. */
    put64(ata+100U*2U, 0x123456789ULL);
    assert(x86_64_ata_identify_sectors(ata, sizeof(ata)) == 0x123456789ULL);
    assert(!x86_64_ata_flush_ext_supported(ata,sizeof(ata)));
    put16(ata+83U*2U,0x6400U);
    assert(x86_64_ata_flush_ext_supported(ata,sizeof(ata)));
    put16(ata+83U*2U,0xe400U);
    assert(!x86_64_ata_flush_ext_supported(ata,sizeof(ata)));
    put16(ata+83U*2U,0x4400U);
    put16(ata+106U*2U, 0x5000U);
    assert(!x86_64_ata_identify_sectors(ata, sizeof(ata))); /* 4Kn */
    put16(ata+106U*2U, 0x4000U);
    put64(ata+100U*2U, 1ULL<<49U);
    assert(!x86_64_ata_identify_sectors(ata, sizeof(ata)));
    put64(ata+100U*2U, 100U);
    ata[510] = 0xa5U;
    assert(!x86_64_ata_identify_sectors(ata, sizeof(ata)));
    u32 sum = 0U;
    for (u32 i=0; i<511U; ++i) sum += ata[i];
    ata[511] = (u8)(0U-sum);
    assert(x86_64_ata_identify_sectors(ata, sizeof(ata)) == 100U);
    assert(!x86_64_ata_identify_sectors(NULL, 512U));
    assert(!x86_64_ata_identify_sectors(ata, 511U));

    u8 nvme[4096] = {0};
    put64(nvme, 1234567U);
    put64(nvme+8U, 1234567U);
    nvme[130] = 9U;
    assert(x86_64_nvme_identify_sectors(nvme, sizeof(nvme)) == 1234567U);
    nvme[130] = 12U;
    assert(!x86_64_nvme_identify_sectors(nvme, sizeof(nvme)));
    nvme[130] = 9U; nvme[128] = 8U;
    assert(!x86_64_nvme_identify_sectors(nvme, sizeof(nvme)));
    nvme[128] = 0U; nvme[26] = 1U;
    assert(!x86_64_nvme_identify_sectors(nvme, sizeof(nvme)));
    nvme[26] = 0U; nvme[29] = 1U;
    assert(!x86_64_nvme_identify_sectors(nvme, sizeof(nvme)));
    nvme[29] = 0U; put64(nvme+8U, 1234568U);
    assert(!x86_64_nvme_identify_sectors(nvme, sizeof(nvme)));
    assert(!x86_64_nvme_identify_sectors(nvme, 512U));
    puts("PASS: disk capacity, sector geometry, ATA checksum and NVMe metadata validation");
    return 0;
}
