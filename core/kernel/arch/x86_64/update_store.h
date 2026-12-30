#ifndef LIAM_OS_X86_64_UPDATE_STORE_H
#define LIAM_OS_X86_64_UPDATE_STORE_H
#include "update_journal.h"

/* PRIVATE experimental transaction engine. It has no physical-device binding,
 * syscall or external update API. A future caller MUST exclusively hold a
 * verified bounded partition, authenticate metadata with a pinned trust root,
 * protect the sequence externally, supply trusted time/actual boot identity,
 * and guarantee flush + uncached readback semantics. All current callers are
 * disposable RAM/regular-file tests and explicitly marked VM fixtures.
 * Never call it on a live or laptop disk. */
struct x86_64_update_io {
    void *context;
    u64 sector_count;
    x86_64_block_read_sector_fn read_uncached;
    x86_64_block_write_sector_fn write;
    u32 (*flush)(void *context);
};

struct x86_64_update_source {
    void *context;
    u32 (*read)(void *context, u64 offset, u8 *bytes, u32 count);
};

/* Return 1 only when all required writes/flush/readbacks succeeded.
 * Any failure is potentially ambiguous once writes have started: stop,
 * recover/reopen the durable backend and inspect, never assume no change.
 * No concurrent calls or mutable source/record aliases are allowed. */
u32 x86_64_update_store_inspect(const struct x86_64_update_io *io,
                               struct x86_64_update_journal *state);
u32 x86_64_update_store_enroll(const struct x86_64_update_io *io,
                              const struct x86_64_update_record *trusted_baseline,
                              const struct x86_64_update_source *source);
u32 x86_64_update_store_stage(const struct x86_64_update_io *io,
                             const struct x86_64_update_manifest *authenticated_manifest,
                             const struct x86_64_update_source *source,
                             u64 trusted_now, u64 protected_sequence);
/* Test-only boot selection. Returns a slot only after successful integrity
 * checks and durable consumption/rollback of any trial. Not a bootloader. */
u32 x86_64_update_store_select(const struct x86_64_update_io *io,
                              u32 *slot, struct x86_64_update_record *record);
u32 x86_64_update_store_confirm(const struct x86_64_update_io *io, u32 slot,
                               const struct x86_64_update_record *trusted_running);
/* Destructive test lifecycle, only for isolated blank test fixtures. */
u32 x86_64_update_store_fixture_test(const struct x86_64_update_io *io);
u32 x86_64_update_store_selftest(void);
#endif
