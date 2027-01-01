/* ==============================================================================
 * FILE:         cli/vault/shark_vault_argon2id.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * CODENAME:     ENSHARK
 * PROJECT:      enshark (.esk) — Deterministic Integer & Neural Compression Engine
 * MODULE:       Standalone RFC 7693 Blake2b & RFC 9106 Argon2id Key Derivation
 * VERSION:      v0.2.0
 * DATE:         2026-12-31
 *
 * DESCRIPTION:  100% dependency-free C99 implementation of Blake2b and Argon2id
 *               (version 0x13, RFC 9106 Sec. 3.1) using page-aligned locked RAM
 *               (4096B / 64B cache-line alignment) and SecureZeroMemory (§ 1, § 9).
 * ============================================================================== */

#define SHARK_VAULT_EXPORTS
#include "shark_vault.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#endif
#include <stdlib.h>
#include <string.h>

#ifdef _MSC_VER
  #define SHARK_ALIGN64 __declspec(align(64))
#else
  #define SHARK_ALIGN64 __attribute__((aligned(64)))
#endif

typedef struct {
    uint64_t h[8];
    uint64_t t[2];
    uint8_t  buf[128];
    size_t   buflen;
    size_t   outlen;
} Blake2bCtx;

typedef struct SHARK_ALIGN64 {
    uint64_t v[128]; /* 1024-byte Argon2 memory block aligned to 64-byte cache line */
} Argon2Block;

static const uint64_t B2B_IV[8] = {
    0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL, 0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
    0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL, 0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL
};

static const uint8_t B2B_SIGMA[12][16] = {
    {  0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15 },
    { 14, 10,  4,  8,  9, 15, 13,  6,  1, 12,  0,  2, 11,  7,  5,  3 },
    { 11,  8, 12,  0,  5,  2, 15, 13, 10, 14,  3,  6,  7,  1,  9,  4 },
    {  7,  9,  3,  1, 13, 12, 11, 14,  2,  6,  5, 10,  4,  0, 15,  8 },
    {  9,  0,  5,  7,  2,  4, 10, 15, 14,  1, 11, 12,  6,  8,  3, 13 },
    {  2, 12,  6, 10,  0, 11,  8,  3,  4, 13,  7,  5, 15, 14,  1,  9 },
    { 12,  5,  1, 15, 14, 13,  4, 10,  0,  7,  6,  3,  9,  2,  8, 11 },
    { 13, 11,  7, 14, 12,  1,  3,  9,  5,  0, 15,  4,  8,  6,  2, 10 },
    {  6, 15, 14,  9, 11,  3,  0,  8, 12,  2, 13,  7,  1,  4, 10,  5 },
    { 10,  2,  8,  4,  7,  6,  1,  5, 15, 11,  9, 14,  3, 12, 13,  0 },
    {  0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15 },
    { 14, 10,  4,  8,  9, 15, 13,  6,  1, 12,  0,  2, 11,  7,  5,  3 }
};

#define ROR64(x, n) (((x) >> (n)) | ((x) << (64U - (n))))

static uint64_t rd_le64(const uint8_t *p) {
    return  (uint64_t)p[0]         | ((uint64_t)p[1] <<  8U) | ((uint64_t)p[2] << 16U)

         | ((uint64_t)p[3] << 24U) | ((uint64_t)p[4] << 32U) | ((uint64_t)p[5] << 40U)
         | ((uint64_t)p[6] << 48U) | ((uint64_t)p[7] << 56U);
}

static void wr_le64(uint8_t *p, uint64_t v) {
    p[0] = (uint8_t)(v);        p[1] = (uint8_t)(v >>  8U); p[2] = (uint8_t)(v >> 16U);
    p[3] = (uint8_t)(v >> 24U); p[4] = (uint8_t)(v >> 32U); p[5] = (uint8_t)(v >> 40U);
    p[6] = (uint8_t)(v >> 48U); p[7] = (uint8_t)(v >> 56U);
}

static void wr_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v); p[1] = (uint8_t)(v >> 8U); p[2] = (uint8_t)(v >> 16U); p[3] = (uint8_t)(v >> 24U);
}

#define B2B_G(r, i, a, b, c, d) do { \
    a = a + b + m[B2B_SIGMA[r][2 * i + 0]]; d = ROR64(d ^ a, 32U); \
    c = c + d;                              b = ROR64(b ^ c, 24U); \
    a = a + b + m[B2B_SIGMA[r][2 * i + 1]]; d = ROR64(d ^ a, 16U); \
    c = c + d;                              b = ROR64(b ^ c, 63U); \
} while (0)

static void blake2b_compress(Blake2bCtx *S, const uint8_t block[128], bool last) {
    uint64_t m[16], v[16];
    for (size_t i = 0; i < 16U; ++i) m[i] = rd_le64(block + i * 8U);
    for (size_t i = 0; i < 8U; ++i) { v[i] = S->h[i]; v[i + 8U] = B2B_IV[i]; }
    v[12] ^= S->t[0];
    v[13] ^= S->t[1];
    if (last) v[14] = ~v[14];
    for (size_t r = 0; r < 12U; ++r) {
        B2B_G(r, 0, v[0], v[4], v[ 8], v[12]); B2B_G(r, 1, v[1], v[5], v[ 9], v[13]);
        B2B_G(r, 2, v[2], v[6], v[10], v[14]); B2B_G(r, 3, v[3], v[7], v[11], v[15]);
        B2B_G(r, 4, v[0], v[5], v[10], v[15]); B2B_G(r, 5, v[1], v[6], v[11], v[12]);
        B2B_G(r, 6, v[2], v[7], v[ 8], v[13]); B2B_G(r, 7, v[3], v[4], v[ 9], v[14]);
    }
    for (size_t i = 0; i < 8U; ++i) S->h[i] ^= v[i] ^ v[i + 8U];
    shark_vault_secure_zero(m, sizeof(m));
    shark_vault_secure_zero(v, sizeof(v));
}

static void blake2b_init(Blake2bCtx *S, size_t outlen) {
    memset(S, 0, sizeof(*S));
    for (size_t i = 0; i < 8U; ++i) S->h[i] = B2B_IV[i];
    S->h[0] ^= (0x01010000ULL ^ (uint64_t)outlen);
    S->outlen = outlen;
}

static void blake2b_update(Blake2bCtx *S, const void *in, size_t inlen) {
    if (in == NULL || inlen == 0U) return;
    const uint8_t *p = (const uint8_t *)in;
    if (S->buflen + inlen > 128U) {
        size_t fill = 128U - S->buflen;
        memcpy(S->buf + S->buflen, p, fill);
        S->t[0] += 128ULL;
        if (S->t[0] < 128ULL) S->t[1] += 1ULL;
        blake2b_compress(S, S->buf, false);
        p += fill; inlen -= fill; S->buflen = 0U;
        while (inlen > 128U) {
            S->t[0] += 128ULL;
            if (S->t[0] < 128ULL) S->t[1] += 1ULL;
            blake2b_compress(S, p, false);
            p += 128U; inlen -= 128U;
        }
    }
    memcpy(S->buf + S->buflen, p, inlen);
    S->buflen += inlen;
}

static void blake2b_final(Blake2bCtx *S, uint8_t *out) {
    S->t[0] += (uint64_t)S->buflen;
    if (S->t[0] < (uint64_t)S->buflen) S->t[1] += 1ULL;
    memset(S->buf + S->buflen, 0, 128U - S->buflen);
    blake2b_compress(S, S->buf, true);
    uint8_t full[64];
    for (size_t i = 0; i < 8U; ++i) wr_le64(full + i * 8U, S->h[i]);
    memcpy(out, full, S->outlen);
    shark_vault_secure_zero(full, sizeof(full));
    shark_vault_secure_zero(S, sizeof(*S));
}

static void blake2b_long(uint8_t *out, size_t outlen, const void *in, size_t inlen) {
    Blake2bCtx ctx;
    uint8_t len_b[4];
    wr_le32(len_b, (uint32_t)outlen);
    if (outlen <= 64U) {
        blake2b_init(&ctx, outlen);
        blake2b_update(&ctx, len_b, 4U);
        blake2b_update(&ctx, in, inlen);
        blake2b_final(&ctx, out);
        return;
    }
    uint8_t v_buf[64];
    blake2b_init(&ctx, 64U);
    blake2b_update(&ctx, len_b, 4U);
    blake2b_update(&ctx, in, inlen);
    blake2b_final(&ctx, v_buf);
    memcpy(out, v_buf, 32U);
    size_t pos = 32U;
    while (outlen - pos > 64U) {
        blake2b_init(&ctx, 64U);
        blake2b_update(&ctx, v_buf, 64U);
        blake2b_final(&ctx, v_buf);
        memcpy(out + pos, v_buf, 32U);
        pos += 32U;
    }
    blake2b_init(&ctx, outlen - pos);
    blake2b_update(&ctx, v_buf, 64U);
    blake2b_final(&ctx, out + pos);
    shark_vault_secure_zero(v_buf, sizeof(v_buf));
}

#define ARGON2_GB(a, b, c, d) do { \
    a += b + 2ULL * (uint64_t)(uint32_t)(a) * (uint64_t)(uint32_t)(b); d = ROR64(d ^ a, 32U); \
    c += d + 2ULL * (uint64_t)(uint32_t)(c) * (uint64_t)(uint32_t)(d); b = ROR64(b ^ c, 24U); \
    a += b + 2ULL * (uint64_t)(uint32_t)(a) * (uint64_t)(uint32_t)(b); d = ROR64(d ^ a, 16U); \
    c += d + 2ULL * (uint64_t)(uint32_t)(c) * (uint64_t)(uint32_t)(d); b = ROR64(b ^ c, 63U); \
} while (0)

#define ARGON2_P(v0,v1,v2,v3,v4,v5,v6,v7,v8,v9,v10,v11,v12,v13,v14,v15) do { \
    ARGON2_GB(v0,v4,v8,v12);  ARGON2_GB(v1,v5,v9,v13);  ARGON2_GB(v2,v6,v10,v14); ARGON2_GB(v3,v7,v11,v15); \
    ARGON2_GB(v0,v5,v10,v15); ARGON2_GB(v1,v6,v11,v12); ARGON2_GB(v2,v7,v8,v13);  ARGON2_GB(v3,v4,v9,v14); \
} while (0)

static void argon2_fill_block(const Argon2Block *prev, const Argon2Block *ref, Argon2Block *next, bool with_xor) {
    Argon2Block r, z;
    for (size_t i = 0; i < 128U; ++i) r.v[i] = ref->v[i] ^ prev->v[i];
    memcpy(&z, &r, sizeof(z));
    for (size_t i = 0; i < 8U; ++i) {
        size_t b = i * 16U;
        ARGON2_P(z.v[b+0],z.v[b+1],z.v[b+2],z.v[b+3],z.v[b+4],z.v[b+5],z.v[b+6],z.v[b+7],
                 z.v[b+8],z.v[b+9],z.v[b+10],z.v[b+11],z.v[b+12],z.v[b+13],z.v[b+14],z.v[b+15]);
    }
    for (size_t i = 0; i < 8U; ++i) {
        size_t b = i * 2U;
        ARGON2_P(z.v[b+0],z.v[b+1],z.v[b+16],z.v[b+17],z.v[b+32],z.v[b+33],z.v[b+48],z.v[b+49],
                 z.v[b+64],z.v[b+65],z.v[b+80],z.v[b+81],z.v[b+96],z.v[b+97],z.v[b+112],z.v[b+113]);
    }
    for (size_t i = 0; i < 128U; ++i) {
        uint64_t val = z.v[i] ^ r.v[i];
        next->v[i] = with_xor ? (next->v[i] ^ val) : val;
    }
    shark_vault_secure_zero(&r, sizeof(r));
    shark_vault_secure_zero(&z, sizeof(z));
}

static uint32_t argon2_index_alpha(uint32_t pass, uint32_t slice, uint32_t index, uint32_t seg_len, uint32_t lane_len, uint32_t pseudo_rand) {
    uint32_t ref_area_size;
    if (pass == 0U) {
        ref_area_size = (slice == 0U) ? (index - 1U) : (slice * seg_len + index - 1U);
    } else {
        ref_area_size = lane_len - seg_len + index - 1U;
    }
    uint64_t rel_pos = pseudo_rand;
    rel_pos = (rel_pos * rel_pos) >> 32U;
    rel_pos = (uint64_t)ref_area_size - 1ULL - (((uint64_t)ref_area_size * rel_pos) >> 32U);
    uint32_t start_pos = (pass != 0U && slice != 3U) ? ((slice + 1U) * seg_len) : 0U;
    return (uint32_t)(((uint64_t)start_pos + rel_pos) % (uint64_t)lane_len);
}

SHARK_VAULT_API int32_t shark_vault_argon2id_derive(
    const char *pw, size_t pw_len, const uint8_t salt[16],
    uint32_t t_cost, uint32_t m_cost_kib, uint8_t out_key[32])
{
    if (pw == NULL || salt == NULL || out_key == NULL || pw_len > 0xFFFFFFFFULL) return -1;
    if (t_cost < 1U || t_cost > 64U || m_cost_kib < 8U || m_cost_kib > 1048576U) return -2;

    /* RFC 9106 Sec. 3.1: m' = 4 * p * floor(m / (4 * p)) for p = 1 */
    uint32_t seg_len = m_cost_kib / 4U;
    uint32_t mem_blocks = seg_len * 4U;
    size_t mem_bytes = (size_t)mem_blocks * sizeof(Argon2Block);

#ifdef _WIN32
    Argon2Block *mem = (Argon2Block *)VirtualAlloc(NULL, mem_bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (mem != NULL) (void)VirtualLock(mem, mem_bytes);
#else
    Argon2Block *mem = NULL;
    void *raw_mem = NULL;
    if (posix_memalign(&raw_mem, 64U, mem_bytes) == 0 && raw_mem != NULL) {
        mem = (Argon2Block *)raw_mem;
        memset(mem, 0, mem_bytes);
        (void)mlock(mem, mem_bytes);
#if defined(MADV_DONTDUMP)
        (void)madvise(mem, mem_bytes, MADV_DONTDUMP);
#endif
    }
#endif
    if (mem == NULL) return -3;

    uint8_t hdr[40], h0[64], seed_in[72], blk_bytes[1024];
    wr_le32(hdr +  0U, 1U);                 /* parallelism p = 1 */
    wr_le32(hdr +  4U, 32U);                /* tag length T = 32 */
    wr_le32(hdr +  8U, m_cost_kib);         /* original memory parameter m */
    wr_le32(hdr + 12U, t_cost);             /* iterations t */
    wr_le32(hdr + 16U, 0x13U);              /* version 1.3 */
    wr_le32(hdr + 20U, 2U);                 /* Argon2id = 2 */
    wr_le32(hdr + 24U, (uint32_t)pw_len);
    wr_le32(hdr + 28U, 16U);                /* salt length = 16 */
    wr_le32(hdr + 32U, 0U);                 /* secret length = 0 */
    wr_le32(hdr + 36U, 0U);                 /* associated data length = 0 */

    Blake2bCtx bctx;
    blake2b_init(&bctx, 64U);
    blake2b_update(&bctx, hdr, 28U);
    blake2b_update(&bctx, pw, pw_len);
    blake2b_update(&bctx, hdr + 28U, 4U);
    blake2b_update(&bctx, salt, 16U);
    blake2b_update(&bctx, hdr + 32U, 8U);
    blake2b_final(&bctx, h0);

    memcpy(seed_in, h0, 64U);
    wr_le32(seed_in + 68U, 0U);
    for (uint32_t b = 0U; b < 2U; ++b) {
        wr_le32(seed_in + 64U, b);
        blake2b_long(blk_bytes, 1024U, seed_in, 72U);
        for (size_t w = 0; w < 128U; ++w) mem[b].v[w] = rd_le64(blk_bytes + w * 8U);
    }

    Argon2Block addr_blk, zero_blk, input_blk;
    memset(&zero_blk, 0, sizeof(zero_blk));

    for (uint32_t pass = 0U; pass < t_cost; ++pass) {
        for (uint32_t slice = 0U; slice < 4U; ++slice) {
            bool data_indep = (pass == 0U && slice < 2U);
            uint32_t addr_cnt = 0U;
            uint32_t start_idx = (pass == 0U && slice == 0U) ? 2U : 0U;

            for (uint32_t idx = start_idx; idx < seg_len; ++idx) {
                uint32_t cur_off  = slice * seg_len + idx;
                uint32_t prev_off = (cur_off == 0U) ? (mem_blocks - 1U) : (cur_off - 1U);
                uint32_t pseudo_rand;

                if (data_indep) {
                    if ((idx % 128U) == 0U || idx == start_idx) {
                        addr_cnt++;
                        memset(&input_blk, 0, sizeof(input_blk));
                        input_blk.v[0] = pass; input_blk.v[1] = 0U; input_blk.v[2] = slice;
                        input_blk.v[3] = mem_blocks; input_blk.v[4] = t_cost; input_blk.v[5] = 2U;
                        input_blk.v[6] = addr_cnt;
                        argon2_fill_block(&zero_blk, &input_blk, &addr_blk, false);
                        argon2_fill_block(&zero_blk, &addr_blk, &addr_blk, false);
                    }
                    pseudo_rand = (uint32_t)(addr_blk.v[idx % 128U] & 0xFFFFFFFFULL);
                } else {
                    pseudo_rand = (uint32_t)(mem[prev_off].v[0] & 0xFFFFFFFFULL);
                }

                uint32_t ref_idx = argon2_index_alpha(pass, slice, idx, seg_len, mem_blocks, pseudo_rand);
                argon2_fill_block(&mem[prev_off], &mem[ref_idx], &mem[cur_off], (pass > 0U));
            }
        }
    }

    for (size_t w = 0; w < 128U; ++w) wr_le64(blk_bytes + w * 8U, mem[mem_blocks - 1U].v[w]);
    blake2b_long(out_key, 32U, blk_bytes, 1024U);

    shark_vault_secure_zero(mem, mem_bytes);
#ifdef _WIN32
    (void)VirtualUnlock(mem, mem_bytes);
    (void)VirtualFree(mem, 0U, MEM_RELEASE);
#else
    (void)munlock(mem, mem_bytes);
    free(mem);
#endif
    shark_vault_secure_zero(h0, sizeof(h0));
    shark_vault_secure_zero(seed_in, sizeof(seed_in));
    shark_vault_secure_zero(blk_bytes, sizeof(blk_bytes));
    shark_vault_secure_zero(&addr_blk, sizeof(addr_blk));
    return 0;
}

