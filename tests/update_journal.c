#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "update_journal.h"

#define SECTOR X86_64_BLOCK_SECTOR_SIZE

static void crc(u8 *sector)
{
    u32 value=x86_64_gpt_crc32(sector,508);
    for (u32 i=0; i<4; ++i) sector[508+i]=(u8)(value>>(8*i));
}
static struct x86_64_update_record release(u64 sequence)
{
    struct x86_64_update_record r={0};
    r.sequence=sequence;
    r.size=123;
    r.sha256[0]=(u8)sequence;
    return r;
}

static void test_lifecycle(void)
{
    struct x86_64_update_journal s,readback;
    struct x86_64_update_record r=release(1);
    u8 sectors[2][SECTOR]={{0}};
    u32 index,slot;
    assert(x86_64_update_journal_initial(&s));
    assert(!x86_64_update_journal_stage(&s,&r));
    assert(x86_64_update_journal_encode(&s,sectors[0]));
    assert(x86_64_update_journal_select(sectors[0],sectors[1],&readback,&index));
    assert(index==0 && readback.active_slot==X86_64_UPDATE_SLOT_NONE);
    assert(x86_64_update_journal_enroll(&s,&r));
    assert(!x86_64_update_journal_enroll(&s,&r));
    assert(x86_64_update_journal_encode(&s,sectors[1]));
    assert(x86_64_update_journal_select(sectors[0],sectors[1],&readback,&index) && index==1);
    r=release(2);
    assert(x86_64_update_journal_stage(&s,&r));
    assert(!x86_64_update_journal_stage(&s,&r));
    assert(!x86_64_update_journal_confirm(&s,1,&r));
    assert(x86_64_update_journal_encode(&s,sectors[0]));
    assert(x86_64_update_journal_select(sectors[0],sectors[1],&readback,&index) && index==0);
    assert(x86_64_update_journal_attempt(&s,&slot) && slot==1);
    assert(!x86_64_update_journal_attempt(&s,&slot));
    assert(x86_64_update_journal_encode(&s,sectors[1]));
    assert(x86_64_update_journal_select(sectors[0],sectors[1],&readback,&index) && index==1);
    struct x86_64_update_record wrong=r;
    wrong.sha256[1]^=1;
    assert(!x86_64_update_journal_confirm(&s,slot,&wrong));
    assert(!x86_64_update_journal_confirm(&s,0,&r));
    assert(x86_64_update_journal_rollback(&s));
    assert(x86_64_update_journal_encode(&s,sectors[0]));
    assert(x86_64_update_journal_select(sectors[0],sectors[1],&readback,&index) && index==0);
    assert(s.active_slot==0 && s.confirmed.sequence==1 && s.highest_sequence==2);
    assert(!x86_64_update_journal_stage(&s,&r));
    r=release(3);
    assert(x86_64_update_journal_stage(&s,&r));
    assert(x86_64_update_journal_encode(&s,sectors[1]));
    assert(x86_64_update_journal_attempt(&s,&slot) && slot==1);
    assert(x86_64_update_journal_encode(&s,sectors[0]));
    assert(x86_64_update_journal_confirm(&s,slot,&r));
    assert(x86_64_update_journal_encode(&s,sectors[1]));
    assert(x86_64_update_journal_select(sectors[0],sectors[1],&readback,&index) && index==1);
    assert(readback.active_slot==1 && readback.confirmed.sequence==3);
    r=release(4);
    assert(x86_64_update_journal_stage(&s,&r));
    assert(x86_64_update_journal_attempt(&s,&slot) && slot==0);
}

static void test_corruption_and_power_loss(void)
{
    struct x86_64_update_journal s,out;
    struct x86_64_update_record r=release(1);
    u8 old[SECTOR], current[SECTOR], next[SECTOR], torn[SECTOR], blank[SECTOR]={0};
    u32 index;
    assert(x86_64_update_journal_initial(&s));
    assert(x86_64_update_journal_encode(&s,old));
    assert(x86_64_update_journal_enroll(&s,&r));
    assert(x86_64_update_journal_encode(&s,current));
    r=release(2);
    assert(x86_64_update_journal_stage(&s,&r));
    assert(x86_64_update_journal_encode(&s,next));
    /* Model each possible prefix of a torn sector overwrite. Current is
     * never overwritten. Only either the previous or intended state is read. */
    for (u32 prefix=0; prefix<=SECTOR; ++prefix) {
        memcpy(torn,old,SECTOR);
        memcpy(torn,next,prefix);
        assert(x86_64_update_journal_select(torn,current,&out,&index));
        assert(out.generation==2 || out.generation==3);
        if (out.generation==3) assert(out.phase==X86_64_UPDATE_STAGED && out.highest_sequence==2);
        else assert(out.confirmed.sequence==1);
    }
    assert(!x86_64_update_journal_select(blank,blank,&out,&index));
    assert(!x86_64_update_journal_select(old,next,&out,&index)); /* gap */
    memcpy(torn,next,SECTOR);
    torn[200]=1; crc(torn); /* reserved bytes, valid CRC */
    assert(!x86_64_update_journal_decode(torn,&out));
    memcpy(torn,next,SECTOR);
    torn[24]=2; crc(torn); /* invalid active state */
    assert(!x86_64_update_journal_decode(torn,&out));
    memcpy(torn,next,SECTOR);
    torn[48]^=1; crc(torn); /* impossible change to confirmed record */
    assert(!x86_64_update_journal_select(torn,current,&out,&index));
    memcpy(torn,next,SECTOR);
    torn[25]=X86_64_UPDATE_ATTEMPTED; crc(torn); /* skipped stage */
    assert(!x86_64_update_journal_select(torn,current,&out,&index));
    memcpy(torn,next,SECTOR);
    torn[96]^=1; crc(torn); /* conflicting equal generation */
    assert(!x86_64_update_journal_select(torn,next,&out,&index));
    memcpy(torn,next,SECTOR);
    torn[100]^=1; /* checksum mismatch, previous record recovered */
    assert(x86_64_update_journal_select(torn,current,&out,&index) && out.generation==2);
    s.generation=0x7fffffffffffffffULL;
    assert(!x86_64_update_journal_rollback(&s));
}

static void test_bounds(void)
{
    u64 lba;
    assert(x86_64_update_slot_lba(0,0,&lba) && lba==X86_64_UPDATE_CONTROL_SECTORS);
    assert(x86_64_update_slot_lba(0,X86_64_UPDATE_SLOT_SECTORS-1,&lba));
    assert(lba+1==X86_64_UPDATE_CONTROL_SECTORS+X86_64_UPDATE_SLOT_SECTORS);
    assert(x86_64_update_slot_lba(1,X86_64_UPDATE_SLOT_SECTORS-1,&lba) &&
           lba+1==X86_64_UPDATE_REGION_SECTORS);
    assert(!x86_64_update_slot_lba(2,0,&lba));
    assert(!x86_64_update_slot_lba(0,X86_64_UPDATE_SLOT_SECTORS,&lba));
    assert(!x86_64_update_slot_lba(0,~0ULL,&lba));
    assert(!x86_64_update_slot_lba(0,0,NULL));
}

int main(void)
{
    assert(x86_64_update_journal_selftest());
    test_lifecycle();
    test_corruption_and_power_loss();
    test_bounds();
    puts("PASS: native update journal lifecycle, 513 torn-write positions, record integrity and slot bounds");
    return 0;
}
