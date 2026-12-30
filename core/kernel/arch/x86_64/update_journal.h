#ifndef LIAM_OS_X86_64_UPDATE_JOURNAL_H
#define LIAM_OS_X86_64_UPDATE_JOURNAL_H

#include "update_manifest.h"
#include "gpt.h"

/* Experimental on-disk layout: 1 MiB control area, two 32 MiB slots. */
#define X86_64_UPDATE_REGION_TYPE_GUID "90f3c598-5029-4c9f-b224-8acae25006ce"
#define X86_64_UPDATE_CONTROL_SECTORS 2048ULL
#define X86_64_UPDATE_SLOT_SECTORS (X86_64_UPDATE_MAX_PAYLOAD / X86_64_BLOCK_SECTOR_SIZE)
#define X86_64_UPDATE_REGION_SECTORS (X86_64_UPDATE_CONTROL_SECTORS + 2ULL * X86_64_UPDATE_SLOT_SECTORS)
#define X86_64_UPDATE_SLOT_NONE 2U
#define X86_64_UPDATE_IDLE 0U
#define X86_64_UPDATE_STAGED 1U
#define X86_64_UPDATE_ATTEMPTED 2U

struct x86_64_update_record {
    u64 sequence, size;
    u8 sha256[32];
};

struct x86_64_update_journal {
    u64 generation, highest_sequence;
    u32 active_slot, phase;
    struct x86_64_update_record confirmed, trial;
};

/* CRC is only accidental-corruption detection, never a signature. */
u32 x86_64_update_journal_initial(struct x86_64_update_journal *state);
u32 x86_64_update_journal_encode(const struct x86_64_update_journal *state, u8 *sector);
u32 x86_64_update_journal_decode(const u8 *sector, struct x86_64_update_journal *state);
/* Read two sectors from a validated region; select newest consistent record.
 * Recovery from a torn write is not adversarial replay protection. */
u32 x86_64_update_journal_select(const u8 *a, const u8 *b,
                                 struct x86_64_update_journal *state, u32 *record_index);
u32 x86_64_update_slot_lba(u32 slot, u64 slot_sector, u64 *relative_lba);

/* Policy only: requires external signature/identity verification, durable
 * inactive-slot payload storage, and protected sequence before invocation.
 * No disk I/O or authorization: callers must persist the resulting journal
 * to the OTHER record, flush, and independently verify it before booting. */
u32 x86_64_update_journal_enroll(struct x86_64_update_journal *state,
                                const struct x86_64_update_record *baseline);
u32 x86_64_update_journal_stage(struct x86_64_update_journal *state,
                               const struct x86_64_update_record *verified);
u32 x86_64_update_journal_attempt(struct x86_64_update_journal *state, u32 *slot);
u32 x86_64_update_journal_confirm(struct x86_64_update_journal *state, u32 slot,
                                 const struct x86_64_update_record *running);
u32 x86_64_update_journal_rollback(struct x86_64_update_journal *state);
u32 x86_64_update_journal_selftest(void);
#endif
