#ifndef LIAM_OS_X86_64_UPDATE_MANIFEST_H
#define LIAM_OS_X86_64_UPDATE_MANIFEST_H
#include "types.h"

#define X86_64_UPDATE_MAX_METADATA 4096U
#define X86_64_UPDATE_MAX_PAYLOAD (32U * 1024U * 1024U)

struct x86_64_update_manifest {
    u64 sequence, issued_at, expires_at, size;
    u8 sha256[32];
    u8 source_commit[20];
};

/* Untrusted metadata, exact canonical bytes used by the host lab.
 * Neither parsing nor a matching digest establishes authenticity.
 * A future verifier must authenticate the exact bytes with a pinned key. */
u32 x86_64_update_parse_manifest(const u8 *bytes, usize length,
                                 struct x86_64_update_manifest *out);
/* Requires a trusted clock and persisted high-water sequence from the caller. */
u32 x86_64_update_freshness(const struct x86_64_update_manifest *manifest,
                           u64 now, u64 highest_sequence);
/* Pure, read-only integrity check; never authorizes an installation. */
u32 x86_64_update_payload_matches(const struct x86_64_update_manifest *manifest,
                                  const u8 *payload, usize length);
u32 x86_64_update_selftest(void);
#endif
