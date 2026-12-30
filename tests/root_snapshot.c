#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "root_snapshot.h"

#define REGION_BYTES (X86_64_ROOT_SNAPSHOT_REGION_SECTORS*512)
struct media {
    u8 durable[REGION_BYTES+1024];
    u8 pending[REGION_BYTES+1024];
    u32 call,fail_at,fail_after, writes;
};
static struct media disk,baseline;
static u8 old_image[X86_64_ROOT_SNAPSHOT_BYTES];
static u8 new_image[X86_64_ROOT_SNAPSHOT_BYTES];
static u8 third_image[X86_64_ROOT_SNAPSHOT_BYTES];
static u8 loaded[X86_64_ROOT_SNAPSHOT_BYTES];

static u32 before(struct media *m)
{
    ++m->call;
    return m->call!=m->fail_at || m->fail_after;
}
static u32 after(struct media *m)
{
    return m->call!=m->fail_at;
}
static u32 read_sector(void *context,u64 lba,void *buffer)
{
    struct media *m=context;
    assert(lba<X86_64_ROOT_SNAPSHOT_REGION_SECTORS);
    if (!before(m)) return 0;
    memcpy(buffer,m->pending+lba*512,512);
    return after(m);
}
static u32 write_sector(void *context,u64 lba,const void *buffer)
{
    struct media *m=context;
    assert(lba<X86_64_ROOT_SNAPSHOT_REGION_SECTORS);
    if (!before(m)) return 0;
    ++m->writes;
    memcpy(m->pending+lba*512,buffer,512);
    return after(m);
}
static u32 flush(void *context)
{
    struct media *m=context;
    if (!before(m)) return 0;
    memcpy(m->durable,m->pending,sizeof(m->durable));
    return after(m);
}
static const struct x86_64_root_snapshot_io io={
    &disk,X86_64_ROOT_SNAPSHOT_REGION_SECTORS,read_sector,write_sector,flush
};
static void reboot(void)
{
    memcpy(disk.pending,disk.durable,sizeof(disk.durable));
    disk.call=disk.fail_at=disk.fail_after=disk.writes=0;
}
static void expect(u64 expected,const u8 *bytes)
{
    u64 generation=0;
    assert(x86_64_root_snapshot_load(&io,loaded,&generation));
    assert(generation==expected && !memcmp(loaded,bytes,sizeof(loaded)));
    assert(disk.writes==0);
}
static void check_guard(void)
{
    for (usize i=REGION_BYTES;i<sizeof(disk.durable);++i)
        assert(disk.durable[i]==0xa5);
    for (usize i=2*512;i<X86_64_ROOT_SNAPSHOT_BANK_START*512;++i)
        assert(disk.durable[i]==0);
}

int main(void)
{
    memset(disk.pending+REGION_BYTES,0xa5,1024);
    memcpy(disk.durable,disk.pending,sizeof(disk.durable));
    for (usize i=0;i<sizeof(old_image);++i) {
        old_image[i]=(u8)(i*17U+3U);
        new_image[i]=(u8)(i*23U+7U);
        third_image[i]=(u8)(i*31U+19U);
    }
    u64 generation;
    assert(!x86_64_root_snapshot_load(&io,loaded,&generation));
    assert(disk.writes==0);
    struct x86_64_root_snapshot_io truncated=io;
    truncated.sector_count--;
    assert(!x86_64_root_snapshot_commit(&truncated,old_image,0));
    assert(!x86_64_root_snapshot_load(&truncated,loaded,&generation));
    assert(disk.writes==0);
    disk.pending[7*512]=1;
    assert(!x86_64_root_snapshot_commit(&io,old_image,0) && !disk.writes);
    disk.pending[7*512]=0;
    assert(x86_64_root_snapshot_commit(&io,old_image,0));
    reboot(); expect(1,old_image);
    assert(!x86_64_root_snapshot_commit(&io,new_image,0) && !disk.writes);
    assert(x86_64_root_snapshot_commit(&io,new_image,1));
    reboot(); expect(2,new_image);
    assert(!x86_64_root_snapshot_commit(&io,third_image,1) && !disk.writes);
    assert(!x86_64_root_snapshot_commit(&io,third_image,~0ULL) && !disk.writes);
    check_guard();
    baseline=disk;
    disk.call=0;
    assert(x86_64_root_snapshot_commit(&io,third_image,2));
    u32 calls=disk.call;
    u8 new_header[512];
    memcpy(new_header,disk.durable,512);
    reboot(); expect(3,third_image);
    /* All callback failures before and after the operation takes effect.
     * Volatile device writes disappear on reboot unless a flush completed. */
    for (u32 fail=1;fail<=calls;++fail) for (u32 mode=0;mode<2;++mode) {
        disk=baseline;
        disk.call=disk.writes=0;
        disk.fail_at=fail;
        disk.fail_after=mode;
        assert(!x86_64_root_snapshot_commit(&io,third_image,2));
        reboot();
        assert(x86_64_root_snapshot_load(&io,loaded,&generation));
        assert((generation==2 && !memcmp(loaded,new_image,sizeof(loaded))) ||
               (generation==3 && !memcmp(loaded,third_image,sizeof(loaded))));
        assert(disk.writes==0);
        /* The committed previous bank and its header must never be touched. */
        assert(!memcmp(disk.durable+512,baseline.durable+512,512));
        assert(!memcmp(disk.durable+(X86_64_ROOT_SNAPSHOT_BANK_START+
                       X86_64_ROOT_SNAPSHOT_SECTORS)*512,
                       baseline.durable+(X86_64_ROOT_SNAPSHOT_BANK_START+
                       X86_64_ROOT_SNAPSHOT_SECTORS)*512,sizeof(new_image)));
        check_guard();
    }
    /* Every possible prefix tear of the new commit record, after the new
     * bank is fully durable. Must recover exactly old or new, never mixed. */
    for (u32 prefix=0;prefix<=512;++prefix) {
        disk=baseline;
        memcpy(disk.durable+X86_64_ROOT_SNAPSHOT_BANK_START*512,third_image,sizeof(third_image));
        memcpy(disk.durable,new_header,prefix);
        reboot();
        assert(x86_64_root_snapshot_load(&io,loaded,&generation));
        assert((generation==2 && !memcmp(loaded,new_image,sizeof(loaded))) ||
               (generation==3 && !memcmp(loaded,third_image,sizeof(loaded))));
        assert(disk.writes==0);
    }
    disk=baseline;
    disk.durable[(X86_64_ROOT_SNAPSHOT_BANK_START+X86_64_ROOT_SNAPSHOT_SECTORS)*512+19]^=1;
    reboot(); expect(1,old_image);
    disk.durable[X86_64_ROOT_SNAPSHOT_BANK_START*512+1]^=1;
    reboot();
    assert(!x86_64_root_snapshot_load(&io,loaded,&generation) && !disk.writes);
    assert(!x86_64_root_snapshot_commit(&io,third_image,0) && !disk.writes);
    printf("PASS: root snapshots: %u callback failures, 513 commit-record tears, integrity and partition bounds\n",calls*2);
    return 0;
}
