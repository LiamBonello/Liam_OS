#include "update_manifest.h"

#define MAX_SEQUENCE 0x7fffffffffffffffULL
#define MAX_VALIDITY (30ULL * 24ULL * 60ULL * 60ULL)

struct cursor { const u8 *p; usize left; };

static u32 literal(struct cursor *c, const char *s)
{
    while (*s) {
        if (!c->left || *c->p != (u8)*s++) return 0;
        ++c->p;
        --c->left;
    }
    return 1;
}

static u32 decimal(struct cursor *c, u64 max, u64 *out)
{
    u64 n = 0;
    if (!c->left || *c->p < '1' || *c->p > '9') return 0;
    while (c->left && *c->p >= '0' && *c->p <= '9') {
        u64 digit = *c->p - '0';
        if (n > (max - digit) / 10) return 0;
        n = n * 10 + digit;
        ++c->p;
        --c->left;
    }
    *out = n;
    return 1;
}

static u32 hex_digit(u8 ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10U;
    return 16;
}

static u32 hex_bytes(struct cursor *c, u8 *out, usize count)
{
    if (c->left < 2 * count) return 0;
    for (usize i = 0; i < count; ++i) {
        u32 a = hex_digit(c->p[0]), b = hex_digit(c->p[1]);
        if (a > 15 || b > 15) return 0;
        out[i] = (u8)((a << 4) | b);
        c->p += 2;
        c->left -= 2;
    }
    return 1;
}

u32 x86_64_update_parse_manifest(const u8 *bytes, usize length,
                                 struct x86_64_update_manifest *out)
{
    struct cursor c = { bytes, length };
    struct x86_64_update_manifest parsed;
    if (!bytes || !out || !length || length > X86_64_UPDATE_MAX_METADATA) return 0;
    if (!literal(&c, "{\"architecture\":\"x86_64\",\"channel\":\"experimental\",\"expires_at\":") ||
        !decimal(&c, MAX_SEQUENCE, &parsed.expires_at) ||
        !literal(&c, ",\"issued_at\":") ||
        !decimal(&c, MAX_SEQUENCE, &parsed.issued_at) ||
        !literal(&c, ",\"kind\":\"kernel-elf\",\"product\":\"Liam_OS\",\"schema\":1,\"sequence\":") ||
        !decimal(&c, MAX_SEQUENCE, &parsed.sequence) ||
        !literal(&c, ",\"sha256\":\"") || !hex_bytes(&c, parsed.sha256, 32) ||
        !literal(&c, "\",\"size\":") || !decimal(&c, X86_64_UPDATE_MAX_PAYLOAD, &parsed.size) ||
        !literal(&c, ",\"source_commit\":\"") || !hex_bytes(&c, parsed.source_commit, 20) ||
        !literal(&c, "\"}\n") || c.left) return 0;
    if (parsed.expires_at <= parsed.issued_at ||
        parsed.expires_at - parsed.issued_at > MAX_VALIDITY) return 0;
    out->sequence = parsed.sequence;
    out->issued_at = parsed.issued_at;
    out->expires_at = parsed.expires_at;
    out->size = parsed.size;
    for (usize i = 0; i < 32; ++i) out->sha256[i] = parsed.sha256[i];
    for (usize i = 0; i < 20; ++i) out->source_commit[i] = parsed.source_commit[i];
    return 1;
}

u32 x86_64_update_freshness(const struct x86_64_update_manifest *m, u64 now, u64 highest)
{
    return m && m->sequence > highest && m->sequence <= MAX_SEQUENCE &&
           m->issued_at && m->expires_at <= MAX_SEQUENCE &&
           m->issued_at <= now && now < m->expires_at &&
           m->expires_at - m->issued_at <= MAX_VALIDITY;
}

/* SHA-256 compression (FIPS 180-4). The caller bounds payload length to 32 MiB.
 * No allocations, floating point, platform crypto or external OS dependencies. */
static const u32 round_constants[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};

static u32 rotr(u32 x, u32 n) { return (x >> n) | (x << (32 - n)); }

static void compress(u32 h[8], const u8 block[64])
{
    u32 w[64];
    for (u32 i = 0; i < 16; ++i) {
        const u8 *p = block + 4*i;
        w[i] = ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3];
    }
    for (u32 i = 16; i < 64; ++i) {
        u32 x = w[i-15], y = w[i-2];
        w[i] = w[i-16] + (rotr(x,7)^rotr(x,18)^(x>>3)) + w[i-7] +
               (rotr(y,17)^rotr(y,19)^(y>>10));
    }
    u32 a=h[0], b=h[1], c=h[2], d=h[3], e=h[4], f=h[5], g=h[6], z=h[7];
    for (u32 i = 0; i < 64; ++i) {
        u32 t1=z+(rotr(e,6)^rotr(e,11)^rotr(e,25))+((e&f)^((~e)&g))+round_constants[i]+w[i];
        u32 t2=(rotr(a,2)^rotr(a,13)^rotr(a,22))+((a&b)^(a&c)^(b&c));
        z=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
    }
    h[0]+=a; h[1]+=b; h[2]+=c; h[3]+=d;
    h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=z;
}

void x86_64_update_hash_init(struct x86_64_update_hash *hash)
{
    if (!hash) return;
    hash->h[0]=0x6a09e667; hash->h[1]=0xbb67ae85; hash->h[2]=0x3c6ef372; hash->h[3]=0xa54ff53a;
    hash->h[4]=0x510e527f; hash->h[5]=0x9b05688c; hash->h[6]=0x1f83d9ab; hash->h[7]=0x5be0cd19;
    hash->length=0;
    hash->finished=0;
    for (u32 i=0; i<64; ++i) hash->tail[i]=0;
}

u32 x86_64_update_hash_append(struct x86_64_update_hash *hash, const u8 *bytes, usize length)
{
    if (!hash || hash->finished || (!bytes && length) ||
        hash->length>X86_64_UPDATE_MAX_PAYLOAD ||
        length>X86_64_UPDATE_MAX_PAYLOAD-hash->length) return 0;
    usize used=hash->length%64;
    hash->length+=length;
    if (used) {
        while (used<64 && length) {
            hash->tail[used++]=*bytes++;
            --length;
        }
        if (used<64) return 1;
        compress(hash->h,hash->tail);
    }
    while (length>=64) {
        compress(hash->h,bytes);
        bytes+=64;
        length-=64;
    }
    for (usize i=0; i<length; ++i) hash->tail[i]=bytes[i];
    return 1;
}

u32 x86_64_update_hash_finish(struct x86_64_update_hash *hash, u8 *digest)
{
    if (!hash || !digest || hash->finished || !hash->length ||
        hash->length>X86_64_UPDATE_MAX_PAYLOAD) return 0;
    usize used=hash->length%64;
    hash->tail[used++]=0x80;
    for (usize i=used; i<64; ++i) hash->tail[i]=0;
    if (used>56) {
        compress(hash->h,hash->tail);
        for (usize i=0; i<64; ++i) hash->tail[i]=0;
    }
    u64 bits=hash->length*8;
    for (u32 i=0; i<8; ++i) hash->tail[63-i]=(u8)(bits>>(8*i));
    compress(hash->h,hash->tail);
    for (u32 i=0; i<32; ++i) digest[i]=(u8)(hash->h[i/4]>>(24-8*(i%4)));
    hash->finished=1;
    return 1;
}

u32 x86_64_update_payload_matches(const struct x86_64_update_manifest *m,
                                  const u8 *payload, usize length)
{
    struct x86_64_update_hash hash;
    u8 digest[32];
    if (!m || !payload || !length || length!=m->size) return 0;
    x86_64_update_hash_init(&hash);
    if (!x86_64_update_hash_append(&hash,payload,length) ||
        !x86_64_update_hash_finish(&hash,digest)) return 0;
    u32 difference=0;
    for (u32 i=0; i<32; ++i) difference |= digest[i]^m->sha256[i];
    return difference==0;
}

u32 x86_64_update_selftest(void)
{
    static const u8 metadata[] =
        "{\"architecture\":\"x86_64\",\"channel\":\"experimental\",\"expires_at\":200,"
        "\"issued_at\":100,\"kind\":\"kernel-elf\",\"product\":\"Liam_OS\",\"schema\":1,"
        "\"sequence\":2,\"sha256\":\"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\","
        "\"size\":3,\"source_commit\":\"0123456789abcdef0123456789abcdef01234567\"}\n";
    struct x86_64_update_manifest m;
    return x86_64_update_parse_manifest(metadata, sizeof(metadata)-1, &m) &&
           x86_64_update_freshness(&m, 100, 1) &&
           !x86_64_update_freshness(&m, 200, 1) &&
           !x86_64_update_freshness(&m, 100, 2) &&
           x86_64_update_payload_matches(&m, (const u8 *)"abc", 3) &&
           !x86_64_update_payload_matches(&m, (const u8 *)"abd", 3) &&
           !x86_64_update_parse_manifest(metadata, sizeof(metadata)-2, &m);
}
