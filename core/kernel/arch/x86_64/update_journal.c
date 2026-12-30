#include "update_journal.h"

#define MAX_NUMBER 0x7fffffffffffffffULL
#define CHECKSUM_OFFSET 508U
static const u8 magic[8] = {'L','I','A','M','U','P','D','1'};

static u32 equal(const u8 *a, const u8 *b, usize size)
{
    for (usize i=0; i<size; ++i) if (a[i]!=b[i]) return 0;
    return 1;
}
static u32 zero(const u8 *a, usize size)
{
    for (usize i=0; i<size; ++i) if (a[i]) return 0;
    return 1;
}
static u64 get64(const u8 *p)
{
    u64 result=0;
    for (u32 i=0; i<8; ++i) result |= (u64)p[i] << (8*i);
    return result;
}
static void put64(u8 *p, u64 v)
{
    for (u32 i=0; i<8; ++i) p[i]=(u8)(v>>(8*i));
}
static u32 get32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1]<<8) | ((u32)p[2]<<16) | ((u32)p[3]<<24);
}
static void put32(u8 *p, u32 v)
{
    for (u32 i=0; i<4; ++i) p[i]=(u8)(v>>(8*i));
}
static void copy(u8 *dst, const u8 *src, usize size)
{
    for (usize i=0; i<size; ++i) dst[i]=src[i];
}
static void clear_record(struct x86_64_update_record *r)
{
    r->sequence=0; r->size=0;
    for (u32 i=0; i<32; ++i) r->sha256[i]=0;
}
static void copy_record(struct x86_64_update_record *to, const struct x86_64_update_record *from)
{
    to->sequence=from->sequence; to->size=from->size;
    copy(to->sha256,from->sha256,32);
}
static u32 empty_record(const struct x86_64_update_record *r)
{
    return !r->sequence && !r->size && zero(r->sha256,32);
}
static u32 valid_record(const struct x86_64_update_record *r)
{
    return r && r->sequence && r->sequence<=MAX_NUMBER && r->size &&
           r->size<=X86_64_UPDATE_MAX_PAYLOAD;
}
static u32 valid(const struct x86_64_update_journal *s)
{
    if (!s || !s->generation || s->generation>MAX_NUMBER ||
        s->highest_sequence>MAX_NUMBER || s->phase>X86_64_UPDATE_ATTEMPTED) return 0;
    if (s->active_slot==X86_64_UPDATE_SLOT_NONE)
        return s->generation==1 && !s->highest_sequence && !s->phase &&
               empty_record(&s->confirmed) && empty_record(&s->trial);
    if (s->generation<2 || s->active_slot>1 || !valid_record(&s->confirmed) ||
        s->confirmed.sequence>s->highest_sequence) return 0;
    if (s->phase==X86_64_UPDATE_IDLE) return empty_record(&s->trial);
    return valid_record(&s->trial) && s->trial.sequence>s->confirmed.sequence &&
           s->trial.sequence==s->highest_sequence;
}
u32 x86_64_update_journal_initial(struct x86_64_update_journal *s)
{
    if (!s) return 0;
    s->generation=1; s->highest_sequence=0; s->active_slot=X86_64_UPDATE_SLOT_NONE;
    s->phase=X86_64_UPDATE_IDLE;
    clear_record(&s->confirmed); clear_record(&s->trial);
    return 1;
}
static void put_record(u8 *p, const struct x86_64_update_record *r)
{
    put64(p,r->sequence); put64(p+8,r->size); copy(p+16,r->sha256,32);
}
static void get_record(const u8 *p, struct x86_64_update_record *r)
{
    r->sequence=get64(p); r->size=get64(p+8); copy(r->sha256,p+16,32);
}
u32 x86_64_update_journal_encode(const struct x86_64_update_journal *s, u8 *out)
{
    if (!out || !valid(s)) return 0;
    for (u32 i=0; i<X86_64_BLOCK_SECTOR_SIZE; ++i) out[i]=0;
    copy(out,magic,8);
    put64(out+8,s->generation); put64(out+16,s->highest_sequence);
    out[24]=(u8)s->active_slot; out[25]=(u8)s->phase;
    put_record(out+32,&s->confirmed); put_record(out+80,&s->trial);
    put32(out+CHECKSUM_OFFSET,x86_64_gpt_crc32(out,CHECKSUM_OFFSET));
    return 1;
}
u32 x86_64_update_journal_decode(const u8 *p, struct x86_64_update_journal *s)
{
    struct x86_64_update_journal tmp;
    if (!p || !s || !equal(p,magic,8) ||
        !zero(p+26,6) || !zero(p+128,CHECKSUM_OFFSET-128) ||
        get32(p+CHECKSUM_OFFSET)!=x86_64_gpt_crc32(p,CHECKSUM_OFFSET)) return 0;
    tmp.generation=get64(p+8); tmp.highest_sequence=get64(p+16);
    tmp.active_slot=p[24]; tmp.phase=p[25];
    get_record(p+32,&tmp.confirmed); get_record(p+80,&tmp.trial);
    if (!valid(&tmp)) return 0;
    s->generation=tmp.generation; s->highest_sequence=tmp.highest_sequence;
    s->active_slot=tmp.active_slot; s->phase=tmp.phase;
    copy_record(&s->confirmed,&tmp.confirmed); copy_record(&s->trial,&tmp.trial);
    return 1;
}
static u32 same_record(const struct x86_64_update_record *a,
                       const struct x86_64_update_record *b)
{
    return a->sequence==b->sequence && a->size==b->size && equal(a->sha256,b->sha256,32);
}

/* Check lawful adjacent commits as well as checksums and monotonic counters. */
static u32 follows(const struct x86_64_update_journal *old,
                   const struct x86_64_update_journal *next)
{
    if (next->generation-old->generation!=1 || next->highest_sequence<old->highest_sequence)
        return 0;
    if (old->active_slot==X86_64_UPDATE_SLOT_NONE)
        return next->active_slot==0 && next->phase==X86_64_UPDATE_IDLE &&
               next->highest_sequence==next->confirmed.sequence;
    if (old->phase==X86_64_UPDATE_ATTEMPTED && next->phase==X86_64_UPDATE_IDLE &&
        next->active_slot==1-old->active_slot)
        return same_record(&old->trial,&next->confirmed) &&
               old->highest_sequence==next->highest_sequence;
    if (next->active_slot!=old->active_slot || !same_record(&old->confirmed,&next->confirmed))
        return 0;
    if (old->phase==X86_64_UPDATE_IDLE)
        return next->phase==X86_64_UPDATE_STAGED && next->highest_sequence>old->highest_sequence;
    if (next->highest_sequence!=old->highest_sequence) return 0;
    if (next->phase==X86_64_UPDATE_IDLE) return 1; /* rollback */
    return old->phase==X86_64_UPDATE_STAGED && next->phase==X86_64_UPDATE_ATTEMPTED &&
           same_record(&old->trial,&next->trial);
}

u32 x86_64_update_journal_select(const u8 *a, const u8 *b,
                                 struct x86_64_update_journal *s, u32 *which)
{
    struct x86_64_update_journal sa,sb;
    if (!a || !b || !s || !which) return 0;
    u32 va=x86_64_update_journal_decode(a,&sa), vb=x86_64_update_journal_decode(b,&sb);
    /* Uninitialized space is not a valid record. Two valid unequal records
     * must be adjacent commits with a nondecreasing high-water sequence. */
    if (!va && !vb) return 0;
    if (va && vb) {
        if (sa.generation==sb.generation) {
            if (!equal(a,b,X86_64_BLOCK_SECTOR_SIZE)) return 0;
        } else if (sa.generation>sb.generation) {
            if (!follows(&sb,&sa)) return 0;
        } else if (!follows(&sa,&sb)) return 0;
    }
    u32 index=vb && (!va || sb.generation>sa.generation);
    if (!x86_64_update_journal_decode(index?b:a,s)) return 0;
    *which=index;
    return 1;
}
u32 x86_64_update_slot_lba(u32 slot, u64 sector, u64 *out)
{
    if (!out || slot>1 || sector>=X86_64_UPDATE_SLOT_SECTORS) return 0;
    *out=X86_64_UPDATE_CONTROL_SECTORS + slot*(u64)X86_64_UPDATE_SLOT_SECTORS + sector;
    return 1;
}
static u32 advanceable(const struct x86_64_update_journal *s)
{
    return valid(s) && s->generation<MAX_NUMBER;
}
u32 x86_64_update_journal_enroll(struct x86_64_update_journal *s,
                                const struct x86_64_update_record *r)
{
    if (!advanceable(s) || s->active_slot!=X86_64_UPDATE_SLOT_NONE || !valid_record(r)) return 0;
    copy_record(&s->confirmed,r); s->highest_sequence=r->sequence;
    s->active_slot=0; ++s->generation;
    return 1;
}
u32 x86_64_update_journal_stage(struct x86_64_update_journal *s,
                               const struct x86_64_update_record *r)
{
    if (!advanceable(s) || s->active_slot>1 || s->phase!=X86_64_UPDATE_IDLE ||
        !valid_record(r) || r->sequence<=s->highest_sequence) return 0;
    copy_record(&s->trial,r); s->highest_sequence=r->sequence;
    s->phase=X86_64_UPDATE_STAGED; ++s->generation;
    return 1;
}
u32 x86_64_update_journal_attempt(struct x86_64_update_journal *s, u32 *slot)
{
    if (!slot || !advanceable(s) || s->phase!=X86_64_UPDATE_STAGED) return 0;
    *slot=1-s->active_slot; s->phase=X86_64_UPDATE_ATTEMPTED; ++s->generation;
    return 1;
}
u32 x86_64_update_journal_confirm(struct x86_64_update_journal *s, u32 slot,
                                 const struct x86_64_update_record *r)
{
    if (!advanceable(s) || s->phase!=X86_64_UPDATE_ATTEMPTED ||
        slot!=1-s->active_slot || !valid_record(r) ||
        s->trial.sequence!=r->sequence || s->trial.size!=r->size ||
        !equal(s->trial.sha256,r->sha256,32)) return 0;
    copy_record(&s->confirmed,&s->trial); clear_record(&s->trial);
    s->active_slot=slot; s->phase=X86_64_UPDATE_IDLE; ++s->generation;
    return 1;
}
u32 x86_64_update_journal_rollback(struct x86_64_update_journal *s)
{
    if (!advanceable(s) || s->phase==X86_64_UPDATE_IDLE) return 0;
    clear_record(&s->trial); s->phase=X86_64_UPDATE_IDLE; ++s->generation;
    return 1;
}
u32 x86_64_update_journal_selftest(void)
{
    struct x86_64_update_journal s,recovered;
    struct x86_64_update_record r;
    u8 a[512], b[512];
    u32 slot, index;
    clear_record(&r); r.sequence=1; r.size=1; r.sha256[0]=1;
    if (!x86_64_update_journal_initial(&s) ||
        !x86_64_update_journal_encode(&s,a) ||
        !x86_64_update_journal_enroll(&s,&r) ||
        !x86_64_update_journal_encode(&s,b) ||
        !x86_64_update_journal_select(a,b,&recovered,&index) || index!=1 ||
        recovered.confirmed.sequence!=1) return 0;
    r.sequence=2;
    if (!x86_64_update_journal_stage(&s,&r) ||
        !x86_64_update_journal_attempt(&s,&slot) || slot!=1 ||
        !x86_64_update_journal_rollback(&s) ||
        x86_64_update_journal_stage(&s,&r) || s.active_slot!=0) return 0;
    r.sequence=3;
    return x86_64_update_journal_stage(&s,&r) &&
           x86_64_update_journal_attempt(&s,&slot) &&
           x86_64_update_journal_confirm(&s,slot,&r) &&
           s.active_slot==1 && s.highest_sequence==3;
}
