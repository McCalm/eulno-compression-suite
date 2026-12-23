/* ==============================================================================
 * FILE:         dll/shark_col_04.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * CODENAME:     EULNO
 * PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
 * MODULE:       COL_04 — 32-KiB Prefix-Doubling BWT + MTF + 2-State-Markov-rANS
 * VERSION:      v2.1.0-beta
 * DATE:         2026-12-23 04:13
 *
 * DESCRIPTION:  Canonical implementation of COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01
 *               (see REF_INDEX.md § 16). Partitions the input stream into bounded
 *               32-KiB tiles, applies a deterministic cyclic suffix-array sort
 *               (Burrows-Wheeler Transform, BWT) via O(N log N) prefix-doubling
 *               counting sort, maps local symbol recurrence onto low-rank integers
 *               via Move-To-Front (MTF-256), and encodes the transformed rank
 *               stream with a 2-state Markov context rANS-256 coder (zero-run vs.
 *               non-zero state, M = 4096, 16-bit renormalization, 0 float, § 1).
 * ============================================================================== */

#include "shark_worker_internal.h"

enum { COL04_BWT_MAX = 32768 };

static int32_t col04_pack_table(const uint16_t freqs[256], uint8_t *dst, int32_t dst_cap) {
    if (dst_cap < 32) return SHARK_ERR_DST_CAP;
    memset(dst, 0, 32u);
    int32_t pos = 32;
    for (int s = 0; s < 256; s++) {
        if (freqs[s] > 0u) {
            dst[s >> 3] |= (uint8_t)(1u << (s & 7));
            if (pos + 2 > dst_cap) return SHARK_ERR_DST_CAP;
            shark_wr_le16(dst + pos, freqs[s]);
            pos += 2;
        }
    }
    return pos;
}

static int32_t col04_unpack_table(
    const uint8_t *src, int32_t src_len, int32_t pos,
    uint16_t freqs[256], uint16_t cum[257], uint8_t slot2sym[SHARK_RANS_M]
) {
    if (pos + 32 > src_len) return SHARK_ERR_COL04_TABLE_CORRUPT;
    const uint8_t *mask = src + pos;
    pos += 32;
    uint32_t sum_f = 0;
    for (int s = 0; s < 256; s++) {
        freqs[s] = 0u;
        if ((mask[s >> 3] >> (s & 7)) & 1u) {
            if (pos + 2 > src_len) return SHARK_ERR_COL04_TABLE_CORRUPT;
            uint16_t f = shark_rd_le16(src + pos);
            pos += 2;
            if (f == 0u || sum_f + (uint32_t)f > SHARK_RANS_M) return SHARK_ERR_COL04_TABLE_CORRUPT;
            freqs[s] = f;
            for (uint32_t k = 0; k < (uint32_t)f; k++) slot2sym[sum_f + k] = (uint8_t)s;
            sum_f += (uint32_t)f;
        }
    }
    if (sum_f != SHARK_RANS_M) return SHARK_ERR_COL04_TABLE_CORRUPT;
    cum[0] = 0u;
    for (int s = 0; s < 256; s++) cum[s + 1] = (uint16_t)(cum[s] + freqs[s]);
    return pos;
}

static int32_t col04_ctx2_enc(const uint8_t *mtf, int32_t n, uint8_t *dst, int32_t dst_cap) {
    if (!dst || n < 0 || n > SHARK_MAX_CHUNK) return SHARK_ERR_NULL_OR_BOUNDS;
    if (dst_cap < 4) return SHARK_ERR_DST_CAP;
    if (n == 0) { shark_wr_le32(dst, 0u); return 4; }
    uint64_t cnt0[256] = {0}, cnt1[256] = {0};
    for (int32_t i = 0; i < n; i++) {
        if (i == 0 || mtf[i - 1] == 0u) cnt0[mtf[i]]++;
        else cnt1[mtf[i]]++;
    }
    uint16_t f0[256], f1[256], c0[257], c1[257];
    shark_norm_freqs(cnt0, f0);
    shark_norm_freqs(cnt1, f1);
    c0[0] = 0u; c1[0] = 0u;
    for (int s = 0; s < 256; s++) {
        c0[s + 1] = (uint16_t)(c0[s] + f0[s]);
        c1[s + 1] = (uint16_t)(c1[s] + f1[s]);
    }
    int32_t t0 = col04_pack_table(f0, dst + 8, dst_cap - 8);
    if (t0 < 0) return t0;
    int32_t t1 = col04_pack_table(f1, dst + 8 + t0, dst_cap - (8 + t0));
    if (t1 < 0) return t1;
    int32_t out_pos = 8 + t0 + t1;
    uint32_t state = SHARK_RANS_L;
    for (int32_t i = n - 1; i >= 0; i--) {
        uint8_t s = mtf[i];
        int is_c0 = (i == 0) || (mtf[i - 1] == 0u);
        uint32_t f = is_c0 ? f0[s] : f1[s];
        uint32_t c = is_c0 ? c0[s] : c1[s];
        uint32_t x_max = ((SHARK_RANS_L >> SHARK_RANS_BITS) << 16) * f;
        while (state >= x_max) {
            if (out_pos + 2 > dst_cap) return SHARK_ERR_DST_CAP;
            shark_wr_le16(dst + out_pos, (uint16_t)(state & 0xFFFFu));
            out_pos += 2;
            state >>= 16;
        }
        state = ((state / f) << SHARK_RANS_BITS) + (state % f) + c;
    }
    shark_wr_le32(dst + 0, (uint32_t)n);
    shark_wr_le32(dst + 4, state);
    return out_pos;
}

static int32_t col04_ctx2_dec(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n) {
    if (!src || src_len < 4 || expected_n < 0 || expected_n > SHARK_MAX_CHUNK) return SHARK_ERR_NULL_OR_BOUNDS;
    uint32_t n = shark_rd_le32(src);
    if ((int32_t)n != expected_n) return SHARK_ERR_COL04_HDR;
    if (n == 0u) return (src_len == 4) ? SHARK_OK : SHARK_ERR_COL04_HDR;
    if (!dst || src_len < 8) return SHARK_ERR_COL04_HDR;
    uint32_t state = shark_rd_le32(src + 4);
    uint16_t f0[256], f1[256], c0[257], c1[257];
    uint8_t s2s0[SHARK_RANS_M], s2s1[SHARK_RANS_M];
    int32_t pos = col04_unpack_table(src, src_len, 8, f0, c0, s2s0);
    if (pos < 0) return pos;
    pos = col04_unpack_table(src, src_len, pos, f1, c1, s2s1);
    if (pos < 0) return pos;
    int32_t s_pos = src_len, prev_z = 1;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t slot = state & (SHARK_RANS_M - 1u);
        uint8_t s = prev_z ? s2s0[slot] : s2s1[slot];
        state = prev_z
            ? ((uint32_t)f0[s] * (state >> SHARK_RANS_BITS) + (slot - (uint32_t)c0[s]))
            : ((uint32_t)f1[s] * (state >> SHARK_RANS_BITS) + (slot - (uint32_t)c1[s]));
        dst[i] = s;
        prev_z = (s == 0u);
        while (state < SHARK_RANS_L && s_pos > pos) {
            if (s_pos < pos + 2) return SHARK_ERR_COL04_CTX2_INV;
            s_pos -= 2;
            state = (state << 16) | (uint32_t)src[s_pos] | ((uint32_t)src[s_pos + 1] << 8);
        }
    }
    return (state == SHARK_RANS_L && s_pos == pos) ? SHARK_OK : SHARK_ERR_COL04_CTX2_INV;
}

static void col04_bwt_mtf_fwd(
    const uint8_t *sub, int32_t n, int32_t *sa, int32_t *rank, int32_t *tmp_sa, int32_t *tmp_rk,
    uint16_t *out_i0, uint8_t *mtf_out
) {
    if (n <= 1) { *out_i0 = 0u; if (n == 1) mtf_out[0] = sub[0]; return; }
    int32_t cnt[COL04_BWT_MAX + 1];
    for (int32_t i = 0; i < n; i++) { sa[i] = i; rank[i] = (int32_t)sub[i]; }
    for (int32_t k = 1; k < n; k <<= 1) {
        int32_t max_r = (k == 1) ? 256 : n;
        memset(cnt, 0, (size_t)(max_r + 1) * sizeof(int32_t));
        for (int32_t i = 0; i < n; i++) cnt[rank[(i + k) % n] + 1]++;
        for (int32_t i = 0; i < max_r; i++) cnt[i + 1] += cnt[i];
        for (int32_t i = 0; i < n; i++) tmp_sa[cnt[rank[(sa[i] + k) % n]]++] = sa[i];
        memset(cnt, 0, (size_t)(max_r + 1) * sizeof(int32_t));
        for (int32_t i = 0; i < n; i++) cnt[rank[tmp_sa[i]] + 1]++;
        for (int32_t i = 0; i < max_r; i++) cnt[i + 1] += cnt[i];
        for (int32_t i = 0; i < n; i++) sa[cnt[rank[tmp_sa[i]]]++] = tmp_sa[i];
        tmp_rk[sa[0]] = 0;
        int32_t classes = 1;
        for (int32_t i = 1; i < n; i++) {
            int32_t p = sa[i - 1], c = sa[i];
            if (rank[c] != rank[p] || rank[(c + k) % n] != rank[(p + k) % n]) classes++;
            tmp_rk[c] = classes - 1;
        }
        memcpy(rank, tmp_rk, (size_t)n * sizeof(int32_t));
        if (classes == n) break;
    }
    uint8_t alpha[256];
    for (int a = 0; a < 256; a++) alpha[a] = (uint8_t)a;
    uint16_t found_i0 = 0u;
    for (int32_t i = 0; i < n; i++) {
        if (sa[i] == 0) found_i0 = (uint16_t)i;
        uint8_t sym = sub[(sa[i] + n - 1) % n];
        int pos = 0;
        while (pos < 255 && alpha[pos] != sym) pos++;
        mtf_out[i] = (uint8_t)pos;
        for (int s = pos; s > 0; s--) alpha[s] = alpha[s - 1];
        alpha[0] = sym;
    }
    *out_i0 = found_i0;
}

static int col04_bwt_mtf_inv(uint16_t i0, const uint8_t *mtf, int32_t n, int32_t *lf, uint8_t *dst) {
    if (n == 0) return (i0 == 0u) ? SHARK_OK : SHARK_ERR_COL04_BWT_INV;
    if ((int32_t)i0 >= n) return SHARK_ERR_COL04_BWT_INV;
    uint8_t alpha[256];
    for (int a = 0; a < 256; a++) alpha[a] = (uint8_t)a;
    int32_t counts[256] = {0}, starts[256] = {0}, occ[256] = {0};
    for (int32_t i = 0; i < n; i++) {
        uint8_t pos = mtf[i], sym = alpha[pos];
        dst[i] = sym; counts[sym]++;
        for (int s = (int)pos; s > 0; s--) alpha[s] = alpha[s - 1];
        alpha[0] = sym;
    }
    int32_t acc = 0;
    for (int c = 0; c < 256; c++) { starts[c] = acc; acc += counts[c]; }
    for (int32_t i = 0; i < n; i++) { uint8_t c = dst[i]; lf[i] = starts[c] + occ[c]++; }
    int32_t cur = (int32_t)i0;
    for (int32_t i = n - 1; i >= 0; i--) { lf[i] |= ((int32_t)dst[cur] << 16); cur = lf[cur] & 0xFFFF; }
    for (int32_t i = 0; i < n; i++) dst[i] = (uint8_t)((lf[i] >> 16) & 0xFF);
    return SHARK_OK;
}

/**
 * @brief      COL_04 32-KiB Prefix-Doubling BWT + MTF + 2-State-Markov-rANS Encoder (REF_06_04_01).
 * @math       32-KiB cyclic suffix sort -> MTF-256 -> 2-state Markov rANS-256 (0 float).
 * @return     Compressed byte count (> 0) on success, or negative SHARK_ERR_* code (< 0) on error.
 */
SHARK_WORKER_API int32_t shark_worker_col_04_bwt_ctx_fwd(
    const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap
) {
    if (!src || !dst || n <= 0 || n > SHARK_MAX_CHUNK) return SHARK_ERR_NULL_OR_BOUNDS;
    if (dst_cap < 8) return SHARK_ERR_DST_CAP;
    shark_wr_le32(dst, (uint32_t)n);
    int32_t *sa = (int32_t *)malloc(COL04_BWT_MAX * sizeof(int32_t));
    int32_t *rk = (int32_t *)malloc(COL04_BWT_MAX * sizeof(int32_t));
    int32_t *ts = (int32_t *)malloc(COL04_BWT_MAX * sizeof(int32_t));
    int32_t *tr = (int32_t *)malloc(COL04_BWT_MAX * sizeof(int32_t));
    uint8_t *mtf = (uint8_t *)malloc(COL04_BWT_MAX);
    if (!sa || !rk || !ts || !tr || !mtf) { free(sa); free(rk); free(ts); free(tr); free(mtf); return SHARK_ERR_OOM; }
    int32_t out_pos = 4;
    for (int32_t off = 0; off < n; off += COL04_BWT_MAX) {
        int32_t sub_n = (n - off > COL04_BWT_MAX) ? COL04_BWT_MAX : (n - off);
        uint16_t i0 = 0u;
        col04_bwt_mtf_fwd(src + off, sub_n, sa, rk, ts, tr, &i0, mtf);
        if (out_pos + 8 > dst_cap) { free(sa); free(rk); free(ts); free(tr); free(mtf); return SHARK_ERR_DST_CAP; }
        int32_t clen = col04_ctx2_enc(mtf, sub_n, dst + out_pos + 8, dst_cap - (out_pos + 8));
        if (clen < 0 || out_pos + 8 + clen >= n) { free(sa); free(rk); free(ts); free(tr); free(mtf); return (clen < 0) ? clen : SHARK_ERR_MDL_BYPASS; }
        shark_wr_le16(dst + out_pos + 0, (uint16_t)sub_n);
        shark_wr_le16(dst + out_pos + 2, i0);
        shark_wr_le32(dst + out_pos + 4, (uint32_t)clen);
        out_pos += 8 + clen;
    }
    free(sa); free(rk); free(ts); free(tr); free(mtf);
    return (out_pos < n) ? out_pos : SHARK_ERR_MDL_BYPASS;
}

/**
 * @brief      COL_04 32-KiB Prefix-Doubling BWT + MTF + 2-State-Markov-rANS Decoder (REF_06_04_01).
 * @invariant  Recovers exact byte sequence X via Last-to-First (LF) mapping (rc == SHARK_OK = 0).
 * @return     SHARK_OK (0) on exact reconstruction, or negative SHARK_ERR_* code (< 0) on error.
 */
SHARK_WORKER_API int32_t shark_worker_col_04_bwt_ctx_inv(
    const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n
) {
    if (!src || !dst || src_len < 4 || expected_n <= 0 || expected_n > SHARK_MAX_CHUNK) return SHARK_ERR_NULL_OR_BOUNDS;
    if ((int32_t)shark_rd_le32(src) != expected_n) return SHARK_ERR_COL04_HDR;
    int32_t *lf = (int32_t *)malloc(COL04_BWT_MAX * sizeof(int32_t));
    uint8_t *mtf = (uint8_t *)malloc(COL04_BWT_MAX);
    if (!lf || !mtf) { free(lf); free(mtf); return SHARK_ERR_OOM; }
    int32_t pos = 4, out_pos = 0;
    while (out_pos < expected_n) {
        if (pos + 8 > src_len) { free(lf); free(mtf); return SHARK_ERR_COL04_HDR; }
        uint16_t sub_n = shark_rd_le16(src + pos + 0), i0 = shark_rd_le16(src + pos + 2);
        uint32_t clen = shark_rd_le32(src + pos + 4);
        pos += 8;
        if (sub_n == 0u || sub_n > COL04_BWT_MAX || i0 >= sub_n ||
            out_pos + (int32_t)sub_n > expected_n || clen > (uint32_t)(src_len - pos)) {
            free(lf); free(mtf);
            return SHARK_ERR_COL04_HDR;
        }
        int32_t rc_dec = col04_ctx2_dec(src + pos, (int32_t)clen, mtf, (int32_t)sub_n);
        if (rc_dec != SHARK_OK) { free(lf); free(mtf); return rc_dec; }
        int32_t rc_bwt = col04_bwt_mtf_inv(i0, mtf, (int32_t)sub_n, lf, dst + out_pos);
        if (rc_bwt != SHARK_OK) { free(lf); free(mtf); return rc_bwt; }
        pos += (int32_t)clen;
        out_pos += (int32_t)sub_n;
    }
    free(lf); free(mtf);
    return (pos == src_len && out_pos == expected_n) ? SHARK_OK : SHARK_ERR_COL04_HDR;
}


