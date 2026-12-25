#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include "gpt.h"

static struct x86_64_gpt_table table;

static u32 read_image(void *context, u64 lba, void *buffer)
{
    int fd = *(int *)context;
    return lba <= 0x7fffffffffffffffULL / X86_64_BLOCK_SECTOR_SIZE &&
           pread(fd, buffer, X86_64_BLOCK_SECTOR_SIZE,
                 (off_t)(lba * X86_64_BLOCK_SECTOR_SIZE)) == X86_64_BLOCK_SECTOR_SIZE;
}

int main(int argc, char **argv)
{
    static const u8 esp_guid[] = {0x28,0x73,0x2a,0xc1,0x1f,0xf8,0xd2,0x11,
                                 0xba,0x4b,0x00,0xa0,0xc9,0x3e,0xc9,0x3b};
    struct stat st;
    u8 sector[X86_64_BLOCK_SECTOR_SIZE];
    if (argc != 2) return 2;
    int fd = open(argv[1], O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) { perror("open image"); return 1; }
    int valid = fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0 &&
        st.st_size % X86_64_BLOCK_SECTOR_SIZE == 0 &&
        x86_64_gpt_read(read_image, &fd, (u64)st.st_size / X86_64_BLOCK_SECTOR_SIZE, &table) &&
        table.count == 1U && !memcmp(table.partitions[0].type_guid, esp_guid, sizeof(esp_guid)) &&
        table.partitions[0].first_lba == 2048U &&
        table.partitions[0].last_lba == 2048U + 131072U - 1U &&
        x86_64_gpt_partition_read(&table, 0U, read_image, &fd, 0U, sector);
    if (valid) {
        u32 total = (u32)sector[32] | ((u32)sector[33] << 8) |
                    ((u32)sector[34] << 16) | ((u32)sector[35] << 24);
        valid = sector[510] == 0x55U && sector[511] == 0xaaU &&
                sector[11] == 0U && sector[12] == 2U &&
                sector[17] == 0U && sector[18] == 0U &&
                sector[19] == 0U && sector[20] == 0U &&
                sector[22] == 0U && sector[23] == 0U &&
                total == 131072U;
    }
    close(fd);
    if (!valid) {
        fprintf(stderr, "Invalid Liam OS GPT/FAT32 boot image: %s\n", argv[1]);
        return 1;
    }
    puts("PASS: raw image has matching GPT copies, bounded EFI partition and FAT32 geometry");
    return 0;
}
