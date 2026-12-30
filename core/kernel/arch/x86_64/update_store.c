#include "update_store.h"
#define SECTOR X86_64_BLOCK_SECTOR_SIZE

struct journal_snapshot {
    struct x86_64_update_journal state;
    u32 index;
    u8 current[SECTOR];
};

static u32 equal(const u8 *a, const u8 *b, usize n)
{
    u32 difference=0;
    for (usize i=0; i<n; ++i) difference |= a[i]^b[i];
    return difference==0;
}

static void copy(u8 *out, const u8 *in, usize n)
{
    for (usize i=0; i<n; ++i) out[i]=in[i];
}

static void copy_record(struct x86_64_update_record *out, const struct x86_64_update_record *in)
{
    out->sequence=in->sequence;
    out->size=in->size;
    copy(out->sha256,in->sha256,32);
}

static u32 valid_io(const struct x86_64_update_io *io)
{
    return io && io->sector_count==X86_64_UPDATE_REGION_SECTORS && io->read_uncached;
}

static u32 writable_io(const struct x86_64_update_io *io)
{
    return valid_io(io) && io->write && io->flush;
}

static u32 read_sector(const struct x86_64_update_io *io, u64 lba, u8 *out)
{
    return valid_io(io) && lba<io->sector_count && io->read_uncached(io->context,lba,out);
}

static u32 write_sector(const struct x86_64_update_io *io, u64 lba, const u8 *data)
{
    /* Only the two journal records and the payload slots are writable. */
    return writable_io(io) && lba<io->sector_count &&
           (lba<2 || lba>=X86_64_UPDATE_CONTROL_SECTORS) && io->write(io->context,lba,data);
}

static u32 snapshot(const struct x86_64_update_io *io, struct journal_snapshot *snap)
{
    u8 a[SECTOR], b[SECTOR];
    if (!read_sector(io,0,a) || !read_sector(io,1,b) ||
        !x86_64_update_journal_select(a,b,&snap->state,&snap->index)) return 0;
    copy(snap->current,snap->index?b:a,SECTOR);
    return 1;
}

u32 x86_64_update_store_inspect(const struct x86_64_update_io *io, struct x86_64_update_journal *state)
{
    struct journal_snapshot snap;
    return state && snapshot(io,&snap) && x86_64_update_journal_decode(snap.current,state);
}

/* Never overwrite the selected record. Re-read both records and insist
 * that the old record is unchanged and that the intended transition wins. */
static u32 commit(const struct x86_64_update_io *io, const struct journal_snapshot *snap)
{
    u8 intended[SECTOR], a[SECTOR], b[SECTOR];
    struct x86_64_update_journal chosen;
    u32 target=1-snap->index, index;
    if (!x86_64_update_journal_encode(&snap->state,intended) ||
        !read_sector(io,snap->index,a) || !equal(a,snap->current,SECTOR) ||
        !write_sector(io,target,intended) || !io->flush(io->context) ||
        !read_sector(io,0,a) || !read_sector(io,1,b) ||
        !equal(snap->index?b:a,snap->current,SECTOR) ||
        !equal(target?b:a,intended,SECTOR) ||
        !x86_64_update_journal_select(a,b,&chosen,&index)) return 0;
    return index==target && chosen.generation==snap->state.generation;
}

static u32 verify_slot(const struct x86_64_update_io *io, u32 slot,
                        const struct x86_64_update_record *record)
{
    u8 data[SECTOR], digest[32];
    struct x86_64_update_hash hash;
    if (!record || !record->size || record->size>X86_64_UPDATE_MAX_PAYLOAD) return 0;
    x86_64_update_hash_init(&hash);
    for (u64 offset=0; offset<record->size; offset+=SECTOR) {
        u64 lba;
        u32 count=(record->size-offset<SECTOR)?(u32)(record->size-offset):SECTOR;
        if (!x86_64_update_slot_lba(slot,offset/SECTOR,&lba) ||
            !read_sector(io,lba,data) || !x86_64_update_hash_append(&hash,data,count))
            return 0;
        /* Require canonical zero padding in the last written sector. */
        for (u32 i=count; i<SECTOR; ++i) if (data[i]) return 0;
    }
    return x86_64_update_hash_finish(&hash,digest) && equal(digest,record->sha256,32);
}

/* Caller-selected slot is derived exclusively from the validated journal.
 * Hash the incoming bytes and re-hash independent durable readback. A bad
 * source can damage only an inactive slot, never the active or data volume. */
static u32 write_slot(const struct x86_64_update_io *io, u32 slot,
                       const struct x86_64_update_record *record,
                       const struct x86_64_update_source *source)
{
    u8 data[SECTOR], digest[32];
    struct x86_64_update_hash hash;
    if (!source || !source->read || !record || !record->size ||
        record->size>X86_64_UPDATE_MAX_PAYLOAD) return 0;
    x86_64_update_hash_init(&hash);
    for (u64 offset=0; offset<record->size; offset+=SECTOR) {
        u64 lba;
        u32 count=(record->size-offset<SECTOR)?(u32)(record->size-offset):SECTOR;
        for (u32 i=0; i<SECTOR; ++i) data[i]=0;
        if (!x86_64_update_slot_lba(slot,offset/SECTOR,&lba) ||
            !source->read(source->context,offset,data,count) ||
            !x86_64_update_hash_append(&hash,data,count) || !write_sector(io,lba,data))
            return 0;
    }
    if (!x86_64_update_hash_finish(&hash,digest) || !equal(digest,record->sha256,32)) return 0;
    return io->flush(io->context) && verify_slot(io,slot,record);
}

u32 x86_64_update_store_enroll(const struct x86_64_update_io *io,
                              const struct x86_64_update_record *baseline,
                              const struct x86_64_update_source *source)
{
    struct journal_snapshot snap;
    u8 other[SECTOR];
    /* Do not re-enroll merely because a previously populated newer record
     * has a bad CRC. Fresh enrollment requires the original record and a
     * completely blank alternate record. */
    if (!writable_io(io) || !snapshot(io,&snap) || snap.index!=0 ||
        !read_sector(io,1,other)) return 0;
    for (u32 i=0; i<SECTOR; ++i) if (other[i]) return 0;
    return x86_64_update_journal_enroll(&snap.state,baseline) &&
           write_slot(io,0,&snap.state.confirmed,source) && commit(io,&snap);
}

u32 x86_64_update_store_stage(const struct x86_64_update_io *io,
                             const struct x86_64_update_manifest *manifest,
                             const struct x86_64_update_source *source,
                             u64 trusted_now,u64 protected_sequence)
{
    struct journal_snapshot snap;
    struct x86_64_update_record candidate;
    if (!writable_io(io) || !snapshot(io,&snap) || snap.state.active_slot>1 ||
        snap.state.phase!=X86_64_UPDATE_IDLE ||
        !x86_64_update_freshness(manifest,trusted_now,protected_sequence) ||
        !verify_slot(io,snap.state.active_slot,&snap.state.confirmed)) return 0;
    candidate.sequence=manifest->sequence;
    candidate.size=manifest->size;
    copy(candidate.sha256,manifest->sha256,32);
    return x86_64_update_journal_stage(&snap.state,&candidate) &&
           write_slot(io,1-snap.state.active_slot,&snap.state.trial,source) &&
           commit(io,&snap);
}

u32 x86_64_update_store_select(const struct x86_64_update_io *io,
                              u32 *slot,struct x86_64_update_record *record)
{
    struct journal_snapshot snap;
    if (!slot || !record || !writable_io(io) || !snapshot(io,&snap) ||
        snap.state.active_slot>1 || !verify_slot(io,snap.state.active_slot,&snap.state.confirmed))
        return 0;
    u32 selected=snap.state.active_slot;
    const struct x86_64_update_record *r=&snap.state.confirmed;
    if (snap.state.phase==X86_64_UPDATE_STAGED &&
        verify_slot(io,1-selected,&snap.state.trial)) {
        if (!x86_64_update_journal_attempt(&snap.state,&selected) || !commit(io,&snap)) return 0;
        r=&snap.state.trial;
    } else if (snap.state.phase!=X86_64_UPDATE_IDLE) {
        if (!x86_64_update_journal_rollback(&snap.state) || !commit(io,&snap)) return 0;
    }
    *slot=selected;
    copy_record(record,r);
    return 1;
}

u32 x86_64_update_store_confirm(const struct x86_64_update_io *io,u32 slot,
                               const struct x86_64_update_record *running)
{
    struct journal_snapshot snap;
    return writable_io(io) && snapshot(io,&snap) &&
           snap.state.active_slot<=1 && slot==1-snap.state.active_slot &&
           verify_slot(io,snap.state.active_slot,&snap.state.confirmed) &&
           verify_slot(io,slot,&snap.state.trial) &&
           x86_64_update_journal_confirm(&snap.state,slot,running) && commit(io,&snap);
}

/* Actual native boot exercises the transaction engine on four private RAM
 * sectors. No physical block API or I/O instruction is reachable here. */
struct test_store { u8 bytes[4][SECTOR]; };
static u8 *test_sector(struct test_store *store,u64 lba)
{
    if (lba<2) return store->bytes[lba];
    if (lba==X86_64_UPDATE_CONTROL_SECTORS) return store->bytes[2];
    if (lba==X86_64_UPDATE_CONTROL_SECTORS+X86_64_UPDATE_SLOT_SECTORS) return store->bytes[3];
    return 0;
}
static u32 test_read(void *ctx,u64 lba,void *out)
{
    u8 *data=test_sector(ctx,lba);
    if (!data) return 0;
    copy(out,data,SECTOR);
    return 1;
}
static u32 test_write(void *ctx,u64 lba,const void *in)
{
    u8 *data=test_sector(ctx,lba);
    if (!data) return 0;
    copy(data,in,SECTOR);
    return 1;
}
static u32 test_flush(void *ctx) { return ctx!=0; }
static u32 test_source(void *ctx,u64 offset,u8 *bytes,u32 count)
{
    if (!ctx || offset>3 || count>3-offset) return 0;
    copy(bytes,(const u8 *)ctx+offset,count);
    return 1;
}
u32 x86_64_update_store_selftest(void)
{
    static struct test_store store;
    static const u8 expected[32]={
        0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,
        0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
    struct x86_64_update_io io;
    struct x86_64_update_source source;
    struct x86_64_update_journal journal;
    struct x86_64_update_record baseline,running;
    struct x86_64_update_manifest manifest;
    u32 slot;
    for (u32 i=0; i<4; ++i) for (u32 j=0; j<SECTOR; ++j) store.bytes[i][j]=0;
    io.context=&store; io.sector_count=X86_64_UPDATE_REGION_SECTORS;
    io.read_uncached=test_read; io.write=test_write; io.flush=test_flush;
    source.context=(void *)"abc"; source.read=test_source;
    baseline.size=3; baseline.sequence=1; copy(baseline.sha256,expected,32);
    manifest.size=3; manifest.sequence=2; manifest.issued_at=100; manifest.expires_at=200;
    copy(manifest.sha256,expected,32);
    for (u32 i=0; i<20; ++i) manifest.source_commit[i]=0;
    if (!x86_64_update_journal_initial(&journal) ||
        !x86_64_update_journal_encode(&journal,store.bytes[0]) ||
        !x86_64_update_store_enroll(&io,&baseline,&source) ||
        !x86_64_update_store_stage(&io,&manifest,&source,100,1) ||
        !x86_64_update_store_select(&io,&slot,&running) || slot!=1 || running.sequence!=2 ||
        !x86_64_update_store_select(&io,&slot,&running) || slot!=0 || running.sequence!=1 ||
        x86_64_update_store_stage(&io,&manifest,&source,100,1)) return 0;
    manifest.sequence=3;
    return x86_64_update_store_stage(&io,&manifest,&source,100,2) &&
           x86_64_update_store_select(&io,&slot,&running) && slot==1 && running.sequence==3 &&
           x86_64_update_store_confirm(&io,slot,&running) &&
           x86_64_update_store_select(&io,&slot,&running) && slot==1 && running.sequence==3;
}
