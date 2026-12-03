/* ==============================================================================
 * FILE:         dll/eulno_shark_bitplane_pascal.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       Gear 4 (G4_BITPLANE_PASCAL) - 8-Bitplane Slicing & Enumerative C(64, k)
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.0.0
 * ============================================================================== */

#include "eulno_rans.h"

static uint64_t G4_PASCAL[65][65];
static uint8_t  G4_RANK_BITS[65];
static int      G4_INIT_DONE = 0;

static void g4_init_pascal(void) {
    if (G4_INIT_DONE) return;
    memset(G4_PASCAL, 0, sizeof(G4_PASCAL));
    for (int n = 0; n <= 64; n++) {
        G4_PASCAL[n][0] = 1ULL;
        G4_PASCAL[n][n] = 1ULL;
        for (int k = 1; k < n; k++) G4_PASCAL[n][k] = G4_PASCAL[n - 1][k - 1] + G4_PASCAL[n - 1][k];
    }
    for (int k = 0; k <= 64; k++) {
        if (k == 0 || k == 64) G4_RANK_BITS[k] = 0u;
        else {
            uint64_t v = G4_PASCAL[64][k] - 1ULL;
            uint8_t bits = 0u;
            while (v > 0ULL) { bits++; v >>= 1; }
            G4_RANK_BITS[k] = bits;
        }
    }
    G4_INIT_DONE = 1;
}

EULNO_EXPORT int32_t eulno_g4_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap) {
    if (!dst || n < 0 || n > EULNO_MAX_CHUNK || dst_cap < 8) return -1;
    if (n == 0) { eulno_wr_le32(dst, 0u); eulno_wr_le32(dst + 4, 0u); return 8; }
    if (!src) return -1;
    g4_init_pascal();

    int32_t pad_n = (n + 63) & ~63, wpp = pad_n / 64, tot_w = wpp * 8;
    uint8_t *padded = (uint8_t *)calloc((size_t)pad_n, 1u);
    uint8_t *k_list = (uint8_t *)malloc((size_t)tot_w);
    uint8_t *r_bytes = (uint8_t *)malloc((size_t)tot_w * 8u + 16u);
    if (!padded || !k_list || !r_bytes) { free(padded); free(k_list); free(r_bytes); return -3; }
    memcpy(padded, src, (size_t)n);

    int32_t k_pos = 0, r_pos = 0, bit_cnt = 0;
    uint64_t bit_acc = 0ULL;
    for (int bit = 7; bit >= 0; bit--) {
        for (int32_t wi = 0; wi < wpp; wi++) {
            uint64_t rank = 0ULL;
            int k = 0;
            const uint8_t *blk = padded + wi * 64;
            for (int pos = 0; pos < 64; pos++) {
                if ((blk[pos] >> bit) & 1u) { k++; rank += G4_PASCAL[pos][k]; }
            }
            k_list[k_pos++] = (uint8_t)k;
            int rem_bits = (int)G4_RANK_BITS[k];
            uint64_t r_val = rank;
            while (rem_bits > 0) {
                int take = (8 - bit_cnt < rem_bits) ? (8 - bit_cnt) : rem_bits;
                bit_acc |= ((r_val & ((1ULL << take) - 1ULL)) << bit_cnt);
                bit_cnt += take; r_val >>= take; rem_bits -= take;
                if (bit_cnt == 8) { r_bytes[r_pos++] = (uint8_t)(bit_acc & 0xFFULL); bit_acc = 0ULL; bit_cnt = 0; }
            }
        }
    }
    if (bit_cnt > 0) r_bytes[r_pos++] = (uint8_t)(bit_acc & 0xFFULL);
    free(padded);

    int32_t enc_k = eulno_rans256_enc(k_list, tot_w, dst + 8, dst_cap - 8);
    free(k_list);
    if (enc_k < 0 || 8 + enc_k + r_pos > dst_cap) { free(r_bytes); return -2; }
    eulno_wr_le32(dst + 0, (uint32_t)n); eulno_wr_le32(dst + 4, (uint32_t)enc_k);
    memcpy(dst + 8 + enc_k, r_bytes, (size_t)r_pos);
    free(r_bytes);
    return 8 + enc_k + r_pos;
}

EULNO_EXPORT int32_t eulno_g4_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n) {
    if (!src || src_len < 8 || expected_n < 0 || expected_n > EULNO_MAX_CHUNK) return -1;
    uint32_t orig_n = eulno_rd_le32(src), enc_k = eulno_rd_le32(src + 4);
    if ((int32_t)orig_n != expected_n) return -1;
    if (orig_n == 0u) return (src_len == 8 && enc_k == 0u) ? 0 : -1;
    if (!dst || enc_k > (uint32_t)(src_len - 8)) return -1;
    g4_init_pascal();

    int32_t pad_n = (expected_n + 63) & ~63, wpp = pad_n / 64, tot_w = wpp * 8;
    uint8_t *k_b = (uint8_t *)malloc((size_t)tot_w), *out_p = (uint8_t *)calloc((size_t)pad_n, 1u);
    if (!k_b || !out_p) { free(k_b); free(out_p); return -3; }
    if (eulno_rans256_dec(src + 8, (int32_t)enc_k, k_b, tot_w) != 0) { free(k_b); free(out_p); return -2; }

    const uint8_t *r_str = src + 8 + (int32_t)enc_k;
    int32_t r_len = src_len - 8 - (int32_t)enc_k, r_pos = 0, bit_cnt = 0, k_idx = 0;
    uint64_t bit_acc = 0ULL;
    for (int bit = 7; bit >= 0; bit--) {
        for (int32_t wi = 0; wi < wpp; wi++) {
            uint8_t k = k_b[k_idx++];
            if (k > 64u) { free(k_b); free(out_p); return -2; }
            int rb = (int)G4_RANK_BITS[k], got = 0;
            uint64_t rank = 0ULL;
            while (got < rb) {
                if (bit_cnt == 0) {
                    if (r_pos >= r_len) { free(k_b); free(out_p); return -2; }
                    bit_acc = (uint64_t)r_str[r_pos++]; bit_cnt = 8;
                }
                int take = (rb - got < bit_cnt) ? (rb - got) : bit_cnt;
                rank |= ((bit_acc & ((1ULL << take) - 1ULL)) << got);
                bit_acc >>= take; bit_cnt -= take; got += take;
            }
            uint64_t w = (k == 64u) ? 0xFFFFFFFFFFFFFFFFULL : 0ULL;
            if (k > 0u && k < 64u) {
                uint64_t rem = rank; int cur_k = (int)k;
                for (int pos = 63; pos >= 0 && cur_k > 0; pos--) {
                    uint64_t c = G4_PASCAL[pos][cur_k];
                    if (rem >= c) { rem -= c; w |= (1ULL << pos); cur_k--; }
                }
                if (cur_k != 0 || rem != 0ULL) { free(k_b); free(out_p); return -2; }
            }
            uint8_t *blk = out_p + wi * 64;
            for (int pos = 0; pos < 64; pos++) if ((w >> pos) & 1ULL) blk[pos] |= (uint8_t)(1u << bit);
        }
    }
    if (r_pos != r_len) { free(k_b); free(out_p); return -2; }
    memcpy(dst, out_p, (size_t)expected_n);
    free(k_b); free(out_p);
    return 0;
}
