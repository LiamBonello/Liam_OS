#include "root_snapshot.h"
#include "update_manifest.h"

static const u8 magic[8] = {'L','I','A','M','S','N','P','1'};
struct record {
    u64 generation;
    u8 digest[32];
};

static u32 equal(const u8 *a, const u8 *b, usize n)
{
    u32 difference=0;
    for (usize i=0;i<n;++i) difference |= a[i]^b[i];
    return difference==0;
}
static void copy(u8 *out,const u8 *in,usize n)
{
    for (usize i=0;i<n;++i) out[i]=in[i];
}
static u32 hash(const u8 *bytes,usize size,u8 *digest)
{
    struct x86_64_update_hash h;
    x86_64_update_hash_init(&h);
    return x86_64_update_hash_append(&h,bytes,size) &&
           x86_64_update_hash_finish(&h,digest);
}
static u32 valid_io(const struct x86_64_root_snapshot_io *io)
{
    return io && io->read_uncached &&
           io->sector_count>=X86_64_ROOT_SNAPSHOT_REGION_SECTORS;
}
static u64 bank_start(u32 bank)
{
    return X86_64_ROOT_SNAPSHOT_BANK_START+bank*X86_64_ROOT_SNAPSHOT_SECTORS;
}

/* Generation parity binds each record to its own fixed bank. Hashes detect
 * accidental damage or torn writes, not an adversarial disk. */
static u32 decode(const u8 *bytes,u32 bank,struct record *r)
{
    u8 digest[32];
    u64 generation=0;
    if (!equal(bytes,magic,8) || !hash(bytes,480,digest) ||
        !equal(digest,bytes+480,32)) return 0;
    for (u32 i=0;i<8;++i) generation |= (u64)bytes[8+i]<<(8*i);
    if (!generation || ((generation-1)&1U)!=bank) return 0;
    for (u32 i=48;i<480;++i) if (bytes[i]) return 0;
    r->generation=generation;
    copy(r->digest,bytes+16,32);
    return 1;
}
static u32 encode(u8 *bytes,u64 generation,const u8 *digest)
{
    for (u32 i=0;i<512;++i) bytes[i]=0;
    copy(bytes,magic,8);
    for (u32 i=0;i<8;++i) bytes[8+i]=(u8)(generation>>(8*i));
    copy(bytes+16,digest,32);
    return hash(bytes,480,bytes+480);
}

/* 0 = I/O failure; 1 = complete and verified; 2 = digest mismatch.
 * A failed read is not treated as an empty/corrupt record. */
static u32 verify_bank(const struct x86_64_root_snapshot_io *io,u32 bank,
                       const u8 *expected,u8 *image)
{
    struct x86_64_update_hash h;
    u8 sector[512], digest[32];
    x86_64_update_hash_init(&h);
    for (u64 i=0;i<X86_64_ROOT_SNAPSHOT_SECTORS;++i) {
        if (!io->read_uncached(io->context,bank_start(bank)+i,sector) ||
            !x86_64_update_hash_append(&h,sector,sizeof(sector))) return 0;
        if (image) copy(image+i*512,sector,512);
    }
    if (!x86_64_update_hash_finish(&h,digest)) return 0;
    return equal(digest,expected,32)?1:2;
}

/* 0 = I/O failure/inconsistent headers; 1 = committed snapshot; 2 = no
 * valid snapshot. A corrupt newest bank may fall back to the older one. */
static u32 select_snapshot(const struct x86_64_root_snapshot_io *io,u8 *image,u64 *generation)
{
    struct record records[2];
    u32 valid[2];
    u8 sector[512];
    for (u32 i=0;i<2;++i) {
        if (!io->read_uncached(io->context,i,sector)) return 0;
        valid[i]=decode(sector,i,&records[i]);
    }
    if (!valid[0] && !valid[1]) return 2;
    u32 newest=valid[1] && (!valid[0] || records[1].generation>records[0].generation)?1:0;
    u32 older=1-newest;
    if (valid[older] && records[newest].generation-records[older].generation!=1) return 0;
    for (u32 attempt=0;attempt<2;++attempt) {
        u32 bank=attempt?older:newest;
        if (!valid[bank]) continue;
        u32 result=verify_bank(io,bank,records[bank].digest,image);
        if (!result) return 0;
        if (result==1) {
            *generation=records[bank].generation;
            return 1;
        }
    }
    return 2;
}

u32 x86_64_root_snapshot_load(const struct x86_64_root_snapshot_io *io,
                              u8 *image,u64 *generation)
{
    if (!valid_io(io) || !image || !generation) return 0;
    *generation=0;
    return select_snapshot(io,image,generation)==1;
}

u32 x86_64_root_snapshot_commit(const struct x86_64_root_snapshot_io *io,
                                const u8 *image,u64 expected_generation)
{
    u64 actual=0;
    u8 digest[32],sector[512],readback[512];
    if (!valid_io(io) || !io->write || !io->flush || !image ||
        expected_generation==~0ULL) return 0;
    u32 result=select_snapshot(io,0,&actual);
    if (expected_generation==0) {
        if (result!=2) return 0;
        /* Never initialize over arbitrary or partially provisioned data. */
        for (u64 i=0;i<X86_64_ROOT_SNAPSHOT_REGION_SECTORS;++i) {
            if (!io->read_uncached(io->context,i,sector)) return 0;
            for (u32 j=0;j<512;++j) if (sector[j]) return 0;
        }
    } else if (result!=1 || actual!=expected_generation) return 0;
    if (!hash(image,X86_64_ROOT_SNAPSHOT_BYTES,digest) ||
        !io->flush(io->context)) return 0;
    u64 next=expected_generation+1;
    u32 bank=(u32)((next-1)&1U);
    for (u64 i=0;i<X86_64_ROOT_SNAPSHOT_SECTORS;++i)
        if (!io->write(io->context,bank_start(bank)+i,image+i*512)) return 0;
    if (!io->flush(io->context) || verify_bank(io,bank,digest,0)!=1 ||
        !encode(sector,next,digest)) return 0;
    /* Publish only after the inactive bank is durable and verified. */
    if (!io->write(io->context,bank,sector) || !io->flush(io->context) ||
        !io->read_uncached(io->context,bank,readback) ||
        !equal(sector,readback,512)) return 0;
    return 1;
}
