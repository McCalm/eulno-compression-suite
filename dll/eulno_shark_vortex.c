/* ==============================================================================
 * FILE:         dll/eulno_shark_vortex.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       C99 Pure-Integer Auto-Stride Helix + Wave & rANS-256 Core (B1 Vortex)
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.2.0-beta (SHARK_VORTEX_ECR_S1_S3)
 * DATE:         2026-12-03 06:15
 * ============================================================================== */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define EULNO_EXPORT __declspec(dllexport)
#else
#define EULNO_EXPORT __attribute__((visibility("default")))
#endif

enum {
    VORTEX_RANS_BITS  = 12u,
    VORTEX_RANS_M     = 4096u,
    VORTEX_RANS_L     = 65536u,
    VORTEX_MAX_CHUNK  = 67108864,
    VORTEX_SUBBLOCK   = 8388608
};

static inline uint16_t rd_be16(const uint8_t *p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}
static inline uint32_t rd_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  | (uint32_t)p[3];
}
static inline void wr_be16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)((v >> 8) & 0xFFu);
    p[1] = (uint8_t)(v & 0xFFu);
}
static inline void wr_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)((v >> 24) & 0xFFu);
    p[1] = (uint8_t)((v >> 16) & 0xFFu);
    p[2] = (uint8_t)((v >> 8)  & 0xFFu);
    p[3] = (uint8_t)(v & 0xFFu);
}
static inline uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static inline uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline void wr_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}
static inline void wr_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void normalize_freqs_256_c(const uint64_t counts[256], uint16_t freqs[256]) {
    uint64_t total = 0, max_cnt = 0;
    int nz_count = 0, max_sym = 0;
    for (int s = 0; s < 256; s++) {
        freqs[s] = 0u;
        if (counts[s] > 0u) {
            total += counts[s]; nz_count++;
            if (counts[s] > max_cnt) { max_cnt = counts[s]; max_sym = s; }
        }
    }
    if (nz_count == 0 || total == 0u) {
        for (int s = 0; s < 256; s++) freqs[s] = (uint16_t)(VORTEX_RANS_M / 256u);
        return;
    }
    int32_t sum_f = 0;
    for (int s = 0; s < 256; s++) {
        if (counts[s] > 0u) {
            uint64_t sc = (counts[s] * (uint64_t)VORTEX_RANS_M) / total;
            freqs[s] = (sc < 1u) ? 1u : (uint16_t)sc;
            sum_f += (int32_t)freqs[s];
        }
    }
    int32_t diff = (int32_t)VORTEX_RANS_M - sum_f;
    if (diff > 0) freqs[max_sym] = (uint16_t)((int32_t)freqs[max_sym] + diff);
    else if (diff < 0) {
        int32_t rem = -diff;
        while (rem > 0) {
            int best_s = -1; uint16_t best_f = 1u;
            for (int s = 0; s < 256; s++) if (freqs[s] > best_f) { best_f = freqs[s]; best_s = s; }
            if (best_s < 0) break;
            int32_t avail = (int32_t)freqs[best_s] - 1;
            int32_t take = (rem < avail) ? rem : avail;
            freqs[best_s] = (uint16_t)((int32_t)freqs[best_s] - take);
            rem -= take;
        }
    }
}

EULNO_EXPORT int32_t eulno_vortex_rans256_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap) {
    if (!dst || n < 0 || n > VORTEX_MAX_CHUNK || dst_cap < 4) return -1;
    if (n == 0) { wr_le32(dst, 0u); return 4; }
    if (!src) return -1;
    uint64_t counts[256] = {0};
    for (int32_t i = 0; i < n; i++) counts[src[i]]++;
    uint16_t freqs[256], cum[257];
    normalize_freqs_256_c(counts, freqs);
    cum[0] = 0u;
    for (int s = 0; s < 256; s++) cum[s + 1] = (uint16_t)(cum[s] + freqs[s]);
    int32_t hdr_pos = 40;
    if (dst_cap < hdr_pos + 512) return -2;
    memset(dst + 8, 0, 32u);
    for (int s = 0; s < 256; s++) {
        if (freqs[s] > 0u) {
            dst[8 + (s >> 3)] |= (uint8_t)(1u << (s & 7));
            if (hdr_pos + 2 > dst_cap) return -2;
            wr_le16(dst + hdr_pos, freqs[s]); hdr_pos += 2;
        }
    }
    uint32_t state = VORTEX_RANS_L;
    int32_t out_pos = hdr_pos;
    for (int32_t i = n - 1; i >= 0; i--) {
        uint8_t s = src[i]; uint32_t f = freqs[s], c = cum[s];
        uint32_t x_max = ((VORTEX_RANS_L >> VORTEX_RANS_BITS) << 16) * f;
        while (state >= x_max) {
            if (out_pos + 2 > dst_cap) return -2;
            wr_le16(dst + out_pos, (uint16_t)(state & 0xFFFFu)); out_pos += 2; state >>= 16;
        }
        state = ((state / f) << VORTEX_RANS_BITS) + (state % f) + c;
    }
    wr_le32(dst + 0, (uint32_t)n); wr_le32(dst + 4, state);
    return out_pos;
}

EULNO_EXPORT int32_t eulno_vortex_rans256_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n) {
    if (!src || src_len < 4 || expected_n < 0 || expected_n > VORTEX_MAX_CHUNK) return -1;
    uint32_t n = rd_le32(src);
    if ((int32_t)n != expected_n) return -1;
    if (n == 0u) return (src_len == 4) ? 0 : -1;
    if (!dst || src_len < 40) return -1;
    uint32_t state = rd_le32(src + 4), sum_f = 0;
    uint16_t freqs[256] = {0}, cum[257];
    uint8_t slot2sym[VORTEX_RANS_M];
    int32_t pos = 40;
    for (int s = 0; s < 256; s++) {
        if ((src[8 + (s >> 3)] >> (s & 7)) & 1u) {
            if (pos + 2 > src_len) return -2;
            uint16_t f = rd_le16(src + pos); pos += 2;
            if (f == 0u || sum_f + (uint32_t)f > VORTEX_RANS_M) return -2;
            freqs[s] = f;
            for (uint32_t k = 0; k < (uint32_t)f; k++) slot2sym[sum_f + k] = (uint8_t)s;
            sum_f += (uint32_t)f;
        }
    }
    if (sum_f != VORTEX_RANS_M) return -2;
    cum[0] = 0u;
    for (int s = 0; s < 256; s++) cum[s + 1] = (uint16_t)(cum[s] + freqs[s]);
    int32_t s_pos = src_len;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t slot = state & (VORTEX_RANS_M - 1u);
        uint8_t s = slot2sym[slot]; dst[i] = s;
        state = (uint32_t)freqs[s] * (state >> VORTEX_RANS_BITS) + (slot - (uint32_t)cum[s]);
        while (state < VORTEX_RANS_L && s_pos > pos) {
            if (s_pos < pos + 2) return -3;
            s_pos -= 2; state = (state << 16) | (uint32_t)src[s_pos] | ((uint32_t)src[s_pos + 1] << 8);
        }
    }
    return (state == VORTEX_RANS_L && s_pos == pos) ? 0 : -4;
}
static int detect_stitched_stride_c(const uint8_t *arr, int32_t n) {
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
    for (int32_t i = 1; i < s_len; i++) {
        int32_t diff = (int32_t)sample[i] - (int32_t)sample[i - 1];
        d1 += (diff < 0) ? -diff : diff;
    }
    if (d1 == 0) return 4;
    for (int32_t i = 2; i < s_len; i++) { int32_t diff = (int32_t)sample[i] - (int32_t)sample[i - 2]; d2 += (diff < 0) ? -diff : diff; }
    for (int32_t i = 3; i < s_len; i++) { int32_t diff = (int32_t)sample[i] - (int32_t)sample[i - 3]; d3 += (diff < 0) ? -diff : diff; }
    for (int32_t i = 4; i < s_len; i++) { int32_t diff = (int32_t)sample[i] - (int32_t)sample[i - 4]; d4 += (diff < 0) ? -diff : diff; }

    int64_t min_lane4 = 0, min_lane3 = 0, min_lane2 = 0;
    for (int k = 0; k < 4; k++) {
        int64_t ls = 0;
        for (int32_t i = k + 4; i < s_len; i += 4) { int32_t d = (int32_t)sample[i] - (int32_t)sample[i - 4]; ls += (d < 0) ? -d : d; }
        ls *= 4; if (k == 0 || ls < min_lane4) min_lane4 = ls;
    }
    for (int k = 0; k < 3; k++) {
        int64_t ls = 0;
        for (int32_t i = k + 3; i < s_len; i += 3) { int32_t d = (int32_t)sample[i] - (int32_t)sample[i - 3]; ls += (d < 0) ? -d : d; }
        ls *= 3; if (k == 0 || ls < min_lane3) min_lane3 = ls;
    }
    for (int k = 0; k < 2; k++) {
        int64_t ls = 0;
        for (int32_t i = k + 2; i < s_len; i += 2) { int32_t d = (int32_t)sample[i] - (int32_t)sample[i - 2]; ls += (d < 0) ? -d : d; }
        ls *= 2; if (k == 0 || ls < min_lane2) min_lane2 = ls;
    }

    if ((d4 * 105 < d2 * 100 && d4 * 105 < d1 * 100) ||
        (min_lane4 * 115 < d1 * 100 && min_lane4 <= min_lane2 && min_lane4 <= min_lane3)) return 4;
    if ((d2 * 105 < d1 * 100) || (min_lane2 * 115 < d1 * 100 && min_lane2 <= min_lane3)) return 2;
    if ((d3 * 105 < d1 * 100) || (min_lane3 * 115 < d1 * 100)) return 3;
    return 1;
}

static int is_noisy_column_idle_c(const uint8_t *col, int32_t n) {
    if (n < 1024) return 0;
    int32_t m = (n > 16384) ? 16384 : n;
    int64_t cnt0[256] = {0}, cnt1[256] = {0};
    cnt0[col[0]]++;
    for (int32_t i = 1; i < m; i++) {
        cnt0[col[i]]++;
        cnt1[(uint8_t)(col[i] - col[i - 1])]++;
    }
    int64_t coinc0 = 0, coinc1 = 0;
    for (int s = 0; s < 256; s++) {
        coinc0 += cnt0[s] * cnt0[s];
        coinc1 += cnt1[s] * cnt1[s];
    }
    int64_t thresh0 = (int64_t)103 * (int64_t)m * (int64_t)m;
    int64_t thresh1 = (int64_t)104 * (int64_t)(m - 1) * (int64_t)(m - 1);
    return ((int64_t)25600 * coinc0 < thresh0) && ((int64_t)25600 * coinc1 < thresh1);
}

static void helix_involution_l1_c(const uint8_t *src, uint8_t *dst, int32_t n) {
    for (int32_t i = 0; i < n; i++) {
        uint8_t b = src[i];
        uint8_t lead = (uint8_t)(((b & 0x80u) >> 1) | ((b & 0x80u) >> 2) | ((b & 0x80u) >> 3) |
                                 ((b & 0x08u) >> 1) | ((b & 0x08u) >> 2) | ((b & 0x08u) >> 3));
        dst[i] = (uint8_t)(b ^ lead);
    }
}

static uint8_t order1_integrator_fwd_c(const uint8_t *src, uint8_t *dst, int32_t n) {
    uint32_t acc = 0u;
    for (int32_t i = 0; i < n; i++) {
        acc = (acc + (uint32_t)src[i]) & 0xFFu;
        dst[i] = (uint8_t)acc;
    }
    return (uint8_t)acc;
}

static int order1_integrator_bwd_c(uint8_t *buf, int32_t n, uint8_t final_acc) {
    if (n <= 0) return (final_acc == 0u) ? 0 : -2;
    if (buf[n - 1] != final_acc) return -2;
    for (int32_t i = n - 1; i >= 1; i--) {
        buf[i] = (uint8_t)(buf[i] - buf[i - 1]);
    }
    return 0;
}

static void wave_cascade_fwd_c(const uint8_t *src, uint8_t *dst, int32_t n, int stones, uint8_t hist_out[32]) {
    memcpy(dst, src, (size_t)n);
    for (int s = 0; s < stones; s++) {
        uint32_t u_prev = 0u, u_curr = 0u;
        for (int32_t i = 0; i < n; i++) {
            uint32_t u_next = (2u * u_curr - u_prev + (uint32_t)dst[i]) & 0xFFu;
            dst[i] = (uint8_t)u_next;
            u_prev = u_curr;
            u_curr = u_next;
        }
        hist_out[s * 2 + 0] = (uint8_t)u_prev;
        hist_out[s * 2 + 1] = (uint8_t)u_curr;
    }
}

static void wave_cascade_bwd_c(uint8_t *buf, int32_t n, int stones, const uint8_t *hist_in) {
    for (int s = stones - 1; s >= 0; s--) {
        uint32_t u_prev = hist_in[s * 2 + 0], u_curr = hist_in[s * 2 + 1];
        for (int32_t i = n - 1; i >= 0; i--) {
            uint32_t u_pp = (i >= 2) ? (uint32_t)buf[i - 2] : 0u;
            buf[i] = (uint8_t)((u_curr - 2u * u_prev + u_pp) & 0xFFu);
            u_curr = u_prev; u_prev = u_pp;
        }
    }
}
static int32_t encode_subblock_c(const uint8_t *sub, int32_t n, uint8_t *dst, int32_t dst_cap) {
    if (dst_cap < 5 + n) return -2;
    if (n < 256) {
        dst[0] = 0u; wr_be32(dst + 1, (uint32_t)n); memcpy(dst + 5, sub, (size_t)n); return 5 + n;
    }

    int stride = detect_stitched_stride_c(sub, n);
    if (stride < 1 || stride > 4) {
        dst[0] = 0u; wr_be32(dst + 1, (uint32_t)n); memcpy(dst + 5, sub, (size_t)n); return 5 + n;
    }

    int32_t n_aligned = (n / stride) * stride;
    int32_t tail_len = n - n_aligned;
    if (n_aligned < stride * 64) {
        dst[0] = 0u; wr_be32(dst + 1, (uint32_t)n); memcpy(dst + 5, sub, (size_t)n); return 5 + n;
    }

    int use_rol1 = 0;
    if (stride == 4) {
        int32_t probe_quads = (n_aligned / 4 > 16384) ? 16384 : (n_aligned / 4);
        int64_t cnt_raw[256] = {0}, cnt_rot[256] = {0};
        for (int32_t q = 0; q < probe_quads; q++) {
            const uint8_t *qp = sub + q * 4;
            cnt_raw[qp[3]]++;
            uint32_t u32 = (uint32_t)qp[0] | ((uint32_t)qp[1] << 8) |
                           ((uint32_t)qp[2] << 16) | ((uint32_t)qp[3] << 24);
            uint32_t rot = (u32 << 1) | (u32 >> 31);
            cnt_rot[(rot >> 24) & 0xFFu]++;
        }
        int64_t coinc_raw = 0, coinc_rot = 0;
        for (int s = 0; s < 256; s++) { coinc_raw += cnt_raw[s] * cnt_raw[s]; coinc_rot += cnt_rot[s] * cnt_rot[s]; }
        if (coinc_rot > coinc_raw) use_rol1 = 1;
    }

    int32_t col_len = n_aligned / stride;
    int32_t rans_cap = col_len + 2048;
    uint8_t *col      = (uint8_t *)malloc((size_t)col_len);
    uint8_t *coupled  = (uint8_t *)malloc((size_t)col_len);
    uint8_t *wave_buf = (uint8_t *)malloc((size_t)col_len);
    uint8_t *best_r   = (uint8_t *)malloc((size_t)rans_cap);
    uint8_t *cand_r   = (uint8_t *)malloc((size_t)rans_cap);
    if (!col || !coupled || !wave_buf || !best_r || !cand_r) {
        free(col); free(coupled); free(wave_buf); free(best_r); free(cand_r); return -3;
    }

    int32_t out_pos = 5;
    dst[out_pos++] = (uint8_t)(stride | (use_rol1 << 4));
    dst[out_pos++] = (uint8_t)tail_len;
    if (tail_len > 0) { memcpy(dst + out_pos, sub + n_aligned, (size_t)tail_len); out_pos += tail_len; }

    int any_compressed = 0;
    for (int c_idx = 0; c_idx < stride; c_idx++) {
        if (use_rol1) {
            for (int32_t i = 0; i < col_len; i++) {
                const uint8_t *qp = sub + i * 4;
                uint32_t u32 = (uint32_t)qp[0] | ((uint32_t)qp[1] << 8) |
                               ((uint32_t)qp[2] << 16) | ((uint32_t)qp[3] << 24);
                uint32_t rot = (u32 << 1) | (u32 >> 31);
                col[i] = (uint8_t)((rot >> (c_idx * 8)) & 0xFFu);
            }
        } else {
            for (int32_t i = 0; i < col_len; i++) col[i] = sub[i * stride + c_idx];
        }

        if (is_noisy_column_idle_c(col, col_len)) {
            if (out_pos + 5 + col_len > dst_cap) {
                free(col); free(coupled); free(wave_buf); free(best_r); free(cand_r); return -2;
            }
            dst[out_pos] = 0u; wr_be32(dst + out_pos + 1, (uint32_t)col_len);
            memcpy(dst + out_pos + 5, col, (size_t)col_len); out_pos += 5 + col_len; continue;
        }

        helix_involution_l1_c(col, coupled, col_len);
        int best_mode = 1;
        int32_t best_rlen = eulno_vortex_rans256_encode(coupled, col_len, best_r, rans_cap);
        int32_t best_tot = (best_rlen > 0) ? best_rlen : (col_len + 1);
        int best_hlen = 0;
        uint8_t best_hist[32] = {0};

        /* c_mode = 5: Order-1 Plateau Integrator (1B history) */
        {
            uint8_t f_acc = order1_integrator_fwd_c(coupled, wave_buf, col_len);
            int32_t rlen = eulno_vortex_rans256_encode(wave_buf, col_len, cand_r, rans_cap);
            if (rlen > 0 && (1 + rlen) < best_tot) {
                best_mode = 5; best_tot = 1 + rlen; best_rlen = rlen; best_hlen = 1; best_hist[0] = f_acc;
                uint8_t *tmp = best_r; best_r = cand_r; cand_r = tmp;
            }
        }

        /* Wave cascades: k=1 (mode 2), k=4 (mode 4), k=16 (mode 3, only S>=2 against 1B turbulence) */
        const int num_opts = (stride >= 2) ? 3 : 2;
        const int mode_opts[3]  = {2, 4, 3};
        const int stone_opts[3] = {1, 4, 16};
        for (int opt = 0; opt < num_opts; opt++) {
            int stones = stone_opts[opt], hlen = stones * 2;
            uint8_t cur_hist[32] = {0};
            wave_cascade_fwd_c(coupled, wave_buf, col_len, stones, cur_hist);
            int32_t rlen = eulno_vortex_rans256_encode(wave_buf, col_len, cand_r, rans_cap);
            if (rlen > 0 && (hlen + rlen) < best_tot) {
                best_mode = mode_opts[opt]; best_tot = hlen + rlen; best_rlen = rlen; best_hlen = hlen;
                memcpy(best_hist, cur_hist, (size_t)hlen);
                uint8_t *tmp = best_r; best_r = cand_r; cand_r = tmp;
            }
        }

        if (best_tot >= col_len || best_rlen <= 0) {
            if (out_pos + 5 + col_len > dst_cap) {
                free(col); free(coupled); free(wave_buf); free(best_r); free(cand_r); return -2;
            }
            dst[out_pos] = 0u; wr_be32(dst + out_pos + 1, (uint32_t)col_len);
            memcpy(dst + out_pos + 5, col, (size_t)col_len); out_pos += 5 + col_len;
        } else {
            if (out_pos + 5 + best_tot > dst_cap) {
                free(col); free(coupled); free(wave_buf); free(best_r); free(cand_r); return -2;
            }
            any_compressed = 1;
            dst[out_pos] = (uint8_t)best_mode; wr_be32(dst + out_pos + 1, (uint32_t)best_tot); out_pos += 5;
            if (best_hlen > 0) { memcpy(dst + out_pos, best_hist, (size_t)best_hlen); out_pos += best_hlen; }
            memcpy(dst + out_pos, best_r, (size_t)best_rlen); out_pos += best_rlen;
        }
    }

    free(col); free(coupled); free(wave_buf); free(best_r); free(cand_r);
    int32_t sub_payload_len = out_pos - 5;
    if (!any_compressed || sub_payload_len >= n) {
        dst[0] = 0u; wr_be32(dst + 1, (uint32_t)n); memcpy(dst + 5, sub, (size_t)n); return 5 + n;
    }
    dst[0] = 1u; wr_be32(dst + 1, (uint32_t)sub_payload_len);
    return out_pos;
}

EULNO_EXPORT int32_t eulno_vortex_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap) {
    if (!src || !dst || n < 256 || n > VORTEX_MAX_CHUNK || dst_cap < n + 1024) return 0;
    int32_t num_subs = (n + VORTEX_SUBBLOCK - 1) / VORTEX_SUBBLOCK;
    if (num_subs <= 0 || num_subs > 65535) return 0;
    wr_be16(dst, (uint16_t)num_subs);
    int32_t out_pos = 2;
    int any_sub_compressed = 0;
    for (int32_t off = 0; off < n; off += VORTEX_SUBBLOCK) {
        int32_t sub_len = (n - off > VORTEX_SUBBLOCK) ? VORTEX_SUBBLOCK : (n - off);
        if (out_pos + 9 + sub_len > dst_cap) return 0;
        wr_be32(dst + out_pos, (uint32_t)sub_len);
        int32_t written = encode_subblock_c(src + off, sub_len, dst + out_pos + 4, dst_cap - (out_pos + 4));
        if (written < 5) return 0;
        if (dst[out_pos + 4] == 1u) any_sub_compressed = 1;
        else if (off == 0 && !any_sub_compressed) return 0;
        out_pos += 4 + written;
        if (out_pos >= n) return 0;
    }
    return (any_sub_compressed && out_pos < n) ? out_pos : 0;
}

EULNO_EXPORT int32_t eulno_vortex_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n) {
    if (!src || !dst || expected_n < 0 || expected_n > VORTEX_MAX_CHUNK || src_len < 2) return -1;
    uint16_t num_subs = rd_be16(src);
    int32_t expected_subs = (expected_n + VORTEX_SUBBLOCK - 1) / VORTEX_SUBBLOCK;
    if (num_subs == 0u || (int32_t)num_subs != expected_subs) return -1;
    int32_t pos = 2, dst_pos = 0;
    for (uint16_t s_idx = 0; s_idx < num_subs; s_idx++) {
        if (pos > src_len - 9) return -2;
        uint32_t sub_orig = rd_be32(src + pos);
        uint8_t  sub_mode = src[pos + 4];
        uint32_t sub_plen = rd_be32(src + pos + 5);
        pos += 9;
        if (sub_orig == 0u || sub_orig > (uint32_t)VORTEX_SUBBLOCK ||
            dst_pos + (int32_t)sub_orig > expected_n || sub_plen > (uint32_t)(src_len - pos)) return -2;
        const uint8_t *spay = src + pos;
        pos += (int32_t)sub_plen;
        if (sub_mode == 0u) {
            if (sub_plen != sub_orig) return -2;
            memcpy(dst + dst_pos, spay, (size_t)sub_orig); dst_pos += (int32_t)sub_orig; continue;
        }
        if (sub_mode != 1u || sub_plen < 2u) return -2;
        uint8_t flags_byte = spay[0], tail_len = spay[1];
        int stride = (int)(flags_byte & 0x0Fu), use_rol1 = (int)((flags_byte >> 4) & 0x01u);
        if ((flags_byte & 0xE0u) != 0u || stride < 1 || stride > 4) return -2;
        if (use_rol1 != 0 && stride != 4) return -1;
        int32_t spos = 2;
        if ((int32_t)tail_len > (int32_t)sub_plen - spos) return -2;
        const uint8_t *tail_ptr = spay + spos;
        spos += (int32_t)tail_len;
        int32_t n_aligned = ((int32_t)sub_orig / stride) * stride;
        if (n_aligned + (int32_t)tail_len != (int32_t)sub_orig || n_aligned < stride * 64) return -2;
        int32_t col_len = n_aligned / stride;
        uint8_t *col_buf = (uint8_t *)malloc((size_t)col_len), *tmp_buf = (uint8_t *)malloc((size_t)col_len);
        if (!col_buf || !tmp_buf) { free(col_buf); free(tmp_buf); return -3; }
        uint8_t *out_sub = dst + dst_pos;
        for (int c_idx = 0; c_idx < stride; c_idx++) {
            if (spos > (int32_t)sub_plen - 5) { free(col_buf); free(tmp_buf); return -2; }
            uint8_t c_mode = spay[spos];
            uint32_t pay_len = rd_be32(spay + spos + 1);
            spos += 5;
            if (pay_len == 0u || pay_len > (uint32_t)((int32_t)sub_plen - spos)) { free(col_buf); free(tmp_buf); return -2; }
            const uint8_t *cpay = spay + spos;
            spos += (int32_t)pay_len;
            if (c_mode == 0u) {
                if ((int32_t)pay_len != col_len) {
                    free(col_buf); free(tmp_buf);
                    return -2;
                }
                for (int32_t i = 0; i < col_len; i++) {
                    out_sub[i * stride + c_idx] = cpay[i];
                }
            } else if (c_mode == 1u) {
                if (eulno_vortex_rans256_decode(cpay, (int32_t)pay_len, tmp_buf, col_len) != 0) {
                    free(col_buf); free(tmp_buf);
                    return -4;
                }
                helix_involution_l1_c(tmp_buf, col_buf, col_len);
                for (int32_t i = 0; i < col_len; i++) {
                    out_sub[i * stride + c_idx] = col_buf[i];
                }
            } else if (c_mode == 2u || c_mode == 3u || c_mode == 4u) {
                int stones = (c_mode == 2u) ? 1 : ((c_mode == 4u) ? 4 : 16);
                int32_t hlen = stones * 2;
                if ((int32_t)pay_len <= hlen) {
                    free(col_buf); free(tmp_buf);
                    return -2;
                }
                if (eulno_vortex_rans256_decode(cpay + hlen, (int32_t)pay_len - hlen, tmp_buf, col_len) != 0) {
                    free(col_buf); free(tmp_buf);
                    return -4;
                }
                wave_cascade_bwd_c(tmp_buf, col_len, stones, cpay);
                helix_involution_l1_c(tmp_buf, col_buf, col_len);
                for (int32_t i = 0; i < col_len; i++) {
                    out_sub[i * stride + c_idx] = col_buf[i];
                }
            } else if (c_mode == 5u) {
                if ((int32_t)pay_len <= 1) {
                    free(col_buf); free(tmp_buf);
                    return -2;
                }
                if (eulno_vortex_rans256_decode(cpay + 1, (int32_t)pay_len - 1, tmp_buf, col_len) != 0) {
                    free(col_buf); free(tmp_buf);
                    return -4;
                }
                if (order1_integrator_bwd_c(tmp_buf, col_len, cpay[0]) != 0) {
                    free(col_buf); free(tmp_buf);
                    return -4;
                }
                helix_involution_l1_c(tmp_buf, col_buf, col_len);
                for (int32_t i = 0; i < col_len; i++) {
                    out_sub[i * stride + c_idx] = col_buf[i];
                }
            } else {
                free(col_buf); free(tmp_buf);
                return -2;
            }
        }
        free(col_buf); free(tmp_buf);
        if (spos != (int32_t)sub_plen) return -2;
        if (use_rol1 == 1) {
            for (int32_t q = 0; q < col_len; q++) {
                uint8_t *qp = out_sub + q * 4;
                uint32_t rot = (uint32_t)qp[0] | ((uint32_t)qp[1] << 8) |
                               ((uint32_t)qp[2] << 16) | ((uint32_t)qp[3] << 24);
                uint32_t orig = (rot >> 1) | (rot << 31);
                qp[0] = (uint8_t)(orig & 0xFFu);
                qp[1] = (uint8_t)((orig >> 8) & 0xFFu);
                qp[2] = (uint8_t)((orig >> 16) & 0xFFu);
                qp[3] = (uint8_t)((orig >> 24) & 0xFFu);
            }
        }
        if (tail_len > 0u) memcpy(out_sub + n_aligned, tail_ptr, (size_t)tail_len);
        dst_pos += (int32_t)sub_orig;
    }
    return (pos == src_len && dst_pos == expected_n) ? 0 : -5;
}
