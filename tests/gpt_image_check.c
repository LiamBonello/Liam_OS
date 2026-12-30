#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include "gpt.h"
#include "liamfs.h"
#include "root_volume.h"
#include "root_snapshot.h"
#include "update_journal.h"

#define ROOT_START_LBA 133120ULL
#define ROOT_SECTORS 32768ULL
#define UPDATE_START_LBA (ROOT_START_LBA + ROOT_SECTORS)
static const u8 liamfs_guid[] = {0x3a,0xba,0x96,0xfa,0x10,0x14,0xb9,0x4f,
                                 0xa3,0xf0,0x38,0x45,0xab,0x23,0xa7,0x96};
static const char install_marker[] = "storage.persistent=liamfs\n" ;

static struct x86_64_gpt_table table;

static u32 read_image(void *context, u64 lba, void *buffer)
{
    int fd = *(int *)context;
    return lba <= 0x7fffffffffffffffULL / X86_64_BLOCK_SECTOR_SIZE &&
           pread(fd, buffer, X86_64_BLOCK_SECTOR_SIZE,
                 (off_t)(lba * X86_64_BLOCK_SECTOR_SIZE)) == X86_64_BLOCK_SECTOR_SIZE;
}

static u32 write_image(void *context, u64 lba, const void *buffer)
{
    int fd = *(int *)context;
    return lba < ROOT_SECTORS &&
           pwrite(fd, buffer, X86_64_BLOCK_SECTOR_SIZE,
                  (off_t)(lba * X86_64_BLOCK_SECTOR_SIZE)) == X86_64_BLOCK_SECTOR_SIZE;
}

static int verify_root(u32 device)
{
    char content[sizeof(install_marker)];
    u32 count = 0U;
    return x86_64_liamfs_mount_read_only(device) &&
           x86_64_liamfs_directory_contains("home") &&
           x86_64_liamfs_read_file("etc/liam.conf", content, sizeof(content), &count) &&
           count == sizeof(install_marker)-1U &&
           !memcmp(content, install_marker, count);
}

static u8 staging[X86_64_ROOT_SNAPSHOT_BYTES];

static u32 ram_read(void *context,u64 lba,void *buffer)
{
    if (!context || lba>=X86_64_ROOT_SNAPSHOT_SECTORS) return 0;
    memcpy(buffer,(u8 *)context+lba*512,512);
    return 1;
}

static u32 ram_write(void *context,u64 lba,const void *buffer)
{
    if (!context || lba>=X86_64_ROOT_SNAPSHOT_SECTORS) return 0;
    memcpy((u8 *)context+lba*512,buffer,512);
    return 1;
}

static u32 flush_image(void *context)
{
    return fsync(*(int *)context)==0;
}

/* Provision or exercise only an exact-size isolated regular partition image.
 * All LiamFS operations occur in staging RAM. Publish a checked snapshot
 * only when every operation and the full filesystem check succeed. */
static int root_image(const char *path,int save_test)
{
    static const char saved[]="Liam OS saved across reboot\n";
    int fd = open(path, O_RDWR | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) { perror("open root image"); return 1; }
    struct stat st;
    struct x86_64_block_state block;
    u8 sector[512];
    u64 generation=0,loaded=0;
    int ok = fstat(fd, &st) == 0 && S_ISREG(st.st_mode) &&
             st.st_nlink==1 && (u64)st.st_size == ROOT_SECTORS * 512;
    const struct x86_64_root_snapshot_io io={&fd,ROOT_SECTORS,read_image,write_image,flush_image};
    if (ok && save_test) {
        ok=x86_64_root_snapshot_load(&io,staging,&generation) && generation==1;
    } else {
        for (u64 lba = 0; ok && lba < ROOT_SECTORS; ++lba) {
            ok = read_image(&fd, lba, sector);
            for (u32 j = 0; ok && j < sizeof(sector); ++j) ok = sector[j] == 0;
        }
        memset(staging,0,sizeof(staging));
    }
    if (ok) {
        x86_64_block_init(&block);
        ok=x86_64_block_register_device(0,512,X86_64_ROOT_SNAPSHOT_SECTORS,1,
                                         staging,ram_read,ram_write);
        if (ok && save_test) {
            ok=x86_64_liamfs_mount_staging(0) &&
               x86_64_liamfs_ensure_file("home/reboot.txt",saved,sizeof(saved)-1);
        } else if (ok) {
            ok=x86_64_liamfs_provision_blank(0) &&
               x86_64_liamfs_ensure_directory("etc") &&
               x86_64_liamfs_ensure_directory("home") &&
               x86_64_liamfs_ensure_file("etc/liam.conf",install_marker,sizeof(install_marker)-1);
        }
        if (ok) {
            x86_64_block_init(&block);
            ok=x86_64_block_register_device(0,512,X86_64_ROOT_SNAPSHOT_SECTORS,0,
                                             staging,ram_read,NULL) &&
               verify_root(0) && x86_64_root_snapshot_commit(&io,staging,generation);
        }
    }
    if (ok) {
        memset(staging,0,sizeof(staging));
        ok=x86_64_root_snapshot_load(&io,staging,&loaded) && loaded==generation+1;
        x86_64_block_init(&block);
        ok=ok && x86_64_block_register_device(0,512,X86_64_ROOT_SNAPSHOT_SECTORS,0,
                                              staging,ram_read,NULL) && verify_root(0);
        if (ok && save_test) {
            char content[sizeof(saved)];
            u32 count=0;
            ok=x86_64_liamfs_read_file("home/reboot.txt",content,sizeof(content),&count) &&
               count==sizeof(saved)-1 && !memcmp(content,saved,count);
        }
    }
    close(fd);
    if (!ok) {
        fprintf(stderr,"Refusing invalid/unsafe root image or failed snapshot transaction: %s\n",path);
        return 1;
    }
    puts(save_test?"PASS: isolated saved-file snapshot committed and reopened":
                   "PASS: isolated LiamFS snapshot provisioned and remounted read-only");
    return 0;
}

/* Only isolated blank regular files are eligible; never format a disk. */
static int format_update(const char *path)
{
    int fd = open(path, O_RDWR | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) { perror("open update region"); return 1; }
    struct stat st;
    struct x86_64_update_journal initial;
    u8 sector[X86_64_BLOCK_SECTOR_SIZE];
    u8 chunk[65536];
    int ok = fstat(fd, &st)==0 && S_ISREG(st.st_mode) &&
             (u64)st.st_size==X86_64_UPDATE_REGION_SECTORS*X86_64_BLOCK_SECTOR_SIZE;
    for (u64 offset=0; ok && offset<(u64)st.st_size; offset+=sizeof(chunk)) {
        ok = pread(fd,chunk,sizeof(chunk),(off_t)offset)==(ssize_t)sizeof(chunk);
        for (usize i=0; ok && i<sizeof(chunk); ++i) ok=chunk[i]==0;
    }
    if (ok) ok=x86_64_update_journal_initial(&initial) &&
               x86_64_update_journal_encode(&initial,sector) &&
               pwrite(fd,sector,sizeof(sector),0)==(ssize_t)sizeof(sector) && fsync(fd)==0;
    if (ok) {
        memset(sector,0,sizeof(sector));
        ok=read_image(&fd,0,sector) && x86_64_update_journal_decode(sector,&initial) &&
           initial.active_slot==X86_64_UPDATE_SLOT_NONE;
    }
    close(fd);
    if (!ok) {
        fprintf(stderr,"Refusing nonblank, invalid or unwritable update region: %s\n",path);
        return 1;
    }
    puts("PASS: isolated update journal initialized; both slots empty");
    return 0;
}

/* Confirm the finished image contains no hidden payload in the empty slots
 * or control-area reservation. Only the initial record may be nonzero. */
static int empty_update_region(int fd, u64 first_lba)
{
    u8 chunk[65536];
    u64 offset=X86_64_BLOCK_SECTOR_SIZE;
    const u64 length=X86_64_UPDATE_REGION_SECTORS*X86_64_BLOCK_SECTOR_SIZE;
    const u64 start=first_lba*X86_64_BLOCK_SECTOR_SIZE;
    while (offset<length) {
        usize amount=length-offset<sizeof(chunk)?length-offset:sizeof(chunk);
        if (pread(fd,chunk,amount,(off_t)(start+offset))!=(ssize_t)amount) return 0;
        for (usize i=0; i<amount; ++i) if (chunk[i]) return 0;
        offset+=amount;
    }
    return 1;
}

int main(int argc, char **argv)
{
    static const u8 esp_guid[] = {0x28,0x73,0x2a,0xc1,0x1f,0xf8,0xd2,0x11,
                                 0xba,0x4b,0x00,0xa0,0xc9,0x3e,0xc9,0x3b};
    struct stat st;
    u8 sector[X86_64_BLOCK_SECTOR_SIZE];
    if (argc == 3 && !strcmp(argv[1], "--format-root")) return root_image(argv[2],0);
    if (argc == 3 && !strcmp(argv[1], "--test-root-save")) return root_image(argv[2],1);
    if (argc == 3 && !strcmp(argv[1], "--format-update")) return format_update(argv[2]);
    int installed = argc == 3 && !strcmp(argv[1], "--installed");
    if (argc != 2 && !installed) return 2;
    const char *path = argv[installed ? 2 : 1];
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) { perror("open image"); return 1; }
    const char *reason = NULL;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 ||
        st.st_size % X86_64_BLOCK_SECTOR_SIZE != 0) {
        reason = "expected a nonempty regular disk image aligned to 512-byte sectors";
    } else if (!x86_64_gpt_read(read_image, &fd,
                               (u64)st.st_size / X86_64_BLOCK_SECTOR_SIZE, &table)) {
        reason = "protective MBR or GPT header/array validation failed";
    } else if (table.count != (installed ? 3U : 1U) ||
               memcmp(table.partitions[0].type_guid, esp_guid, sizeof(esp_guid)) ||
               table.partitions[0].first_lba != 2048U ||
               table.partitions[0].last_lba != 2048U + 131072U - 1U) {
        reason = "unexpected EFI partition type, location or size";
    } else if (!x86_64_gpt_partition_read(&table, 0U, read_image, &fd, 0U, sector)) {
        reason = "cannot read EFI partition boot sector";
    } else {
        u32 total = (u32)sector[32] | ((u32)sector[33] << 8) |
                    ((u32)sector[34] << 16) | ((u32)sector[35] << 24);
        u32 reserved = (u32)sector[14] | ((u32)sector[15] << 8);
        u32 fat_sectors = (u32)sector[36] | ((u32)sector[37] << 8) |
                          ((u32)sector[38] << 16) | ((u32)sector[39] << 24);
        u32 sectors_per_cluster = sector[13];
        u64 overhead = (u64)reserved + (u64)sector[16] * fat_sectors;
        if (sector[510] != 0x55U || sector[511] != 0xaaU ||
            sector[11] != 0U || sector[12] != 2U ||
            sector[17] != 0U || sector[18] != 0U ||
            sector[19] != 0U || sector[20] != 0U ||
            sector[22] != 0U || sector[23] != 0U ||
            total != 131072U || reserved == 0U || sector[16] != 2U ||
            sectors_per_cluster == 0U || (sectors_per_cluster & (sectors_per_cluster - 1U)) ||
            fat_sectors == 0U || overhead >= total ||
            (total - overhead) / sectors_per_cluster < 65525U ||
            (total - overhead) / sectors_per_cluster + 2U > (u64)fat_sectors * 128U) {
            fprintf(stderr, "FAT32 geometry: total=%u reserved=%u FATs=%u FAT sectors=%u sectors/cluster=%u\n",
                    total, reserved, (unsigned)sector[16], fat_sectors, sectors_per_cluster);
            reason = "invalid or out-of-partition FAT32 geometry";
        }
    }
    if (!reason && installed) {
        if (memcmp(table.partitions[1].type_guid, liamfs_guid, sizeof(liamfs_guid)) ||
            table.partitions[1].first_lba != ROOT_START_LBA ||
            table.partitions[1].last_lba != ROOT_START_LBA + ROOT_SECTORS - 1U) {
            reason = "unexpected LiamFS partition type, location or size";
        } else {
            struct x86_64_block_state block;
            x86_64_block_init(&block);
            if (!x86_64_block_register_device(0U, 512U, table.disk_sectors, 0U,
                                              &fd, read_image, NULL) ||
                !x86_64_root_volume_mount_read_only(table.partitions[1].unique_guid))
                reason = "LiamFS root is corrupt or missing installation marker";
        }
    }
    if (!reason && installed) {
        u8 type[16], a[512], b[512];
        struct x86_64_update_journal state;
        u32 index;
        if (!x86_64_gpt_parse_guid(X86_64_UPDATE_REGION_TYPE_GUID,type) ||
            memcmp(table.partitions[2].type_guid,type,16) ||
            table.partitions[2].first_lba != UPDATE_START_LBA ||
            table.partitions[2].last_lba != UPDATE_START_LBA+X86_64_UPDATE_REGION_SECTORS-1 ||
            !x86_64_gpt_partition_read(&table,2,read_image,&fd,0,a) ||
            !x86_64_gpt_partition_read(&table,2,read_image,&fd,1,b) ||
            !x86_64_update_journal_select(a,b,&state,&index) ||
            state.active_slot!=X86_64_UPDATE_SLOT_NONE || index!=0 ||
            !empty_update_region(fd,UPDATE_START_LBA) ||
            !x86_64_root_volume_update_ready())
            reason="missing or invalid initial update journal/slot layout";
    }
    if (!reason && installed) {
        struct x86_64_block_state block;
        u8 wrong[16];
        memcpy(wrong, table.partitions[1].unique_guid, sizeof(wrong));
        wrong[0] ^= 0x80U;
        x86_64_block_init(&block);
        if (!x86_64_block_register_device(0U, 512U, table.disk_sectors, 0U,
                                            &fd, read_image, NULL) ||
            x86_64_root_volume_mount_read_only(wrong))
            reason = "incorrect root identity was accepted";
        x86_64_block_init(&block);
        if (!x86_64_block_register_device(0U, 512U, table.disk_sectors, 0U,
                                            &fd, read_image, NULL) ||
            !x86_64_block_register_device(1U, 512U, table.disk_sectors, 0U,
                                            &fd, read_image, NULL) ||
            x86_64_root_volume_mount_read_only(table.partitions[1].unique_guid))
            reason = "duplicate root identity was accepted";
        x86_64_block_init(&block);
        if (!x86_64_block_register_device(0U, 512U, table.disk_sectors, 1U,
                                            &fd, read_image, write_image) ||
            x86_64_root_volume_mount_read_only(table.partitions[1].unique_guid))
            reason = "writable parent accepted in read-only root path";
    }
    close(fd);
    if (reason != NULL) {
        fprintf(stderr, "Invalid Liam OS GPT/FAT32 boot image: %s (%s)\n", path, reason);
        return 1;
    }
    puts("PASS: raw image has matching GPT copies, bounded EFI partition and FAT32 geometry");
    if (installed) puts("PASS: installed image LiamFS and separate update journal mount read-only through GPT bounds");
    return 0;
}
