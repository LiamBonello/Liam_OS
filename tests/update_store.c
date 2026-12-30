#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include "update_store.h"

#define SECTOR X86_64_BLOCK_SECTOR_SIZE
#define SLOT_A X86_64_UPDATE_CONTROL_SECTORS
#define SLOT_B (SLOT_A+X86_64_UPDATE_SLOT_SECTORS)
#define REGION_BYTES (X86_64_UPDATE_REGION_SECTORS*SECTOR)

struct source_bytes { const u8 *bytes; u32 length; };
static u32 source_read(void *ctx,u64 offset,u8 *bytes,u32 count)
{
    const struct source_bytes *source=ctx;
    if (offset>source->length || count>source->length-offset) return 0;
    memcpy(bytes,source->bytes+offset,count);
    return 1;
}
static void digest(const u8 *bytes,usize size,u8 *out)
{
    struct x86_64_update_hash hash;
    x86_64_update_hash_init(&hash);
    assert(x86_64_update_hash_append(&hash,bytes,size));
    assert(x86_64_update_hash_finish(&hash,out));
}
static struct x86_64_update_record record(const struct source_bytes *source,u64 seq)
{
    struct x86_64_update_record r={0};
    r.sequence=seq;
    r.size=source->length;
    digest(source->bytes,source->length,r.sha256);
    return r;
}
static struct x86_64_update_manifest metadata(const struct x86_64_update_record *r)
{
    struct x86_64_update_manifest m={0};
    m.sequence=r->sequence; m.size=r->size; m.issued_at=100; m.expires_at=200;
    memcpy(m.sha256,r->sha256,32);
    return m;
}

/* Model power loss: durable media and volatile write cache are separate.
 * Readback deliberately bypasses pending data. Every sector is range checked.
 * Two extra sentinel sectors model bytes outside the selected update region. */
struct memory_disk {
    u8 durable[6][SECTOR], pending[6][SECTOR];
    u8 prefix[SECTOR], suffix[SECTOR];
    u32 operations, fail_at, fail_mode, writes, reads;
    u32 fail_readback;
};
static int index_of(u64 lba)
{
    if (lba<2) return (int)lba;
    if (lba>=SLOT_A && lba<SLOT_A+2) return 2+(int)(lba-SLOT_A);
    if (lba>=SLOT_B && lba<SLOT_B+2) return 4+(int)(lba-SLOT_B);
    assert(!"out-of-range I/O");
    return -1;
}
static u32 fault(struct memory_disk *disk) { return ++disk->operations==disk->fail_at; }
static u32 memory_read(void *ctx,u64 lba,void *out)
{
    struct memory_disk *disk=ctx;
    int index=index_of(lba);
    ++disk->reads;
    if (fault(disk)) return 0;
    memcpy(out,disk->durable[index],SECTOR);
    return 1;
}
static u32 memory_write(void *ctx,u64 lba,const void *in)
{
    struct memory_disk *disk=ctx;
    int index=index_of(lba);
    ++disk->writes;
    if (fault(disk)) {
        if (disk->fail_mode==1) memcpy(disk->pending[index],in,SECTOR);
        if (disk->fail_mode==2) memcpy(disk->durable[index],in,SECTOR/2);
        return 0;
    }
    memcpy(disk->pending[index],in,SECTOR);
    return 1;
}
static u32 memory_flush(void *ctx)
{
    struct memory_disk *disk=ctx;
    u32 fail=fault(disk);
    if (fail && disk->fail_mode!=1) return 0;
    memcpy(disk->durable,disk->pending,sizeof(disk->durable));
    if (disk->fail_readback) {
        disk->durable[4][1]^=1;
        disk->fail_readback=0;
    }
    return !fail;
}
static struct x86_64_update_io mem_io(struct memory_disk *disk)
{
    struct x86_64_update_io io={disk,X86_64_UPDATE_REGION_SECTORS,memory_read,memory_write,memory_flush};
    return io;
}
static void boot(struct memory_disk *disk)
{
    disk->fail_at=0; disk->fail_mode=0; disk->operations=0;
    memcpy(disk->pending,disk->durable,sizeof(disk->durable));
}
static void initial(struct memory_disk *disk)
{
    struct x86_64_update_journal j;
    memset(disk,0,sizeof(*disk));
    memset(disk->prefix,0xa5,SECTOR);
    memset(disk->suffix,0x5a,SECTOR);
    assert(x86_64_update_journal_initial(&j));
    assert(x86_64_update_journal_encode(&j,disk->durable[0]));
    boot(disk);
}
static void invariants(const struct memory_disk *disk,const struct memory_disk *baseline)
{
    assert(!memcmp(disk->prefix,baseline->prefix,SECTOR));
    assert(!memcmp(disk->suffix,baseline->suffix,SECTOR));
    assert(!memcmp(disk->durable[2],baseline->durable[2],2*SECTOR));
}

static void test_memory(void)
{
    u8 bytes1[513], bytes2[700];
    memset(bytes1,0x19,sizeof(bytes1));
    memset(bytes2,0x27,sizeof(bytes2));
    struct source_bytes base_src={bytes1,sizeof(bytes1)}, candidate_src={bytes2,sizeof(bytes2)};
    struct x86_64_update_source base={&base_src,source_read}, candidate={&candidate_src,source_read};
    struct x86_64_update_record r1=record(&base_src,1),r2=record(&candidate_src,2),running;
    struct x86_64_update_manifest m=metadata(&r2);
    struct x86_64_update_journal j;
    struct memory_disk disk,baseline,staged,attempted;
    u32 slot,count;

    initial(&disk);
    struct x86_64_update_io io=mem_io(&disk);
    struct x86_64_update_io invalid=io;
    invalid.sector_count--;
    assert(!x86_64_update_store_enroll(&invalid,&r1,&base));
    invalid=io; invalid.flush=NULL;
    assert(!x86_64_update_store_enroll(&invalid,&r1,&base));
    assert(disk.writes==0);
    assert(x86_64_update_store_enroll(&io,&r1,&base));
    assert(x86_64_update_store_select(&io,&slot,&running) && slot==0 && running.sequence==1);
    boot(&disk); baseline=disk;

    /* Stage data and metadata, then test every callback interruption,
     * including failure after durable flush and a torn-sector write. */
    assert(x86_64_update_store_stage(&io,&m,&candidate,100,1));
    count=disk.operations;
    boot(&disk); staged=disk;
    assert(x86_64_update_store_inspect(&io,&j) && j.phase==X86_64_UPDATE_STAGED);
    for (u32 mode=0; mode<3; ++mode) for (u32 at=1; at<=count; ++at) {
        disk=baseline; disk.fail_mode=mode; disk.fail_at=at;
        assert(!x86_64_update_store_stage(&io,&m,&candidate,100,1));
        boot(&disk); invariants(&disk,&baseline);
        assert(x86_64_update_store_inspect(&io,&j));
        assert(j.confirmed.sequence==1 && j.active_slot==0);
        assert(x86_64_update_store_select(&io,&slot,&running));
        assert((j.phase==X86_64_UPDATE_STAGED && slot==1 && running.sequence==2) ||
               (j.phase==X86_64_UPDATE_IDLE && slot==0 && running.sequence==1));
    }
    printf("PASS: %u stage callback interruption cases preserve confirmed payload and data\n",3*count);

    disk=staged;
    assert(x86_64_update_store_select(&io,&slot,&running) && slot==1 && running.sequence==2);
    boot(&disk); attempted=disk;
    disk=staged; boot(&disk);
    assert(x86_64_update_store_select(&io,&slot,&running) && slot==1);
    count=disk.operations;
    for (u32 mode=0; mode<3; ++mode) for (u32 at=1; at<=count; ++at) {
        disk=staged; disk.fail_mode=mode; disk.fail_at=at;
        slot=99; running.sequence=99;
        u32 selected=x86_64_update_store_select(&io,&slot,&running);
        /* A candidate read failure can deliberately roll back instead of
         * returning an error. Success is allowed only for confirmed A. */
        if (selected) assert(slot==0 && running.sequence==1);
        else assert(slot==99 && running.sequence==99);
        boot(&disk); invariants(&disk,&baseline);
        assert(x86_64_update_store_inspect(&io,&j));
        assert(j.confirmed.sequence==1);
        assert(x86_64_update_store_select(&io,&slot,&running));
        assert((j.phase==X86_64_UPDATE_STAGED && slot==1) ||
               (j.phase!=X86_64_UPDATE_STAGED && slot==0));
    }
    printf("PASS: %u trial-selection interruptions never return an uncommitted candidate\n",3*count);

    disk=attempted; boot(&disk);
    assert(x86_64_update_store_confirm(&io,1,&r2));
    count=disk.operations;
    for (u32 mode=0; mode<3; ++mode) for (u32 at=1; at<=count; ++at) {
        disk=attempted; disk.fail_mode=mode; disk.fail_at=at;
        assert(!x86_64_update_store_confirm(&io,1,&r2));
        boot(&disk); invariants(&disk,&baseline);
        assert(x86_64_update_store_inspect(&io,&j));
        assert(x86_64_update_store_select(&io,&slot,&running));
        assert((j.phase==X86_64_UPDATE_ATTEMPTED && slot==0 && running.sequence==1) ||
               (j.phase==X86_64_UPDATE_IDLE && slot==1 && running.sequence==2));
    }
    printf("PASS: %u confirmation interruptions recover a valid system\n",3*count);

    disk=baseline;
    m.sequence=1; assert(!x86_64_update_store_stage(&io,&m,&candidate,100,1));
    m.sequence=2; assert(!x86_64_update_store_stage(&io,&m,&candidate,200,1));
    assert(!x86_64_update_store_stage(&io,&m,&candidate,100,2));
    assert(disk.writes==baseline.writes);
    /* Both incorrect source content and corrupt durable readback refuse
     * journal activation. The unchanged active payload can still boot. */
    bytes2[0]^=1;
    assert(!x86_64_update_store_stage(&io,&m,&candidate,100,1));
    bytes2[0]^=1; boot(&disk); invariants(&disk,&baseline);
    assert(x86_64_update_store_inspect(&io,&j) && j.phase==X86_64_UPDATE_IDLE);
    disk.fail_readback=1;
    assert(!x86_64_update_store_stage(&io,&m,&candidate,100,1));
    boot(&disk);
    assert(x86_64_update_store_inspect(&io,&j) && j.phase==X86_64_UPDATE_IDLE);
    assert(x86_64_update_store_select(&io,&slot,&running) && slot==0);
    disk=staged; disk.durable[4][1]^=1; boot(&disk);
    assert(x86_64_update_store_select(&io,&slot,&running) && slot==0);
    assert(x86_64_update_store_inspect(&io,&j) && j.highest_sequence==2);
    assert(!x86_64_update_store_stage(&io,&m,&candidate,100,1));
    disk=staged; disk.durable[2][1]^=1; boot(&disk);
    slot=99;
    assert(!x86_64_update_store_select(&io,&slot,&running) && slot==99);
    disk=baseline; disk.durable[1][10]^=1; boot(&disk);
    assert(!x86_64_update_store_enroll(&io,&r1,&base));
    puts("PASS: replay, bad source, bad readback, corrupted slots and unsafe enrollment rejected");
}

/* Regular-file integration (never takes an existing destination/device).
 * The host file is not proof of hardware cache-flush behavior. */
struct file_backend { int fd; };
static u32 file_read(void *ctx,u64 lba,void *out)
{
    struct file_backend *file=ctx;
    return lba<X86_64_UPDATE_REGION_SECTORS &&
           pread(file->fd,out,SECTOR,(off_t)((lba+1)*SECTOR))==SECTOR;
}
static u32 file_write(void *ctx,u64 lba,const void *in)
{
    struct file_backend *file=ctx;
    return lba<X86_64_UPDATE_REGION_SECTORS &&
           (lba<2 || lba>=X86_64_UPDATE_CONTROL_SECTORS) &&
           pwrite(file->fd,in,SECTOR,(off_t)((lba+1)*SECTOR))==SECTOR;
}
static u32 file_flush(void *ctx) { return fsync(((struct file_backend *)ctx)->fd)==0; }
static void reopen(struct file_backend *file,const char *path)
{
    assert(close(file->fd)==0);
    file->fd=open(path,O_RDWR|O_NOFOLLOW|O_NONBLOCK);
    struct stat st;
    assert(file->fd>=0 && fstat(file->fd,&st)==0 && S_ISREG(st.st_mode) &&
           (u64)st.st_size==REGION_BYTES+2*SECTOR);
}

static void test_file(const char *path,const char *candidate_path,const char *expected)
{
    u8 baseline[700],scratch[SECTOR],prefix[SECTOR],suffix[SECTOR],payload[1301];
    memset(baseline,0x51,sizeof(baseline));
    memset(payload,0x39,sizeof(payload));
    memset(prefix,0xa5,sizeof(prefix)); memset(suffix,0x5a,sizeof(suffix));
    struct source_bytes base_bytes={baseline,sizeof(baseline)}, candidate_bytes={payload,sizeof(payload)};
    u8 *allocated=NULL;
    if (candidate_path) {
        int fd=open(candidate_path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
        struct stat st;
        assert(fd>=0 && fstat(fd,&st)==0 && S_ISREG(st.st_mode) &&
               st.st_size>0 && (u64)st.st_size<=X86_64_UPDATE_MAX_PAYLOAD);
        allocated=malloc((usize)st.st_size);
        assert(allocated && pread(fd,allocated,(usize)st.st_size,0)==st.st_size);
        assert(close(fd)==0);
        candidate_bytes.bytes=allocated; candidate_bytes.length=(u32)st.st_size;
    }
    struct x86_64_update_record r1=record(&base_bytes,1),r2=record(&candidate_bytes,2),running;
    if (expected) {
        char hex[65];
        for (u32 i=0; i<32; ++i) snprintf(hex+2*i,3,"%02x",(unsigned)r2.sha256[i]);
        assert(!strcmp(expected,hex));
    }
    struct x86_64_update_manifest m=metadata(&r2);
    struct x86_64_update_source base={&base_bytes,source_read},candidate={&candidate_bytes,source_read};
    struct file_backend file={open(path,O_RDWR|O_CREAT|O_EXCL|O_NOFOLLOW,0600)};
    assert(file.fd>=0 && ftruncate(file.fd,(off_t)(REGION_BYTES+2*SECTOR))==0);
    assert(pwrite(file.fd,prefix,SECTOR,0)==SECTOR);
    assert(pwrite(file.fd,suffix,SECTOR,(off_t)(REGION_BYTES+SECTOR))==SECTOR);
    struct x86_64_update_io io={&file,X86_64_UPDATE_REGION_SECTORS,file_read,file_write,file_flush};
    struct x86_64_update_journal j;
    u32 slot;
    assert(x86_64_update_journal_initial(&j) && x86_64_update_journal_encode(&j,scratch) &&
           file_write(&file,0,scratch) && file_flush(&file));
    assert(x86_64_update_store_enroll(&io,&r1,&base));
    reopen(&file,path);
    assert(x86_64_update_store_stage(&io,&m,&candidate,100,1));
    reopen(&file,path);
    assert(x86_64_update_store_select(&io,&slot,&running) && slot==1 && running.sequence==2);
    reopen(&file,path);
    assert(x86_64_update_store_select(&io,&slot,&running) && slot==0 && running.sequence==1);
    assert(!x86_64_update_store_stage(&io,&m,&candidate,100,1));
    m.sequence=3;
    assert(x86_64_update_store_stage(&io,&m,&candidate,100,2));
    reopen(&file,path);
    assert(x86_64_update_store_select(&io,&slot,&running) && slot==1 && running.sequence==3);
    assert(x86_64_update_store_confirm(&io,slot,&running));
    reopen(&file,path);
    assert(x86_64_update_store_select(&io,&slot,&running) && slot==1 && running.sequence==3);
    assert(pread(file.fd,scratch,SECTOR,0)==SECTOR && !memcmp(scratch,prefix,SECTOR));
    assert(pread(file.fd,scratch,SECTOR,(off_t)(REGION_BYTES+SECTOR))==SECTOR && !memcmp(scratch,suffix,SECTOR));
    /* Verify every reserved control sector outside the two journal records. */
    for (u64 lba=2; lba<X86_64_UPDATE_CONTROL_SECTORS; ++lba) {
        assert(file_read(&file,lba,scratch));
        for (u32 i=0; i<SECTOR; ++i) assert(!scratch[i]);
    }
    assert(close(file.fd)==0);
    free(allocated);
    printf("PASS: native file-backed transaction, reopen/rollback/confirm, outside-region sentinels (%u payload bytes)\n",
           candidate_bytes.length);
}

int main(int argc,char **argv)
{
    assert(argc==2 || argc==4);
    assert(x86_64_update_store_selftest());
    test_memory();
    test_file(argv[1],argc==4?argv[2]:NULL,argc==4?argv[3]:NULL);
    return 0;
}
