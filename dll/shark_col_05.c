/* ==============================================================================
 * FILE:         dll/shark_col_05.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * CODENAME:     EULNO
 * PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
 * MODULE:       COL_05 — Stitched-Stride, IEEE-754 ROL1 & 1/4/16-Wave Cascade
 * VERSION:      v2.1.0-beta
 * DATE:         2026-12-23 04:15
 *
 * DESCRIPTION:  Canonical implementation of COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01
 *               (see REF_INDEX.md § 16). Partitions the stream into 8-MiB subblocks,
 *               detects dominant byte strides s in {1, 2, 3, 4} via coincidence-index
 *               curvature, aligns IEEE-754 FP32 exponent lanes via 1-bit cyclic left
 *               rotation (ROL1), applies self-inverse bit-leading helix involution,
 *               selects optimal order-1 or 1/4/16-stone finite-difference wave cascades
 *               in Z/256Z per lane, and packs each lane with static rANS-256 (0 float).
 * ============================================================================== */

#include "shark_worker_internal.h"

enum { COL05_SUBBLOCK = 8388608 };

static inline uint16_t col05_rd_be16(const uint8_t *p) { return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]); }
static inline uint32_t col05_rd_be32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3]; }
static inline void col05_wr_be16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)((v >> 8) & 0xFFu); p[1] = (uint8_t)(v & 0xFFu); }
static inline void col05_wr_be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)((v >> 24) & 0xFFu); p[1] = (uint8_t)((v >> 16) & 0xFFu); p[2] = (uint8_t)((v >> 8) & 0xFFu); p[3] = (uint8_t)(v & 0xFFu); }

static int col05_detect_stride(const uint8_t *arr, int32_t n) {
    if (n < 256) return 0;
    uint8_t sample_buf[24576];
    const uint8_t *sample = arr;
    int32_t s_len = n;
    if (n > 24576) {
        int32_t p25 = (n / 4) & ~15, p50 = (n / 2) & ~15, p75 = ((n * 3) / 4) & ~15;
        memcpy(sample_buf + 0, arr + p25, 8192u);
        memcpy(sample_buf + 8192, arr + p50, 8192u);
        memcpy(sample_buf + 16384, arr + p75, 8192u);
        sample = sample_buf; s_len = 24576;
    }
    int64_t counts[256] = {0};
    for (int32_t i = 0; i < s_len; i++) counts[sample[i]]++;
    if (counts[0] * 500 <= (int64_t)s_len) {
        int64_t ascii_cnt = counts[0x09] + counts[0x0A] + counts[0x0D];
        for (int b = 0x20; b < 0x7F; b++) ascii_cnt += counts[b];
        int64_t ctrl_cnt = counts[0x7F];
        for (int b = 0x01; b < 0x09; b++) ctrl_cnt += counts[b];
        for (int b = 0x0E; b < 0x20; b++) ctrl_cnt += counts[b];
        if (ascii_cnt * 100 > 88 * (int64_t)s_len && ctrl_cnt * 200 < (int64_t)s_len) return 0;
    }
    int64_t d1 = 0, d2 = 0, d3 = 0, d4 = 0;
    for (int32_t i = 1; i < s_len; i++) { int32_t d = (int32_t)sample[i] - (int32_t)sample[i - 1]; d1 += (d < 0) ? -d : d; }
    if (d1 == 0) return 4;
    for (int32_t i = 2; i < s_len; i++) { int32_t d = (int32_t)sample[i] - (int32_t)sample[i - 2]; d2 += (d < 0) ? -d : d; }
    for (int32_t i = 3; i < s_len; i++) { int32_t d = (int32_t)sample[i] - (int32_t)sample[i - 3]; d3 += (d < 0) ? -d : d; }
    for (int32_t i = 4; i < s_len; i++) { int32_t d = (int32_t)sample[i] - (int32_t)sample[i - 4]; d4 += (d < 0) ? -d : d; }
    int64_t min_l4 = 0, min_l3 = 0, min_l2 = 0;
    for (int k = 0; k < 4; k++) { int64_t ls = 0; for (int32_t i = k + 4; i < s_len; i += 4) { int32_t d = (int32_t)sample[i] - (int32_t)sample[i - 4]; ls += (d < 0) ? -d : d; } ls *= 4; if (k == 0 || ls < min_l4) min_l4 = ls; }
    for (int k = 0; k < 3; k++) { int64_t ls = 0; for (int32_t i = k + 3; i < s_len; i += 3) { int32_t d = (int32_t)sample[i] - (int32_t)sample[i - 3]; ls += (d < 0) ? -d : d; } ls *= 3; if (k == 0 || ls < min_l3) min_l3 = ls; }
    for (int k = 0; k < 2; k++) { int64_t ls = 0; for (int32_t i = k + 2; i < s_len; i += 2) { int32_t d = (int32_t)sample[i] - (int32_t)sample[i - 2]; ls += (d < 0) ? -d : d; } ls *= 2; if (k == 0 || ls < min_l2) min_l2 = ls; }
    if ((d4 * 105 < d2 * 100 && d4 * 105 < d1 * 100) || (min_l4 * 115 < d1 * 100 && min_l4 <= min_l2 && min_l4 <= min_l3)) return 4;
    if ((d2 * 105 < d1 * 100) || (min_l2 * 115 < d1 * 100 && min_l2 <= min_l3)) return 2;
    if ((d3 * 105 < d1 * 100) || (min_l3 * 115 < d1 * 100)) return 3;
    return 1;
}

static int col05_is_noisy_col(const uint8_t *col, int32_t n) {
    if (n < 1024) return 0;
    int32_t m = (n > 16384) ? 16384 : n;
    int64_t cnt0[256] = {0}, cnt1[256] = {0};
    cnt0[col[0]]++;
    for (int32_t i = 1; i < m; i++) { cnt0[col[i]]++; cnt1[(uint8_t)(col[i] - col[i - 1])]++; }
    int64_t coinc0 = 0, coinc1 = 0;
    for (int s = 0; s < 256; s++) { coinc0 += cnt0[s] * cnt0[s]; coinc1 += cnt1[s] * cnt1[s]; }
    return ((int64_t)25600 * coinc0 < (int64_t)103 * (int64_t)m * (int64_t)m) &&
           ((int64_t)25600 * coinc1 < (int64_t)104 * (int64_t)(m - 1) * (int64_t)(m - 1));
}

static void col05_helix_involution(const uint8_t *src, uint8_t *dst, int32_t n) {
    for (int32_t i = 0; i < n; i++) {
        uint8_t b = src[i];
        uint8_t lead = (uint8_t)(((b & 0x80u) >> 1) | ((b & 0x80u) >> 2) | ((b & 0x80u) >> 3) |
                                 ((b & 0x08u) >> 1) | ((b & 0x08u) >> 2) | ((b & 0x08u) >> 3));
        dst[i] = (uint8_t)(b ^ lead);
    }
}

static uint8_t col05_order1_fwd(const uint8_t *src, uint8_t *dst, int32_t n) {
    uint32_t acc = 0u;
    for (int32_t i = 0; i < n; i++) { acc = (acc + (uint32_t)src[i]) & 0xFFu; dst[i] = (uint8_t)acc; }
    return (uint8_t)acc;
}

static int col05_order1_bwd(uint8_t *buf, int32_t n, uint8_t final_acc) {
    if (n <= 0) return (final_acc == 0u) ? SHARK_OK : SHARK_ERR_COL05_ORDER1_ACC;
    if (buf[n - 1] != final_acc) return SHARK_ERR_COL05_ORDER1_ACC;
    for (int32_t i = n - 1; i >= 1; i--) buf[i] = (uint8_t)(buf[i] - buf[i - 1]);
    return SHARK_OK;
}

static void col05_wave_fwd(const uint8_t *src, uint8_t *dst, int32_t n, int stones, uint8_t hist_out[32]) {
    memcpy(dst, src, (size_t)n);
    for (int s = 0; s < stones; s++) {
        uint32_t u_prev = 0u, u_curr = 0u;
        for (int32_t i = 0; i < n; i++) {
            uint32_t u_next = (2u * u_curr - u_prev + (uint32_t)dst[i]) & 0xFFu;
            dst[i] = (uint8_t)u_next; u_prev = u_curr; u_curr = u_next;
        }
        hist_out[s * 2 + 0] = (uint8_t)u_prev;
        hist_out[s * 2 + 1] = (uint8_t)u_curr;
    }
}

static void col05_wave_bwd(uint8_t *buf, int32_t n, int stones, const uint8_t *hist_in) {
    for (int s = stones - 1; s >= 0; s--) {
        uint32_t u_prev = hist_in[s * 2 + 0], u_curr = hist_in[s * 2 + 1];
        for (int32_t i = n - 1; i >= 0; i--) {
            uint32_t u_pp = (i >= 2) ? (uint32_t)buf[i - 2] : 0u;
            buf[i] = (uint8_t)((u_curr - 2u * u_prev + u_pp) & 0xFFu);
            u_curr = u_prev; u_prev = u_pp;
        }
    }
}

static int32_t col05_encode_subblock(const uint8_t *sub, int32_t n, uint8_t *dst, int32_t dst_cap) {
    if (dst_cap < 5 + n) return SHARK_ERR_DST_CAP;
    if (n < 256) { dst[0] = 0u; col05_wr_be32(dst + 1, (uint32_t)n); memcpy(dst + 5, sub, (size_t)n); return 5 + n; }
    int stride = col05_detect_stride(sub, n);
    if (stride < 1 || stride > 4) { dst[0] = 0u; col05_wr_be32(dst + 1, (uint32_t)n); memcpy(dst + 5, sub, (size_t)n); return 5 + n; }
    int32_t n_aligned = (n / stride) * stride, tail_len = n - n_aligned;
    if (n_aligned < stride * 64) { dst[0] = 0u; col05_wr_be32(dst + 1, (uint32_t)n); memcpy(dst + 5, sub, (size_t)n); return 5 + n; }

    int use_rol1 = 0;
    if (stride == 4) {
        int32_t pq = (n_aligned / 4 > 16384) ? 16384 : (n_aligned / 4);
        int64_t cr[256] = {0}, ct[256] = {0};
        for (int32_t q = 0; q < pq; q++) {
            const uint8_t *qp = sub + q * 4;
            cr[qp[3]]++;
            uint32_t u32 = shark_rd_le32(qp);
            ct[((u32 << 1) | (u32 >> 31)) >> 24]++;
        }
        int64_t a0 = 0, a1 = 0;
        for (int s = 0; s < 256; s++) { a0 += cr[s] * cr[s]; a1 += ct[s] * ct[s]; }
        if (a1 > a0) use_rol1 = 1;
    }

    int32_t col_len = n_aligned / stride, rans_cap = col_len + 2048;
    uint8_t *col = (uint8_t *)malloc((size_t)col_len), *coupled = (uint8_t *)malloc((size_t)col_len);
    uint8_t *wave_buf = (uint8_t *)malloc((size_t)col_len), *best_r = (uint8_t *)malloc((size_t)rans_cap), *cand_r = (uint8_t *)malloc((size_t)rans_cap);
    if (!col || !coupled || !wave_buf || !best_r || !cand_r) { free(col); free(coupled); free(wave_buf); free(best_r); free(cand_r); return SHARK_ERR_OOM; }

    int32_t out_pos = 5, any_comp = 0;
    dst[out_pos++] = (uint8_t)(stride | (use_rol1 << 4));
    dst[out_pos++] = (uint8_t)tail_len;
    if (tail_len > 0) { memcpy(dst + out_pos, sub + n_aligned, (size_t)tail_len); out_pos += tail_len; }

    for (int c_idx = 0; c_idx < stride; c_idx++) {
        if (use_rol1) {
            for (int32_t i = 0; i < col_len; i++) {
                uint32_t u32 = shark_rd_le32(sub + i * 4);
                col[i] = (uint8_t)(((u32 << 1) | (u32 >> 31)) >> (c_idx * 8));
            }
        } else {
            for (int32_t i = 0; i < col_len; i++) col[i] = sub[i * stride + c_idx];
        }
        if (col05_is_noisy_col(col, col_len)) {
            if (out_pos + 5 + col_len > dst_cap) { free(col); free(coupled); free(wave_buf); free(best_r); free(cand_r); return SHARK_ERR_DST_CAP; }
            dst[out_pos] = 0u; col05_wr_be32(dst + out_pos + 1, (uint32_t)col_len);
            memcpy(dst + out_pos + 5, col, (size_t)col_len); out_pos += 5 + col_len; continue;
        }
        col05_helix_involution(col, coupled, col_len);
        int best_mode = 1, best_hlen = 0;
        int32_t best_rlen = shark_rans256_enc(coupled, col_len, best_r, rans_cap);
        int32_t best_tot = (best_rlen > 0) ? best_rlen : (col_len + 1);
        uint8_t best_hist[32] = {0};

        uint8_t f_acc = col05_order1_fwd(coupled, wave_buf, col_len);
        int32_t rlen = shark_rans256_enc(wave_buf, col_len, cand_r, rans_cap);
        if (rlen > 0 && (1 + rlen) < best_tot) {
            best_mode = 5; best_tot = 1 + rlen; best_rlen = rlen; best_hlen = 1; best_hist[0] = f_acc;
            uint8_t *tmp = best_r; best_r = cand_r; cand_r = tmp;
        }
        const int num_opts = (stride >= 2) ? 3 : 2;
        const int mode_opts[3] = {2, 4, 3}, stone_opts[3] = {1, 4, 16};
        for (int opt = 0; opt < num_opts; opt++) {
            int stones = stone_opts[opt], hlen = stones * 2;
            uint8_t cur_hist[32] = {0};
            col05_wave_fwd(coupled, wave_buf, col_len, stones, cur_hist);
            rlen = shark_rans256_enc(wave_buf, col_len, cand_r, rans_cap);
            if (rlen > 0 && (hlen + rlen) < best_tot) {
                best_mode = mode_opts[opt]; best_tot = hlen + rlen; best_rlen = rlen; best_hlen = hlen;
                memcpy(best_hist, cur_hist, (size_t)hlen);
                uint8_t *tmp = best_r; best_r = cand_r; cand_r = tmp;
            }
        }
        if (best_tot >= col_len || best_rlen <= 0) {
            if (out_pos + 5 + col_len > dst_cap) { free(col); free(coupled); free(wave_buf); free(best_r); free(cand_r); return SHARK_ERR_DST_CAP; }
            dst[out_pos] = 0u; col05_wr_be32(dst + out_pos + 1, (uint32_t)col_len);
            memcpy(dst + out_pos + 5, col, (size_t)col_len); out_pos += 5 + col_len;
        } else {
            if (out_pos + 5 + best_tot > dst_cap) { free(col); free(coupled); free(wave_buf); free(best_r); free(cand_r); return SHARK_ERR_DST_CAP; }
            any_comp = 1; dst[out_pos] = (uint8_t)best_mode; col05_wr_be32(dst + out_pos + 1, (uint32_t)best_tot); out_pos += 5;
            if (best_hlen > 0) { memcpy(dst + out_pos, best_hist, (size_t)best_hlen); out_pos += best_hlen; }
            memcpy(dst + out_pos, best_r, (size_t)best_rlen); out_pos += best_rlen;
        }
    }
    free(col); free(coupled); free(wave_buf); free(best_r); free(cand_r);
    int32_t sub_plen = out_pos - 5;
    if (!any_comp || sub_plen >= n) { dst[0] = 0u; col05_wr_be32(dst + 1, (uint32_t)n); memcpy(dst + 5, sub, (size_t)n); return 5 + n; }
    dst[0] = 1u; col05_wr_be32(dst + 1, (uint32_t)sub_plen);
    return out_pos;
}

/**
 * @brief      COL_05 Stitched-Stride, IEEE-754 ROL1 & 1/4/16-Wave Cascade Encoder (REF_06_05_01).
 * @math       Stride s in {1..4} + IEEE-754 ROL1 + helix involution + 1/4/16-wave Z/256Z cascade.
 * @return     Compressed byte count (> 0) on success, or negative SHARK_ERR_* code (< 0) on error.
 */
SHARK_WORKER_API int32_t shark_worker_col_05_vortex_wave_fwd(
    const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap
) {
    if (!src || !dst || n < 256 || n > SHARK_MAX_CHUNK) return SHARK_ERR_NULL_OR_BOUNDS;
    if (dst_cap < n + 1024) return SHARK_ERR_DST_CAP;
    int32_t num_subs = (n + COL05_SUBBLOCK - 1) / COL05_SUBBLOCK;
    if (num_subs <= 0 || num_subs > 65535) return SHARK_ERR_NULL_OR_BOUNDS;
    col05_wr_be16(dst, (uint16_t)num_subs);
    int32_t out_pos = 2, any_sub = 0;
    for (int32_t off = 0; off < n; off += COL05_SUBBLOCK) {
        int32_t sub_len = (n - off > COL05_SUBBLOCK) ? COL05_SUBBLOCK : (n - off);
        if (out_pos + 9 + sub_len > dst_cap) return SHARK_ERR_DST_CAP;
        col05_wr_be32(dst + out_pos, (uint32_t)sub_len);
        int32_t written = col05_encode_subblock(src + off, sub_len, dst + out_pos + 4, dst_cap - (out_pos + 4));
        if (written < 5) return (written < 0) ? written : SHARK_ERR_MDL_BYPASS;
        if (dst[out_pos + 4] == 1u) any_sub = 1;
        else if (off == 0 && !any_sub) return SHARK_ERR_MDL_BYPASS;
        out_pos += 4 + written;
        if (out_pos >= n) return SHARK_ERR_MDL_BYPASS;
    }
    return (any_sub && out_pos < n) ? out_pos : SHARK_ERR_MDL_BYPASS;
}

/**
 * @brief      COL_05 Stitched-Stride, IEEE-754 ROL1 & 1/4/16-Wave Cascade Decoder (REF_06_05_01).
 * @invariant  Recovers exact byte sequence X of length expected_n (rc == SHARK_OK = 0).
 * @return     SHARK_OK (0) on exact reconstruction, or negative SHARK_ERR_* code (< 0) on error.
 */
SHARK_WORKER_API int32_t shark_worker_col_05_vortex_wave_inv(
    const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n
) {
    if (!src || !dst || expected_n < 0 || expected_n > SHARK_MAX_CHUNK || src_len < 2) return SHARK_ERR_NULL_OR_BOUNDS;
    uint16_t num_subs = col05_rd_be16(src);
    int32_t expected_subs = (expected_n + COL05_SUBBLOCK - 1) / COL05_SUBBLOCK;
    if (num_subs == 0u || (int32_t)num_subs != expected_subs) return SHARK_ERR_COL05_SUBHDR;
    int32_t pos = 2, dst_pos = 0;
    for (uint16_t s_idx = 0; s_idx < num_subs; s_idx++) {
        if (pos > src_len - 9) return SHARK_ERR_COL05_SUBHDR;
        uint32_t sub_orig = col05_rd_be32(src + pos);
        uint8_t sub_mode = src[pos + 4];
        uint32_t sub_plen = col05_rd_be32(src + pos + 5);
        pos += 9;
        if (sub_orig == 0u || sub_orig > (uint32_t)COL05_SUBBLOCK || dst_pos + (int32_t)sub_orig > expected_n || sub_plen > (uint32_t)(src_len - pos)) return SHARK_ERR_COL05_SUBHDR;
        const uint8_t *spay = src + pos;
        pos += (int32_t)sub_plen;
        if (sub_mode == 0u) { if (sub_plen != sub_orig) return SHARK_ERR_COL05_SUBHDR; memcpy(dst + dst_pos, spay, (size_t)sub_orig); dst_pos += (int32_t)sub_orig; continue; }
        if (sub_mode != 1u || sub_plen < 2u) return SHARK_ERR_COL05_SUBHDR;
        uint8_t flags = spay[0], tail_len = spay[1];
        int stride = (int)(flags & 0x0Fu), use_rol1 = (int)((flags >> 4) & 0x01u);
        if ((flags & 0xE0u) != 0u || stride < 1 || stride > 4 || (use_rol1 != 0 && stride != 4)) return SHARK_ERR_COL05_STRIDE_FLAGS;
        int32_t spos = 2;
        if ((int32_t)tail_len > (int32_t)sub_plen - spos) return SHARK_ERR_COL05_STRIDE_FLAGS;
        const uint8_t *tail_ptr = spay + spos; spos += (int32_t)tail_len;
        int32_t n_aligned = ((int32_t)sub_orig / stride) * stride;
        if (n_aligned + (int32_t)tail_len != (int32_t)sub_orig || n_aligned < stride * 64) return SHARK_ERR_COL05_STRIDE_FLAGS;
        int32_t col_len = n_aligned / stride;
        uint8_t *col_buf = (uint8_t *)malloc((size_t)col_len), *tmp_buf = (uint8_t *)malloc((size_t)col_len);
        if (!col_buf || !tmp_buf) { free(col_buf); free(tmp_buf); return SHARK_ERR_OOM; }
        uint8_t *out_sub = dst + dst_pos;
        for (int c_idx = 0; c_idx < stride; c_idx++) {
            if (spos > (int32_t)sub_plen - 5) { free(col_buf); free(tmp_buf); return SHARK_ERR_COL05_SUBHDR; }
            uint8_t c_mode = spay[spos];
            uint32_t pay_len = col05_rd_be32(spay + spos + 1); spos += 5;
            if (pay_len == 0u || pay_len > (uint32_t)((int32_t)sub_plen - spos)) { free(col_buf); free(tmp_buf); return SHARK_ERR_COL05_SUBHDR; }
            const uint8_t *cpay = spay + spos; spos += (int32_t)pay_len;
            if (c_mode == 0u) {
                if ((int32_t)pay_len != col_len) { free(col_buf); free(tmp_buf); return SHARK_ERR_COL05_SUBHDR; }
                for (int32_t i = 0; i < col_len; i++) out_sub[i * stride + c_idx] = cpay[i];
            } else if (c_mode == 1u) {
                if (shark_rans256_dec(cpay, (int32_t)pay_len, tmp_buf, col_len) != 0) { free(col_buf); free(tmp_buf); return SHARK_ERR_COL05_RANS_DEC; }
                col05_helix_involution(tmp_buf, col_buf, col_len);
                for (int32_t i = 0; i < col_len; i++) out_sub[i * stride + c_idx] = col_buf[i];
            } else if (c_mode == 2u || c_mode == 3u || c_mode == 4u) {
                int stones = (c_mode == 2u) ? 1 : ((c_mode == 4u) ? 4 : 16), hlen = stones * 2;
                if ((int32_t)pay_len <= hlen || shark_rans256_dec(cpay + hlen, (int32_t)pay_len - hlen, tmp_buf, col_len) != 0) { free(col_buf); free(tmp_buf); return SHARK_ERR_COL05_RANS_DEC; }
                col05_wave_bwd(tmp_buf, col_len, stones, cpay);
                col05_helix_involution(tmp_buf, col_buf, col_len);
                for (int32_t i = 0; i < col_len; i++) out_sub[i * stride + c_idx] = col_buf[i];
            } else if (c_mode == 5u) {
                if ((int32_t)pay_len <= 1 || shark_rans256_dec(cpay + 1, (int32_t)pay_len - 1, tmp_buf, col_len) != 0) { free(col_buf); free(tmp_buf); return SHARK_ERR_COL05_RANS_DEC; }
                if (col05_order1_bwd(tmp_buf, col_len, cpay[0]) != SHARK_OK) { free(col_buf); free(tmp_buf); return SHARK_ERR_COL05_ORDER1_ACC; }
                col05_helix_involution(tmp_buf, col_buf, col_len);
                for (int32_t i = 0; i < col_len; i++) out_sub[i * stride + c_idx] = col_buf[i];
            } else { free(col_buf); free(tmp_buf); return SHARK_ERR_COL05_SUBHDR; }
        }
        free(col_buf); free(tmp_buf);
        if (spos != (int32_t)sub_plen) return SHARK_ERR_COL05_TRAIL_MISMATCH;
        if (use_rol1 == 1) {
            for (int32_t q = 0; q < col_len; q++) {
                uint32_t rot = shark_rd_le32(out_sub + q * 4);
                shark_wr_le32(out_sub + q * 4, (rot >> 1) | (rot << 31));
            }
        }
        if (tail_len > 0u) memcpy(out_sub + n_aligned, tail_ptr, (size_t)tail_len);
        dst_pos += (int32_t)sub_orig;
    }
    return (pos == src_len && dst_pos == expected_n) ? SHARK_OK : SHARK_ERR_COL05_TRAIL_MISMATCH;
}

