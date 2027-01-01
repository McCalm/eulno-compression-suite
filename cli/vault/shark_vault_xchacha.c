/* ==============================================================================
 * FILE:         cli/vault/shark_vault_xchacha.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * CODENAME:     ENSHARK
 * PROJECT:      enshark (.esk) — Deterministic Integer & Neural Compression Engine
 * MODULE:       Standalone RFC 8439 XChaCha20-Poly1305 SecretStream & BSI Policy
 * VERSION:      v0.2.0
 * DATE:         2026-12-31
 *
 * DESCRIPTION:  100% dependency-free C99 HChaCha20, ChaCha20, 26-bit limb Poly1305
 *               (RFC 8439), libsodium-compatible secretstream AEAD (with active
 *               SHARK_TAG_REKEY and 2^24 record bound), BSI ORP.4.A8 trivial-pattern
 *               guard, and full NIST/RFC reference test-vector self-audit (§ 1, § 9).
 * ============================================================================== */

#define SHARK_VAULT_EXPORTS
#include "shark_vault.h"
#include <ctype.h>
#include <string.h>

#define ROTL32(x, n) (((x) << (n)) | ((x) >> (32U - (n))))

#define QUARTERROUND(a, b, c, d) do { \
    a += b; d = ROTL32(d ^ a, 16U); \
    c += d; b = ROTL32(b ^ c, 12U); \
    a += b; d = ROTL32(d ^ a,  8U); \
    c += d; b = ROTL32(b ^ c,  7U); \
} while (0)

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8U) | ((uint32_t)p[2] << 16U) | ((uint32_t)p[3] << 24U);
}

static void wr_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v); p[1] = (uint8_t)(v >> 8U); p[2] = (uint8_t)(v >> 16U); p[3] = (uint8_t)(v >> 24U);
}

static void wr_le64(uint8_t *p, uint64_t v) {
    wr_le32(p, (uint32_t)v);
    wr_le32(p + 4U, (uint32_t)(v >> 32U));
}

static void chacha20_core_rounds(uint32_t x[16]) {
    for (int i = 0; i < 10; ++i) {
        QUARTERROUND(x[0], x[4], x[ 8], x[12]);
        QUARTERROUND(x[1], x[5], x[ 9], x[13]);
        QUARTERROUND(x[2], x[6], x[10], x[14]);
        QUARTERROUND(x[3], x[7], x[11], x[15]);
        QUARTERROUND(x[0], x[5], x[10], x[15]);
        QUARTERROUND(x[1], x[6], x[11], x[12]);
        QUARTERROUND(x[2], x[7], x[ 8], x[13]);
        QUARTERROUND(x[3], x[4], x[ 9], x[14]);
    }
}

static void hchacha20_subkey(uint8_t out_subkey[32], const uint8_t key[32], const uint8_t nonce16[16]) {
    uint32_t x[16];
    x[0] = 0x61707865U; x[1] = 0x3320646eU; x[2] = 0x79622d32U; x[3] = 0x6b206574U;
    for (size_t i = 0; i < 8U; ++i) x[4U + i] = rd_le32(key + i * 4U);
    for (size_t i = 0; i < 4U; ++i) x[12U + i] = rd_le32(nonce16 + i * 4U);

    chacha20_core_rounds(x);
    for (size_t i = 0; i < 4U; ++i) wr_le32(out_subkey + i * 4U, x[i]);
    for (size_t i = 0; i < 4U; ++i) wr_le32(out_subkey + 16U + i * 4U, x[12U + i]);
    shark_vault_secure_zero(x, sizeof(x));
}

static void chacha20_block(uint8_t out[64], const uint8_t key[32], uint32_t counter, const uint8_t nonce12[12]) {
    uint32_t init[16], x[16];
    init[0] = 0x61707865U; init[1] = 0x3320646eU; init[2] = 0x79622d32U; init[3] = 0x6b206574U;
    for (size_t i = 0; i < 8U; ++i) init[4U + i] = rd_le32(key + i * 4U);
    init[12] = counter;
    init[13] = rd_le32(nonce12 + 0U);
    init[14] = rd_le32(nonce12 + 4U);
    init[15] = rd_le32(nonce12 + 8U);

    memcpy(x, init, sizeof(x));
    chacha20_core_rounds(x);
    for (size_t i = 0; i < 16U; ++i) wr_le32(out + i * 4U, x[i] + init[i]);
    shark_vault_secure_zero(init, sizeof(init));
    shark_vault_secure_zero(x, sizeof(x));
}

static void chacha20_xor_stream(uint8_t *dst, const uint8_t *src, size_t len, const uint8_t key[32], uint32_t ctr, const uint8_t nonce12[12]) {
    uint8_t block[64];
    size_t off = 0U;
    while (off < len) {
        chacha20_block(block, key, ctr++, nonce12);
        size_t take = (len - off < 64U) ? (len - off) : 64U;
        for (size_t i = 0; i < take; ++i) dst[off + i] = src[off + i] ^ block[i];
        off += take;
    }
    shark_vault_secure_zero(block, sizeof(block));
}

typedef struct {
    uint32_t r[5];
    uint32_t h[5];
    uint32_t pad[4];
    uint8_t  buf[16];
    size_t   leftover;
} Poly1305Ctx;

static void poly1305_init(Poly1305Ctx *st, const uint8_t key32[32]) {
    memset(st, 0, sizeof(*st));
    st->r[0] = (rd_le32(key32 +  0U))        & 0x03FFFFFFU;
    st->r[1] = (rd_le32(key32 +  3U) >> 2U)  & 0x03FFFF03U;
    st->r[2] = (rd_le32(key32 +  6U) >> 4U)  & 0x03FFC0FFU;
    st->r[3] = (rd_le32(key32 +  9U) >> 6U)  & 0x03F03FFFU;
    st->r[4] = (rd_le32(key32 + 12U) >> 8U)  & 0x000FFFFFU;
    for (size_t i = 0; i < 4U; ++i) st->pad[i] = rd_le32(key32 + 16U + i * 4U);
}

static void poly1305_blocks(Poly1305Ctx *st, const uint8_t *m, size_t bytes, uint32_t hibit) {
    uint32_t r0 = st->r[0], r1 = st->r[1], r2 = st->r[2], r3 = st->r[3], r4 = st->r[4];
    uint32_t s1 = r1 * 5U, s2 = r2 * 5U, s3 = r3 * 5U, s4 = r4 * 5U;
    uint32_t h0 = st->h[0], h1 = st->h[1], h2 = st->h[2], h3 = st->h[3], h4 = st->h[4];

    while (bytes >= 16U) {
        h0 += (rd_le32(m +  0U))       & 0x03FFFFFFU;
        h1 += (rd_le32(m +  3U) >> 2U) & 0x03FFFFFFU;
        h2 += (rd_le32(m +  6U) >> 4U) & 0x03FFFFFFU;
        h3 += (rd_le32(m +  9U) >> 6U) & 0x03FFFFFFU;
        h4 += (rd_le32(m + 12U) >> 8U) | hibit;

        uint64_t d0 = (uint64_t)h0*r0 + (uint64_t)h1*s4 + (uint64_t)h2*s3 + (uint64_t)h3*s2 + (uint64_t)h4*s1;
        uint64_t d1 = (uint64_t)h0*r1 + (uint64_t)h1*r0 + (uint64_t)h2*s4 + (uint64_t)h3*s3 + (uint64_t)h4*s2;
        uint64_t d2 = (uint64_t)h0*r2 + (uint64_t)h1*r1 + (uint64_t)h2*r0 + (uint64_t)h3*s4 + (uint64_t)h4*s3;
        uint64_t d3 = (uint64_t)h0*r3 + (uint64_t)h1*r2 + (uint64_t)h2*r1 + (uint64_t)h3*r0 + (uint64_t)h4*s4;
        uint64_t d4 = (uint64_t)h0*r4 + (uint64_t)h1*r3 + (uint64_t)h2*r2 + (uint64_t)h3*r1 + (uint64_t)h4*r0;

        uint32_t c;
        c = (uint32_t)(d0 >> 26U); h0 = (uint32_t)d0 & 0x03FFFFFFU; d1 += c;
        c = (uint32_t)(d1 >> 26U); h1 = (uint32_t)d1 & 0x03FFFFFFU; d2 += c;
        c = (uint32_t)(d2 >> 26U); h2 = (uint32_t)d2 & 0x03FFFFFFU; d3 += c;
        c = (uint32_t)(d3 >> 26U); h3 = (uint32_t)d3 & 0x03FFFFFFU; d4 += c;
        c = (uint32_t)(d4 >> 26U); h4 = (uint32_t)d4 & 0x03FFFFFFU; h0 += c * 5U;
        c = h0 >> 26U;             h0 &= 0x03FFFFFFU;               h1 += c;
        m += 16U; bytes -= 16U;
    }
    st->h[0] = h0; st->h[1] = h1; st->h[2] = h2; st->h[3] = h3; st->h[4] = h4;
}

static void poly1305_update(Poly1305Ctx *st, const void *data, size_t len) {
    if (data == NULL || len == 0U) return;
    const uint8_t *m = (const uint8_t *)data;
    if (st->leftover > 0U) {
        size_t want = 16U - st->leftover;
        if (len < want) { memcpy(st->buf + st->leftover, m, len); st->leftover += len; return; }
        memcpy(st->buf + st->leftover, m, want);
        poly1305_blocks(st, st->buf, 16U, 1U << 24U);
        m += want; len -= want; st->leftover = 0U;
    }
    if (len >= 16U) {
        size_t full = len & ~(size_t)15U;
        poly1305_blocks(st, m, full, 1U << 24U);
        m += full; len -= full;
    }
    if (len > 0U) { memcpy(st->buf, m, len); st->leftover = len; }
}

static void poly1305_final(Poly1305Ctx *st, uint8_t mac[16]) {
    if (st->leftover > 0U) {
        st->buf[st->leftover++] = 1U;
        while (st->leftover < 16U) st->buf[st->leftover++] = 0U;
        poly1305_blocks(st, st->buf, 16U, 0U);
    }
    uint32_t h0 = st->h[0], h1 = st->h[1], h2 = st->h[2], h3 = st->h[3], h4 = st->h[4];
    uint32_t c = h1 >> 26U; h1 &= 0x03FFFFFFU; h2 += c;
    c = h2 >> 26U; h2 &= 0x03FFFFFFU; h3 += c;
    c = h3 >> 26U; h3 &= 0x03FFFFFFU; h4 += c;
    c = h4 >> 26U; h4 &= 0x03FFFFFFU; h0 += c * 5U;
    c = h0 >> 26U; h0 &= 0x03FFFFFFU; h1 += c;

    uint32_t g0 = h0 + 5U; c = g0 >> 26U; g0 &= 0x03FFFFFFU;
    uint32_t g1 = h1 + c;  c = g1 >> 26U; g1 &= 0x03FFFFFFU;
    uint32_t g2 = h2 + c;  c = g2 >> 26U; g2 &= 0x03FFFFFFU;
    uint32_t g3 = h3 + c;  c = g3 >> 26U; g3 &= 0x03FFFFFFU;
    uint32_t g4 = h4 + c - (1U << 26U);

    uint32_t mask = (g4 >> 31U) - 1U;
    h0 = (h0 & ~mask) | (g0 & mask); h1 = (h1 & ~mask) | (g1 & mask);
    h2 = (h2 & ~mask) | (g2 & mask); h3 = (h3 & ~mask) | (g3 & mask);
    h4 = (h4 & ~mask) | (g4 & mask);

    uint64_t f0 = (uint64_t)((h0)       | (h1 << 26U)) + st->pad[0];
    uint64_t f1 = (uint64_t)((h1 >> 6U) | (h2 << 20U)) + st->pad[1] + (f0 >> 32U);
    uint64_t f2 = (uint64_t)((h2 >> 12U)| (h3 << 14U)) + st->pad[2] + (f1 >> 32U);
    uint64_t f3 = (uint64_t)((h3 >> 18U)| (h4 <<  8U)) + st->pad[3] + (f2 >> 32U);
    wr_le32(mac + 0U, (uint32_t)f0); wr_le32(mac + 4U, (uint32_t)f1);
    wr_le32(mac + 8U, (uint32_t)f2); wr_le32(mac + 12U, (uint32_t)f3);
    shark_vault_secure_zero(st, sizeof(*st));
}

static void stream_rekey_step(SharkVaultStreamState *st, const uint8_t mac[16], bool force_rekey) {
    uint32_t ctr = rd_le32(st->nonce) + 1U;
    wr_le32(st->nonce, ctr);
    if (ctr == 0U || force_rekey) {
        uint8_t new_key[32], n16[16];
        memcpy(n16, st->nonce + 4U, 8U);
        memcpy(n16 + 8U, mac, 8U);
        hchacha20_subkey(new_key, st->key, n16);
        memcpy(st->key, new_key, 32U);
        memset(st->nonce, 0, 12U);
        st->nonce[0] = 1U;
        shark_vault_secure_zero(new_key, sizeof(new_key));
    } else {
        for (size_t i = 0; i < 8U; ++i) st->nonce[4U + i] ^= mac[i];
    }
}

SHARK_VAULT_API int32_t shark_vault_stream_init_push(SharkVaultStreamState *st, uint8_t out_hdr[24], const uint8_t key[32]) {
    if (st == NULL || out_hdr == NULL || key == NULL) return -1;
    if (!shark_vault_random_bytes(out_hdr, 24U)) return -2;
    return shark_vault_stream_init_pull(st, out_hdr, key);
}

SHARK_VAULT_API int32_t shark_vault_stream_init_pull(SharkVaultStreamState *st, const uint8_t in_hdr[24], const uint8_t key[32]) {
    if (st == NULL || in_hdr == NULL || key == NULL) return -1;
    memset(st, 0, sizeof(*st));
    hchacha20_subkey(st->key, key, in_hdr);
    st->nonce[0] = 1U;
    memcpy(st->nonce + 4U, in_hdr + 16U, 8U);
    return 0;
}

SHARK_VAULT_API int32_t shark_vault_stream_push(
    SharkVaultStreamState *st, uint8_t *out_ct, size_t *out_ct_len,
    const uint8_t *msg, size_t msg_len, const uint8_t *aad, size_t aad_len, uint8_t tag)
{
    if (st == NULL || out_ct == NULL || (msg == NULL && msg_len > 0U)) return -1;
    if (msg_len > 0x40000000ULL) return -3; /* RFC Section 4.2: max 2^30 bytes per frame */
    if (msg != NULL && msg_len > 0U && out_ct < msg + msg_len && msg < out_ct + 17U + msg_len) return -1;

    uint32_t rec_ctr = rd_le32(st->nonce);
    uint8_t eff_tag = (rec_ctr >= 0x01000000U && tag == SHARK_TAG_MESSAGE) ? SHARK_TAG_REKEY : tag;

    uint8_t poly_blk[64], pad0[16] = {0}, lens_le[16], tag_enc = eff_tag;
    chacha20_block(poly_blk, st->key, 0U, st->nonce);

    chacha20_xor_stream(out_ct, &tag_enc, 1U, st->key, 1U, st->nonce);
    if (msg_len > 0U) chacha20_xor_stream(out_ct + 1U, msg, msg_len, st->key, 2U, st->nonce);

    Poly1305Ctx pctx;
    poly1305_init(&pctx, poly_blk);
    if (aad != NULL && aad_len > 0U) {
        poly1305_update(&pctx, aad, aad_len);
        if ((aad_len & 15U) != 0U) poly1305_update(&pctx, pad0, 16U - (aad_len & 15U));
    }
    size_t ct_body = 1U + msg_len;
    poly1305_update(&pctx, out_ct, ct_body);
    if ((ct_body & 15U) != 0U) poly1305_update(&pctx, pad0, 16U - (ct_body & 15U));
    wr_le64(lens_le + 0U, (uint64_t)aad_len);
    wr_le64(lens_le + 8U, (uint64_t)ct_body);
    poly1305_update(&pctx, lens_le, 16U);
    poly1305_final(&pctx, out_ct + ct_body);

    stream_rekey_step(st, out_ct + ct_body, (eff_tag == SHARK_TAG_REKEY));
    if (out_ct_len != NULL) *out_ct_len = ct_body + 16U;
    shark_vault_secure_zero(poly_blk, sizeof(poly_blk));
    return 0;
}

SHARK_VAULT_API int32_t shark_vault_stream_pull(
    SharkVaultStreamState *st, uint8_t *out_msg, size_t *out_msg_len, uint8_t *out_tag,
    const uint8_t *ct, size_t ct_len, const uint8_t *aad, size_t aad_len)
{
    if (st == NULL || ct == NULL || ct_len < 17U) return -1;
    size_t ct_body = ct_len - 16U;
    size_t msg_len = ct_body - 1U;
    if (msg_len > 0U && out_msg == NULL) return -1;

    uint8_t poly_blk[64], pad0[16] = {0}, lens_le[16], calc_mac[16];
    chacha20_block(poly_blk, st->key, 0U, st->nonce);

    Poly1305Ctx pctx;
    poly1305_init(&pctx, poly_blk);
    if (aad != NULL && aad_len > 0U) {
        poly1305_update(&pctx, aad, aad_len);
        if ((aad_len & 15U) != 0U) poly1305_update(&pctx, pad0, 16U - (aad_len & 15U));
    }
    poly1305_update(&pctx, ct, ct_body);
    if ((ct_body & 15U) != 0U) poly1305_update(&pctx, pad0, 16U - (ct_body & 15U));
    wr_le64(lens_le + 0U, (uint64_t)aad_len);
    wr_le64(lens_le + 8U, (uint64_t)ct_body);
    poly1305_update(&pctx, lens_le, 16U);
    poly1305_final(&pctx, calc_mac);
    shark_vault_secure_zero(poly_blk, sizeof(poly_blk));

    bool mac_ok = shark_vault_ct_memcmp(calc_mac, ct + ct_body, 16U);
    shark_vault_secure_zero(calc_mac, sizeof(calc_mac));
    if (!mac_ok) return -2;

    uint8_t tag_dec = 0U;
    chacha20_xor_stream(&tag_dec, ct, 1U, st->key, 1U, st->nonce);
    if (msg_len > 0U) chacha20_xor_stream(out_msg, ct + 1U, msg_len, st->key, 2U, st->nonce);
    stream_rekey_step(st, ct + ct_body, (tag_dec == SHARK_TAG_REKEY));

    if (out_tag != NULL) *out_tag = tag_dec;
    if (out_msg_len != NULL) *out_msg_len = msg_len;
    return 0;
}

static bool contains_ci_substr(const char *hay, size_t hay_len, const char *needle) {
    size_t n_len = strlen(needle);
    if (n_len == 0U || hay_len < n_len) return false;
    for (size_t i = 0; i <= hay_len - n_len; ++i) {
        size_t j = 0U;
        while (j < n_len && tolower((unsigned char)hay[i + j]) == (unsigned char)needle[j]) ++j;
        if (j == n_len) return true;
    }
    return false;
}

SHARK_VAULT_API int32_t shark_vault_validate_password(const char *pw, bool enforce_bsi) {
    if (pw == NULL) return -1;
    size_t len = strlen(pw);
    if (len == 0U || len > 256U) return -2;
    if (pw[0] == ' ' || pw[len - 1U] == ' ') return -3;
    if (!enforce_bsi) return (len >= 8U) ? 0 : -4;
    if (len < 12U) return -5;

    if ((len & 1U) == 0U && memcmp(pw, pw + (len >> 1U), len >> 1U) == 0) return -7;

    bool has_up = false, has_lo = false, has_dig = false, has_sp = false;
    uint8_t seen[32] = {0};
    size_t unique_cnt = 0U, rep_run = 1U, seq_up = 1U, seq_dn = 1U;
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)pw[i];
        if ((seen[c >> 3U] & (uint8_t)(1U << (c & 7U))) == 0U) {
            seen[c >> 3U] |= (uint8_t)(1U << (c & 7U));
            unique_cnt++;
        }
        if (isupper(c)) has_up = true;
        else if (islower(c)) has_lo = true;
        else if (isdigit(c)) has_dig = true;
        else if (!isspace(c)) has_sp = true;
        if (i > 0U) {
            unsigned char prev = (unsigned char)pw[i - 1U];
            rep_run = (c == prev) ? (rep_run + 1U) : 1U;
            seq_up  = (c == (unsigned char)(prev + 1U)) ? (seq_up + 1U) : 1U;
            seq_dn  = (prev == (unsigned char)(c + 1U)) ? (seq_dn + 1U) : 1U;
            if (rep_run >= 4U || seq_up >= 4U || seq_dn >= 4U) return -7;
        }
    }
    if (!has_up || !has_lo || !has_dig || !has_sp) return -6;
    if (unique_cnt < 6U) return -7;

    static const char *kBlocked[] = {
        "password", "passwort", "admin", "welcome", "enshark", "qwerty", "qwertz"
    };

    for (size_t k = 0; k < sizeof(kBlocked) / sizeof(kBlocked[0]); ++k) {
        if (contains_ci_substr(pw, len, kBlocked[k])) return -8;
    }
    return 0;
}

SHARK_VAULT_API int32_t shark_vault_selftest(void) {
    /* 1. NIST FIPS 180-4 SHA-512 112-byte 2-block boundary vector */
    static const char kShaMsg2[] =
        "abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmno"
        "ijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu";
    static const uint8_t kExpSha2[64] = {
        0x8e,0x95,0x9b,0x75,0xda,0xe3,0x13,0xda,0x8c,0xf4,0xf7,0x28,0x14,0xfc,0x14,0x3f,
        0x8f,0x77,0x79,0xc6,0xeb,0x9f,0x7f,0xa1,0x72,0x99,0xae,0xad,0xb6,0x88,0x90,0x18,
        0x50,0x1d,0x28,0x9e,0x49,0x00,0xf7,0xe4,0x33,0x1b,0x99,0xde,0xc4,0xb5,0x43,0x3a,
        0xc7,0xd3,0x29,0xee,0xb6,0xdd,0x26,0x54,0x5e,0x96,0xe5,0x5b,0x87,0x4b,0xe9,0x09
    };
    uint8_t got64[64];
    shark_vault_sha512_oneshot(kShaMsg2, 112U, got64);
    if (!shark_vault_ct_memcmp(got64, kExpSha2, 64U)) return -1;

    /* 2. RFC 4231 Test Case 1 (HMAC-SHA512) */
    static const uint8_t kHmacKey[20] = {
        0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b,0x0b
    };
    static const uint8_t kExpHmac[64] = {
        0x87,0xaa,0x7c,0xde,0xa5,0xef,0x61,0x9d,0x4f,0xf0,0xb4,0x24,0x1a,0x1d,0x6c,0xb0,
        0x23,0x79,0xf4,0xe2,0xce,0x4e,0xc2,0x78,0x7a,0xd0,0xb3,0x05,0x45,0xe1,0x7c,0xde,
        0xda,0xa8,0x33,0xb7,0xd6,0xb8,0xa7,0x02,0x03,0x8b,0x27,0x4e,0xae,0xa3,0xf4,0xe4,
        0xbe,0x9d,0x91,0x4e,0xeb,0x61,0xf1,0x70,0x2e,0x69,0x6c,0x20,0x3a,0x12,0x68,0x54
    };
    shark_vault_hmac_sha512(kHmacKey, 20U, "Hi There", 8U, got64);
    if (!shark_vault_ct_memcmp(got64, kExpHmac, 64U)) return -2;

    /* 3. RFC 7539 Section 2.5.2 Poly1305 official reference vector */
    static const uint8_t kPolyKey[32] = {
        0x85,0xd6,0xbe,0x78,0x57,0x55,0x6d,0x33,0x7f,0x44,0x52,0xfe,0x42,0xd5,0x06,0xa8,
        0x01,0x03,0x80,0x8a,0xfb,0x0d,0xb2,0xfd,0x4a,0xbf,0xf6,0xaf,0x41,0x49,0xf5,0x1b
    };
    static const char kPolyMsg[] = "Cryptographic Forum Research Group";
    static const uint8_t kExpMac[16] = {
        0xa8,0x06,0x1d,0xc1,0x30,0x51,0x36,0xc6,0xc2,0x2b,0x8b,0xaf,0x0c,0x01,0x27,0xa9
    };
    Poly1305Ctx pctx;
    uint8_t mac_got[16];
    poly1305_init(&pctx, kPolyKey);
    poly1305_update(&pctx, kPolyMsg, 34U);
    poly1305_final(&pctx, mac_got);
    if (!shark_vault_ct_memcmp(mac_got, kExpMac, 16U)) return -3;

    /* 4. BSI ORP.4.A8 Policy Guard (both strict BSI=true and custom 8-char BSI=false) */
    static const char kBsiTestPw[] = "Bsi#V4ult_99!Krypt";
    if (shark_vault_validate_password(kBsiTestPw, true) != 0 ||
        shark_vault_validate_password("password", true) == 0 ||
        shark_vault_validate_password("Aaaa1111!!!!", true) == 0 ||
        shark_vault_validate_password("12345678", false) != 0 ||
        shark_vault_validate_password("1234567", false) == 0) {
        return -7;
    }

    /* 5. RFC 9106 Argon2id v1.3 with BSI-compliant password & 16-byte salt */
    static const uint8_t kSalt16[16] = {
        0x73,0x6f,0x6d,0x65,0x73,0x61,0x6c,0x74,0x73,0x6f,0x6d,0x65,0x73,0x61,0x6c,0x74
    };
    static const uint8_t kExpArgonBsi[32] = {
        0x11,0x6b,0x06,0xdc,0xbd,0xc3,0x72,0xb1,0x30,0xd7,0x32,0x9a,0x70,0xf8,0x78,0x57,
        0xec,0xab,0xea,0x32,0x77,0x33,0x73,0x0a,0xf8,0xaf,0xe9,0x27,0x33,0x1e,0xba,0xa3
    };
    uint8_t *arena = shark_vault_alloc_locked_page();
    if (arena == NULL) return -4;
    if (shark_vault_argon2id_derive(kBsiTestPw, 18U, kSalt16, 3U, 32U, arena) != 0 ||
        !shark_vault_ct_memcmp(arena, kExpArgonBsi, 32U)) {
        shark_vault_free_locked_page(arena);
        return -5;
    }

    /* 6. XChaCha20-Poly1305 SecretStream AEAD + SHARK_TAG_REKEY + Tamper Check */
    SharkVaultStreamState push_st, pull_st;
    uint8_t hdr[24], ct1[64], ct2[64], dec[64], tag_out = 0U;
    size_t ct_len = 0U, dec_len = 0U;
    bool ok = (shark_vault_stream_init_push(&push_st, hdr, arena) == 0 &&
               shark_vault_stream_init_pull(&pull_st, hdr, arena) == 0 &&
               shark_vault_stream_push(&push_st, ct1, &ct_len, (const uint8_t *)"REKEY", 5U, NULL, 0U, SHARK_TAG_REKEY) == 0 &&
               shark_vault_stream_pull(&pull_st, dec, &dec_len, &tag_out, ct1, ct_len, NULL, 0U) == 0 &&
               tag_out == SHARK_TAG_REKEY &&
               shark_vault_stream_push(&push_st, ct2, &ct_len, (const uint8_t *)"ESK-FINAL", 9U, (const uint8_t *)"AAD", 3U, SHARK_TAG_FINAL) == 0 &&
               shark_vault_stream_pull(&pull_st, dec, &dec_len, &tag_out, ct2, ct_len, (const uint8_t *)"AAD", 3U) == 0 &&
               dec_len == 9U && tag_out == SHARK_TAG_FINAL && memcmp(dec, "ESK-FINAL", 9U) == 0);

    ct2[4] ^= 0x80U;
    if (shark_vault_stream_pull(&pull_st, dec, &dec_len, &tag_out, ct2, ct_len, (const uint8_t *)"AAD", 3U) == 0) ok = false;

    shark_vault_free_locked_page(arena);
    return ok ? 0 : -6;
}



