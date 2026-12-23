/* ==============================================================================
 * FILE:         dll/shark_col_01.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * CODENAME:     EULNO
 * PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
 * MODULE:       COL_01 — 17-Expert Context-Adaptive rANS-256 Bit-Mixer & LZP Collector
 * VERSION:      v2.1.0-beta
 * DATE:         2026-12-23 04:04
 *
 * DESCRIPTION:  Canonical implementation of COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01
 *               (see REF_INDEX.md § 16). Performs lossless bit-level entropy coding
 *               over a 256-symbol frequency-ranked alphabet using 17 domain-specific
 *               integer probability experts (Order-0..6, Skip-Gram, Word/Number
 *               hashes, Indirect contexts, Pyramid curvature, dual Ring-Match, and
 *               up to 256-KiB LZP long-range match prediction).
 *
 *               Mathematical Model:
 *               Each bit probability p_k in [1..4095] (12-bit precision M = 4096) is
 *               transformed into the symmetric logit domain via integer Q16
 *               stretch(p) = round(256 * ln(p / (4096 - p))), linearly combined across
 *               64 adaptive context regimes w_r in Z^17, squashed back via integer
 *               logistic interpolation, refined by a 2-stage Adaptive Probability
 *               Map (APM1, APM2), and encoded backward with a 32-bit Asymmetric
 *               Numeral Systems (rANS, L = 2^16, 16-bit renormalization) coder.
 *               Complexity: O(N) time and bounded arena RAM; strictly 0 float (§ 1).
 * ============================================================================== */

#include "shark_worker_internal.h"

static int32_t col01_build_header(
    const uint8_t * SHARK_RESTRICT src, int32_t n, uint8_t * SHARK_RESTRICT b2r, uint8_t * SHARK_RESTRICT r2b,
    uint8_t * SHARK_RESTRICT c1_tbl, uint8_t * SHARK_RESTRICT coupled_map, uint8_t * SHARK_RESTRICT out_hdr
) {
    uint32_t *cnt = calloc(256, sizeof(uint32_t)), *pcnt = calloc(65536, sizeof(uint32_t));
    uint8_t *used = calloc(256, 1), *p_used = calloc(65536, 1), *p_buf = malloc(512 * 3);
    if (!cnt || !pcnt || !used || !p_used || !p_buf) {
        free(cnt); free(pcnt); free(used); free(p_used); free(p_buf);
        return SHARK_ERR_OOM;
    }
    for (int32_t i = 0; i < n; i++) cnt[src[i]]++;
    for (int32_t i = 1; i < n; i++) pcnt[((uint32_t)src[i - 1] << 8) | (uint32_t)src[i]]++;
    int n_act = 0;
    for (int r = 0; r < 256; r++) {
        int best_b = -1; uint32_t best_c = 0;
        for (int b = 0; b < 256; b++) if (!used[b] && cnt[b] > best_c) { best_c = cnt[b]; best_b = b; }
        if (best_b < 0) break;
        used[best_b] = 1u; b2r[best_b] = (uint8_t)n_act; r2b[n_act] = (uint8_t)best_b; n_act++;
    }
    int n_pairs = 0;
    for (int k = 0; k < 512; k++) {
        int best_code = -1; uint32_t best_pc = 0;
        for (int code = 0; code < 65536; code++) {
            if (!p_used[code] && pcnt[code] > best_pc) {
                int bp = code >> 8;
                if (cnt[bp] >= 8u && (pcnt[code] * 100u / cnt[bp]) >= 35u) { best_pc = pcnt[code]; best_code = code; }
            }
        }
        if (best_code < 0) break;
        p_used[best_code] = 1u; coupled_map[best_code] = 1u;
        uint8_t bp = (uint8_t)(best_code >> 8), bn = (uint8_t)(best_code & 0xFF);
        uint32_t boost = (best_pc * 120u) / cnt[bp];
        uint8_t bst = (uint8_t)(boost < 8u ? 8u : (boost > 120u ? 120u : boost));
        p_buf[n_pairs * 3] = bp; p_buf[n_pairs * 3 + 1] = bn; p_buf[n_pairs * 3 + 2] = bst; n_pairs++;
        uint8_t rn = b2r[bn]; uint32_t partial = 1u;
        for (int shift = 7; shift >= 0; shift--) {
            int bit = (rn >> shift) & 1;
            uint32_t ix = (((uint32_t)bp << 8) | partial) << 1;
            uint32_t v = (uint32_t)c1_tbl[ix + bit] + (uint32_t)bst;
            c1_tbl[ix + bit] = (uint8_t)(v > 200u ? 200u : v);
            if (c1_tbl[ix + (1 - bit)] == 0u) c1_tbl[ix + (1 - bit)] = 1u;
            partial = (partial << 1) | (uint32_t)bit;
        }
    }
    out_hdr[0] = (uint8_t)(n_act & 0xFF); out_hdr[1] = (uint8_t)((n_act >> 8) & 0xFF);
    out_hdr[2] = (uint8_t)(n_pairs & 0xFF); out_hdr[3] = (uint8_t)((n_pairs >> 8) & 0xFF);
    memcpy(out_hdr + 4, r2b, (size_t)n_act);
    memcpy(out_hdr + 4 + n_act, p_buf, (size_t)n_pairs * 3u);
    free(cnt); free(pcnt); free(used); free(p_used); free(p_buf);
    return 4 + n_act + n_pairs * 3;
}

typedef struct {
    uint8_t *c0, *c1, *c2, *c3, *c4, *c6, *cs, *cskip, *cw, *cwp, *pyr;
    uint8_t *ind1_st, *ind2_st, *ind4_st, *ind_cnt, *coupled_map;
    int32_t *m_ring, *lzp_tbl;
    uint16_t *apm1, *apm2;
    uint32_t c2_m, c3_m, c4_m, c6_m, csk_m, cw_m, mt_m, lzp_m;
    int32_t *w;
} Col01Arena;

static void col01_arena_free(Col01Arena *a) {
    free(a->c0); free(a->c1); free(a->c2); free(a->c3); free(a->c4); free(a->c6);
    free(a->cs); free(a->cskip); free(a->cw); free(a->cwp); free(a->pyr);
    free(a->ind1_st); free(a->ind2_st); free(a->ind4_st); free(a->ind_cnt); free(a->coupled_map);
    free(a->m_ring); free(a->lzp_tbl); free(a->apm1); free(a->apm2); free(a->w);
}

static int col01_arena_alloc(Col01Arena *a, uint8_t table_scale) {
    uint32_t scale = (table_scale >= 64u) ? 64u : (uint32_t)table_scale;
    uint32_t c2_sz = (1u << 18) * scale; a->c2_m = c2_sz - 1u;
    uint32_t c3_sz = (1u << 19) * scale; a->c3_m = c3_sz - 1u;
    uint32_t c4_sz = (1u << 20) * scale; a->c4_m = c4_sz - 1u;
    uint32_t c6_sz = (1u << 20) * scale; a->c6_m = c6_sz - 1u;
    uint32_t csk_sz = (1u << 19) * scale; a->csk_m = csk_sz - 1u;
    uint32_t cw_sz = (1u << 19) * scale; a->cw_m = cw_sz - 1u;
    uint32_t mt_sz = (1u << 18) * scale; a->mt_m = mt_sz - 1u;
    uint32_t lzp_sz = (1u << 21); a->lzp_m = lzp_sz - 1u;
    a->c0 = calloc(256 * 2, 1); a->c1 = calloc(65536 * 2, 1);
    a->c2 = calloc(c2_sz * 2, 1); a->c3 = calloc(c3_sz * 2, 1);
    a->c4 = calloc(c4_sz * 2, 1); a->c6 = calloc(c6_sz * 2, 1);
    a->cs = calloc(65536 * 2, 1); a->cskip = calloc(csk_sz * 2, 1);
    a->cw = calloc(cw_sz * 2, 1); a->cwp = calloc(cw_sz * 2, 1);
    a->pyr = calloc(65536 * 2, 1);
    a->ind1_st = calloc(65536, 1); a->ind2_st = calloc(c2_sz, 1);
    a->ind4_st = calloc(c4_sz, 1); a->ind_cnt = calloc(256 * 2, 1);
    a->coupled_map = calloc(65536, 1);
    a->m_ring = malloc(mt_sz * 4u * sizeof(int32_t));
    a->lzp_tbl = malloc(lzp_sz * 4u * sizeof(int32_t));
    a->apm1 = malloc(65536u * 33u * sizeof(uint16_t));
    a->apm2 = malloc(262144u * 33u * sizeof(uint16_t));
    a->w = malloc(COL01_REGIMES * COL01_NUM_EXP * sizeof(int32_t));
    if (!a->c0 || !a->c1 || !a->c2 || !a->c3 || !a->c4 || !a->c6 || !a->cs || !a->cskip ||
        !a->cw || !a->cwp || !a->pyr || !a->ind1_st || !a->ind2_st || !a->ind4_st || !a->ind_cnt ||
        !a->coupled_map || !a->m_ring || !a->lzp_tbl || !a->apm1 || !a->apm2 || !a->w) return 0;
    memset(a->m_ring, -1, mt_sz * 4u * sizeof(int32_t));
    memset(a->lzp_tbl, -1, lzp_sz * 4u * sizeof(int32_t));
    for (uint32_t c = 0; c < 65536u; c++) for (uint32_t q = 0; q < 33u; q++) a->apm1[c * 33u + q] = (uint16_t)col01_clamp((int)(q * 128u), 1, 4095);
    for (uint32_t c = 0; c < 262144u; c++) for (uint32_t q = 0; q < 33u; q++) a->apm2[c * 33u + q] = (uint16_t)col01_clamp((int)(q * 128u), 1, 4095);
    for (int r = 0; r < COL01_REGIMES; r++) {
        int32_t *wr = a->w + r * COL01_NUM_EXP;
        for (int k = 0; k < COL01_NUM_EXP; k++) wr[k] = 56;
        wr[E_PYR] = 82; wr[E_M1] = 86; wr[E_M3] = 102;
    }
    return 1;
}

/* REF_06_01_01: COL_01 Context-Adaptive rANS Entropy Collector (Forward / Encode) */
static int32_t col_01_text_rans_ctx_1d_rw22_ref_06_01_01_fwd(
    const uint8_t * SHARK_RESTRICT src, int32_t n, uint8_t table_scale,
    uint8_t * SHARK_RESTRICT dst, int32_t dst_cap
) {
    if (!src || !dst || n <= 0 || n > COL01_MAX_SAFE_N) return SHARK_ERR_NULL_OR_BOUNDS;
    if (!col01_valid_params(n, table_scale)) return SHARK_ERR_INVALID_SCALE;
    if (dst_cap < 2056) return SHARK_ERR_DST_CAP;
    if (!col01_init_tables()) return SHARK_ERR_OOM;
    Col01Arena a = {0};
    uint8_t *bits_pk = malloc((size_t)n);
    uint16_t *p1s = malloc((size_t)n * 8u * sizeof(uint16_t));
    uint8_t b2r[256] = {0}, r2b[256] = {0};
    if (!bits_pk || !p1s || !col01_arena_alloc(&a, table_scale)) {
        free(bits_pk); free(p1s); col01_arena_free(&a);
        return SHARK_ERR_OOM;
    }
    dst[0] = table_scale;
    int32_t hdr_len = col01_build_header(src, n, b2r, r2b, a.c1, a.coupled_map, dst + 5);
    if (hdr_len < 0) { free(bits_pk); free(p1s); col01_arena_free(&a); return hdr_len; }
    hdr_len += 5;

    const int16_t * SHARK_RESTRICT str_lut = COL01_STRETCH_LUT;
    const uint16_t * SHARK_RESTRICT sq_lut = COL01_SQUASH_LUT;
    const uint16_t * SHARK_RESTRICT lap_lut = COL01_LAPLACE_LUT;
    const uint8_t * SHARK_RESTRICT ct_lut = COL01_CHAR_TYPE_LUT;
    int n_act = (int)dst[5] | ((int)dst[6] << 8);
    const int lzp_max = (table_scale >= 64u) ? 262144 : ((table_scale >= 32u) ? 65536 : 16384);
    const int ring_deep = (table_scale >= 32u) ? 2048 : 512;
    uint32_t word_hash = 0, prev_word_hash = 0, word_len = 0, num_len = 0, word_first = 0;
    int32_t surprise_ema = 1400, act_p1 = -1, act_p2 = -1, act_l1 = 0, act_l2 = 0, lzp_p = -1, lzp_l = 0;
    for (int32_t idx = 0; idx < n; idx++) {
        uint8_t byte_val = src[idx], rank_val = b2r[byte_val];
        bits_pk[idx] = rank_val;
        uint8_t b1 = (idx >= 1) ? src[idx - 1] : 0, b2 = (idx >= 2) ? src[idx - 2] : 0;
        uint8_t b3 = (idx >= 3) ? src[idx - 3] : 0, b4 = (idx >= 4) ? src[idx - 4] : 0;
        uint8_t b5 = (idx >= 5) ? src[idx - 5] : 0, b6 = (idx >= 6) ? src[idx - 6] : 0;
        uint8_t b7 = (idx >= 7) ? src[idx - 7] : 0, b8 = (idx >= 8) ? src[idx - 8] : 0;
        int max_depth = (surprise_ema < 950) ? ring_deep : ((surprise_ema < 1650) ? 256 : 64);
        int apm_shift = (surprise_ema < 950) ? 4 : ((surprise_ema < 1650) ? 5 : 6);
        uint8_t cnt_cap = (surprise_ema > 1450) ? 160u : 254u;

        if (act_p1 >= 0) { if (src[act_p1] == b1 && act_l1 < max_depth) { act_p1++; act_l1++; } else { act_p1 = -1; act_l1 = 0; } }
        if (act_p2 >= 0) { if (src[act_p2] == b1 && act_l2 < max_depth) { act_p2++; act_l2++; } else { act_p2 = -1; act_l2 = 0; } }
        if (lzp_p >= 0)  { if (src[lzp_p] == b1 && lzp_l < lzp_max) { lzp_p++; lzp_l++; } else { lzp_p = -1; lzp_l = 0; } }
        if (idx >= 8) {
            uint64_t sig8 = ((uint64_t)b8 << 56) | ((uint64_t)b7 << 48) | ((uint64_t)b6 << 40) | ((uint64_t)b5 << 32) |
                            ((uint64_t)b4 << 24) | ((uint64_t)b3 << 16) | ((uint64_t)b2 << 8)  | (uint64_t)b1;
            uint32_t lbase = ((uint32_t)((sig8 * 11400714819323198485ULL) >> 43) & a.lzp_m) << 2;
            int32_t *lp = a.lzp_tbl + lbase;
            for (int slot_i = 0; slot_i < 4; slot_i++) {
                int32_t lcand = lp[slot_i];
                if (lzp_p < 0 && lcand >= 8 && lcand < idx &&
                    src[lcand - 1] == b1 && src[lcand - 2] == b2 && src[lcand - 3] == b3 && src[lcand - 4] == b4) {
                    lzp_p = lcand; lzp_l = 8;
                }
            }
            lp[3] = lp[2]; lp[2] = lp[1]; lp[1] = lp[0]; lp[0] = idx;
        }
        int32_t m1_ref = act_p1, m2_ref = act_p2, m3_ref = lzp_p;
        int m1_len = act_l1, m2_len = act_l2, m3_len = lzp_l;
        if (idx >= 6) {
            uint32_t mh = (((uint32_t)b4 * 97531u) ^ ((uint32_t)b3 * 1315423911u) ^
                           ((uint32_t)b2 * 2654435761u) ^ ((uint32_t)b1 * 2246822519u)) & a.mt_m;
            int32_t *rp = a.m_ring + (mh << 2);
            int worst_slot = 0, worst_len = 1 << 20;
            for (int s = 0; s < 4; s++) {
                int32_t cand = rp[s], clen = col01_probe_match(cand, idx, src, b1, b2, max_depth);
                if (clen < worst_len) { worst_len = clen; worst_slot = s; }
                if (clen > m1_len) { m2_len = m1_len; m2_ref = m1_ref; m1_len = clen; m1_ref = cand; }
                else if (clen > m2_len && cand != m1_ref) { m2_len = clen; m2_ref = cand; }
            }
            rp[worst_slot] = idx;
        }
        act_p1 = m1_ref; act_l1 = m1_len; act_p2 = m2_ref; act_l2 = m2_len;
        int r1 = (idx >= 1) ? (int)b2r[b1] : 0, r2 = (idx >= 2) ? (int)b2r[b2] : 0, r3 = (idx >= 3) ? (int)b2r[b3] : 0;
        int d1_now = r1 - r2, d1_prev = r2 - r3, d2_raw = d1_now - d1_prev;
        uint32_t d2_cat = (d2_raw <= -8) ? 0u : ((d2_raw >= 8) ? 1u : ((abs(d1_now) <= 2 && abs(d1_prev) <= 2) ? 2u : 3u));
        uint32_t dr = (uint32_t)(col01_clamp(d1_now, -7, 7) + 7);
        uint32_t band_a = (uint32_t)col01_clamp(r1 >> 2, 0, 15);
        uint32_t coup_b = (uint32_t)a.coupled_map[((uint32_t)b2 << 8) | (uint32_t)b1];
        uint32_t apex_base = (band_a << 12) | (dr << 8) | (d2_cat << 6) | (coup_b << 5);
        uint32_t h2 = (((uint32_t)b2 * 1315423911u) ^ ((uint32_t)b1 * 2654435761u)) & a.c2_m;
        uint32_t h3 = (((uint32_t)b3 * 97531u) ^ h2) & a.c3_m;
        uint32_t h4 = (((uint32_t)b4 * 19349663u) ^ h3) & a.c4_m;
        uint32_t h6 = (((uint32_t)b6 * 83492791u) ^ ((uint32_t)b5 * 73856093u) ^ h4) & a.c6_m;
        uint32_t hsk = (((uint32_t)b5 * 19349663u) ^ ((uint32_t)b3 * 1315423911u) ^ ((uint32_t)b1 * 2654435761u)) & a.csk_m;
        uint32_t wh_base = (num_len > 0) ? ((num_len * 2654435761u) ^ ((uint32_t)b1 * 97531u)) : ((word_hash >> 13) ^ (word_first * 19349663u));
        uint32_t wp_base = (((prev_word_hash * 2654435761u) ^ word_hash) ^ (word_len * 97531u) ^ (word_first * 1315423911u)) >> 13;

        SHARK_PREFETCH(a.c2 + ((h2 ^ 1u) << 1)); SHARK_PREFETCH(a.c3 + ((h3 ^ 1u) << 1));
        SHARK_PREFETCH(a.c4 + ((h4 ^ 1u) << 1)); SHARK_PREFETCH(a.c6 + ((h6 ^ 1u) << 1));
        int skip_ctx_learn = (m3_len >= 12);
        uint32_t reg_id = (((uint32_t)b1 >> 4) << 2) | ((uint32_t)(ct_lut[b1] & 1u) << 1) | ((m1_len > 0 || m3_len > 0) ? 1u : 0u);
        int32_t * SHARK_RESTRICT w = a.w + (reg_id & (COL01_REGIMES - 1)) * COL01_NUM_EXP;
        uint32_t partial = 1u;
        size_t base_bit = (size_t)idx * 8u;
        int32_t lk[COL01_NUM_EXP];

        for (int shift = 7; shift >= 0; shift--) {
            int bit = (rank_val >> shift) & 1;
            int min_r = (int)(partial & ((1u << (7 - shift)) - 1u)) << (shift + 1);
            if (SHARK_UNLIKELY(min_r + (1 << shift) >= n_act)) {
                p1s[base_bit + (size_t)(7 - shift)] = 0u;
                partial = (partial << 1) | (uint32_t)bit; continue;
            }
            uint32_t i0 = partial, i1 = ((uint32_t)b1 << 8) | partial;
            uint32_t i2 = (h2 ^ partial) & a.c2_m, i3 = (h3 ^ partial) & a.c3_m, i4 = (h4 ^ partial) & a.c4_m;
            uint32_t i6 = (h6 ^ partial) & a.c6_m, isk = (hsk ^ partial) & a.csk_m;
            uint32_t iw = (wh_base ^ partial) & a.cw_m, iwp = (wp_base ^ partial) & a.cw_m, ipyr = (apex_base ^ partial) & 65535u;
            uint8_t ih1 = a.ind1_st[i1], ih2 = a.ind2_st[i2], ih4 = a.ind4_st[i4];

            lk[E_C0] = col01_eval_ctx(a.c0, i0, lap_lut, str_lut); lk[E_C1] = col01_eval_ctx(a.c1, i1, lap_lut, str_lut);
            lk[E_C2] = col01_eval_ctx(a.c2, i2, lap_lut, str_lut); lk[E_C3] = col01_eval_ctx(a.c3, i3, lap_lut, str_lut);
            lk[E_C4] = col01_eval_ctx(a.c4, i4, lap_lut, str_lut); lk[E_C6] = col01_eval_ctx(a.c6, i6, lap_lut, str_lut);
            lk[E_CS] = lk[E_C1]; lk[E_SKIP] = col01_eval_ctx(a.cskip, isk, lap_lut, str_lut);
            lk[E_CW] = col01_eval_ctx(a.cw, iw, lap_lut, str_lut); lk[E_CWP] = col01_eval_ctx(a.cwp, iwp, lap_lut, str_lut);
            lk[E_IND1] = col01_eval_ctx(a.ind_cnt, ih1, lap_lut, str_lut); lk[E_IND2] = col01_eval_ctx(a.ind_cnt, ih2, lap_lut, str_lut);
            lk[E_IND4] = col01_eval_ctx(a.ind_cnt, ih4, lap_lut, str_lut); lk[E_PYR] = col01_eval_ctx(a.pyr, ipyr, lap_lut, str_lut);

            uint32_t cur_prefix = partial & ((1u << (7 - shift)) - 1u);
            lk[E_M1] = 0; lk[E_M2] = 0; lk[E_M3] = 0;
            if (m1_ref >= 0) { uint8_t rr = b2r[src[m1_ref]]; if (((uint32_t)rr >> (shift + 1)) == cur_prefix) { int32_t c = col01_clamp(300 + m1_len * 75, 0, 2040); lk[E_M1] = ((rr >> shift) & 1) ? c : -c; } else m1_ref = -1; }
            if (m2_ref >= 0) { uint8_t br = b2r[src[m2_ref]]; if (((uint32_t)br >> (shift + 1)) == cur_prefix) { int32_t c = col01_clamp(240 + m2_len * 65, 0, 1900); lk[E_M2] = ((br >> shift) & 1) ? c : -c; } else m2_ref = -1; }
            if (m3_ref >= 0) { uint8_t lr = b2r[src[m3_ref]]; if (((uint32_t)lr >> (shift + 1)) == cur_prefix) { int32_t c = col01_clamp(520 + m3_len * 95, 0, 2047); lk[E_M3] = ((lr >> shift) & 1) ? c : -c; } else { m3_ref = -1; lzp_p = -1; lzp_l = 0; } }

            int32_t acc = 0;
            for (int k = 0; k < COL01_NUM_EXP; k++) acc += w[k] * lk[k];
            int32_t p_raw = sq_lut[col01_clamp((acc >> 8) + 2048, 0, 4095)];
            uint32_t apm1_b = i1 * 33u + ((uint32_t)p_raw >> 7);
            int32_t rem1 = p_raw & 127, p1_a = a.apm1[apm1_b], p1_b = a.apm1[apm1_b + 1];
            int32_t p_apm1 = (p1_a * (128 - rem1) + p1_b * rem1) >> 7;
            uint32_t ctx2_apm = (((h2 & 0x3FFu) ^ ((word_hash >> 16) & 0x3FFu)) << 8) | partial;
            uint32_t apm2_b = ctx2_apm * 33u + ((uint32_t)p_apm1 >> 7);
            int32_t rem2 = p_apm1 & 127, p2_a = a.apm2[apm2_b], p2_b = a.apm2[apm2_b + 1];
            int32_t p_apm2 = (p2_a * (128 - rem2) + p2_b * rem2) >> 7;
            int32_t l_mix = ((int32_t)str_lut[p_raw] + (int32_t)str_lut[p_apm1] + 2 * (int32_t)str_lut[p_apm2]) >> 2;
            p1s[base_bit + (size_t)(7 - shift)] = sq_lut[col01_clamp(l_mix + 2048, 0, 4095)];

            int32_t target = bit ? 4095 : 1, err = target - p_raw;
            surprise_ema += (abs(err) - surprise_ema) >> 5;
            if (!skip_ctx_learn) {
                col01_bump_cap(a.c0, i0, bit, cnt_cap); col01_bump_cap(a.c1, i1, bit, cnt_cap);
                col01_bump_cap(a.c2, i2, bit, cnt_cap); col01_bump_cap(a.c3, i3, bit, cnt_cap);
                col01_bump_cap(a.c4, i4, bit, cnt_cap); col01_bump_cap(a.c6, i6, bit, cnt_cap);
                col01_bump_cap(a.cskip, isk, bit, cnt_cap); col01_bump_cap(a.cw, iw, bit, cnt_cap);
                col01_bump_cap(a.cwp, iwp, bit, cnt_cap); col01_bump_cap(a.pyr, ipyr, bit, cnt_cap);
                col01_bump_cap(a.ind_cnt, ih1, bit, cnt_cap); col01_bump_cap(a.ind_cnt, ih2, bit, cnt_cap);
                col01_bump_cap(a.ind_cnt, ih4, bit, cnt_cap);
            }
            a.ind1_st[i1] = (uint8_t)((ih1 << 1) | (uint8_t)bit);
            a.ind2_st[i2] = (uint8_t)((ih2 << 1) | (uint8_t)bit);
            a.ind4_st[i4] = (uint8_t)((ih4 << 1) | (uint8_t)bit);
            a.apm1[apm1_b] = (uint16_t)col01_clamp(p1_a + ((target - p1_a) >> apm_shift), 1, 4095);
            a.apm1[apm1_b + 1] = (uint16_t)col01_clamp(p1_b + ((target - p1_b) >> apm_shift), 1, 4095);
            a.apm2[apm2_b] = (uint16_t)col01_clamp(p2_a + ((target - p2_a) >> (apm_shift + 1)), 1, 4095);
            a.apm2[apm2_b + 1] = (uint16_t)col01_clamp(p2_b + ((target - p2_b) >> (apm_shift + 1)), 1, 4095);
            for (int k = 0; k < COL01_NUM_EXP; k++) if (lk[k] != 0) w[k] = col01_clamp(w[k] + ((err * lk[k]) >> 17), -4096, 4096);
            partial = (partial << 1) | (uint32_t)bit;
        }
        uint8_t ct = ct_lut[byte_val];
        if (ct == 2u) { num_len++; if (word_hash != 0u) { prev_word_hash = word_hash; word_hash = 0u; word_len = 0u; word_first = 0u; } }
        else if (ct == 1u) { if (word_len == 0u) word_first = (uint32_t)byte_val; word_hash = ((word_hash * 16777619u) ^ (uint32_t)byte_val) & 0xFFFFFFFFu; word_len++; num_len = 0u; }
        else { if (word_hash != 0u) prev_word_hash = word_hash; word_hash = 0u; word_len = 0u; num_len = 0u; word_first = 0u; }
    }

    uint32_t state = COL01_RANS_L; int32_t out_pos = hdr_len;
    for (int64_t i = (int64_t)n * 8 - 1; i >= 0; i--) {
        uint16_t p1 = p1s[i]; if (p1 == 0u) continue;
        uint8_t bit = (bits_pk[i >> 3] >> (7 - (int)(i & 7))) & 1u;
        uint32_t f = bit ? (uint32_t)p1 : ((uint32_t)COL01_RANS_M - (uint32_t)p1);
        uint32_t c = bit ? ((uint32_t)COL01_RANS_M - (uint32_t)p1) : 0u;
        uint32_t x_max = ((COL01_RANS_L >> COL01_RANS_BITS) << 16) * f;
        while (state >= x_max) {
            if (SHARK_UNLIKELY(out_pos + 2 > dst_cap)) { free(bits_pk); free(p1s); col01_arena_free(&a); return SHARK_ERR_DST_CAP; }
            dst[out_pos++] = (uint8_t)(state & 0xFFu); dst[out_pos++] = (uint8_t)((state >> 8) & 0xFFu);
            state >>= 16;
        }
        state = ((state / f) << COL01_RANS_BITS) + (state % f) + c;
    }
    shark_wr_le32(dst + 1, state);
    free(bits_pk); free(p1s); col01_arena_free(&a);
    return out_pos;
}

/* REF_06_01_01: COL_01 Context-Adaptive rANS Entropy Collector (Inverse / Decode) */
static int32_t col_01_text_rans_ctx_1d_rw22_ref_06_01_01_inv(
    const uint8_t * SHARK_RESTRICT src, int32_t src_len,
    uint8_t * SHARK_RESTRICT dst, int32_t expected_n
) {
    if (!src || src_len < 9 || !dst || expected_n <= 0 || expected_n > COL01_MAX_SAFE_N) return SHARK_ERR_NULL_OR_BOUNDS;
    uint8_t table_scale = src[0];
    if (!col01_valid_params(expected_n, table_scale)) return SHARK_ERR_INVALID_SCALE;
    uint32_t state = shark_rd_le32(src + 1);
    const uint8_t *p_body = src + 5;
    int32_t body_len = src_len - 5;
    if (!col01_init_tables()) return SHARK_ERR_OOM;

    Col01Arena a = {0};
    uint8_t b2r[256] = {0}, r2b[256] = {0};
    if (!col01_arena_alloc(&a, table_scale)) { col01_arena_free(&a); return SHARK_ERR_OOM; }

    int n_act = (int)p_body[0] | ((int)p_body[1] << 8);
    int n_pairs = (int)p_body[2] | ((int)p_body[3] << 8);
    int32_t hdr_len = 4 + n_act + n_pairs * 3;
    if (n_act <= 0 || n_act > 256 || n_pairs < 0 || n_pairs > 512 || body_len < hdr_len) {
        col01_arena_free(&a);
        return SHARK_ERR_COL01_HDR;
    }
    for (int r = 0; r < n_act; r++) {
        uint8_t b = p_body[4 + r];
        r2b[r] = b; b2r[b] = (uint8_t)r;
    }
    const uint8_t *p_ptr = p_body + 4 + n_act;
    for (int k = 0; k < n_pairs; k++) {
        uint8_t bp = p_ptr[k * 3], bn = p_ptr[k * 3 + 1], bst = p_ptr[k * 3 + 2];
        a.coupled_map[((uint32_t)bp << 8) | (uint32_t)bn] = 1u;
        uint8_t rn = b2r[bn]; uint32_t partial = 1u;
        for (int shift = 7; shift >= 0; shift--) {
            int bit = (rn >> shift) & 1;
            uint32_t ix = (((uint32_t)bp << 8) | partial) << 1;
            uint32_t v = (uint32_t)a.c1[ix + bit] + (uint32_t)bst;
            a.c1[ix + bit] = (uint8_t)(v > 200u ? 200u : v);
            if (a.c1[ix + (1 - bit)] == 0u) a.c1[ix + (1 - bit)] = 1u;
            partial = (partial << 1) | (uint32_t)bit;
        }
    }

    const int16_t * SHARK_RESTRICT str_lut = COL01_STRETCH_LUT;
    const uint16_t * SHARK_RESTRICT sq_lut = COL01_SQUASH_LUT;
    const uint16_t * SHARK_RESTRICT lap_lut = COL01_LAPLACE_LUT;
    const uint8_t * SHARK_RESTRICT ct_lut = COL01_CHAR_TYPE_LUT;
    const int lzp_max = (table_scale >= 64u) ? 262144 : ((table_scale >= 32u) ? 65536 : 16384);
    const int ring_deep = (table_scale >= 32u) ? 2048 : 512;
    uint32_t word_hash = 0, prev_word_hash = 0, word_len = 0, num_len = 0, word_first = 0;
    int32_t surprise_ema = 1400, pos = body_len, act_p1 = -1, act_p2 = -1, act_l1 = 0, act_l2 = 0, lzp_p = -1, lzp_l = 0;
    const uint32_t mask = COL01_RANS_M - 1u;
    for (int32_t idx = 0; idx < expected_n; idx++) {
        uint8_t b1 = (idx >= 1) ? dst[idx - 1] : 0, b2 = (idx >= 2) ? dst[idx - 2] : 0;
        uint8_t b3 = (idx >= 3) ? dst[idx - 3] : 0, b4 = (idx >= 4) ? dst[idx - 4] : 0;
        uint8_t b5 = (idx >= 5) ? dst[idx - 5] : 0, b6 = (idx >= 6) ? dst[idx - 6] : 0;
        uint8_t b7 = (idx >= 7) ? dst[idx - 7] : 0, b8 = (idx >= 8) ? dst[idx - 8] : 0;
        int max_depth = (surprise_ema < 950) ? ring_deep : ((surprise_ema < 1650) ? 256 : 64);
        int apm_shift = (surprise_ema < 950) ? 4 : ((surprise_ema < 1650) ? 5 : 6);
        uint8_t cnt_cap = (surprise_ema > 1450) ? 160u : 254u;

        if (act_p1 >= 0) { if (dst[act_p1] == b1 && act_l1 < max_depth) { act_p1++; act_l1++; } else { act_p1 = -1; act_l1 = 0; } }
        if (act_p2 >= 0) { if (dst[act_p2] == b1 && act_l2 < max_depth) { act_p2++; act_l2++; } else { act_p2 = -1; act_l2 = 0; } }
        if (lzp_p >= 0)  { if (dst[lzp_p] == b1 && lzp_l < lzp_max) { lzp_p++; lzp_l++; } else { lzp_p = -1; lzp_l = 0; } }
        if (idx >= 8) {
            uint64_t sig8 = ((uint64_t)b8 << 56) | ((uint64_t)b7 << 48) | ((uint64_t)b6 << 40) | ((uint64_t)b5 << 32) |
                            ((uint64_t)b4 << 24) | ((uint64_t)b3 << 16) | ((uint64_t)b2 << 8)  | (uint64_t)b1;
            uint32_t lbase = ((uint32_t)((sig8 * 11400714819323198485ULL) >> 43) & a.lzp_m) << 2;
            int32_t *lp = a.lzp_tbl + lbase;
            for (int slot_i = 0; slot_i < 4; slot_i++) {
                int32_t lcand = lp[slot_i];
                if (lzp_p < 0 && lcand >= 8 && lcand < idx &&
                    dst[lcand - 1] == b1 && dst[lcand - 2] == b2 && dst[lcand - 3] == b3 && dst[lcand - 4] == b4) {
                    lzp_p = lcand; lzp_l = 8;
                }
            }
            lp[3] = lp[2]; lp[2] = lp[1]; lp[1] = lp[0]; lp[0] = idx;
        }
        int32_t m1_ref = act_p1, m2_ref = act_p2, m3_ref = lzp_p;
        int m1_len = act_l1, m2_len = act_l2, m3_len = lzp_l;
        if (idx >= 6) {
            uint32_t mh = (((uint32_t)b4 * 97531u) ^ ((uint32_t)b3 * 1315423911u) ^
                           ((uint32_t)b2 * 2654435761u) ^ ((uint32_t)b1 * 2246822519u)) & a.mt_m;
            int32_t *rp = a.m_ring + (mh << 2);
            int worst_slot = 0, worst_len = 1 << 20;
            for (int s = 0; s < 4; s++) {
                int32_t cand = rp[s], clen = col01_probe_match(cand, idx, dst, b1, b2, max_depth);
                if (clen < worst_len) { worst_len = clen; worst_slot = s; }
                if (clen > m1_len) { m2_len = m1_len; m2_ref = m1_ref; m1_len = clen; m1_ref = cand; }
                else if (clen > m2_len && cand != m1_ref) { m2_len = clen; m2_ref = cand; }
            }
            rp[worst_slot] = idx;
        }
        act_p1 = m1_ref; act_l1 = m1_len; act_p2 = m2_ref; act_l2 = m2_len;
        int r1 = (idx >= 1) ? (int)b2r[b1] : 0, r2 = (idx >= 2) ? (int)b2r[b2] : 0, r3 = (idx >= 3) ? (int)b2r[b3] : 0;
        int d1_now = r1 - r2, d1_prev = r2 - r3, d2_raw = d1_now - d1_prev;
        uint32_t d2_cat = (d2_raw <= -8) ? 0u : ((d2_raw >= 8) ? 1u : ((abs(d1_now) <= 2 && abs(d1_prev) <= 2) ? 2u : 3u));
        uint32_t dr = (uint32_t)(col01_clamp(d1_now, -7, 7) + 7);
        uint32_t band_a = (uint32_t)col01_clamp(r1 >> 2, 0, 15);
        uint32_t coup_b = (uint32_t)a.coupled_map[((uint32_t)b2 << 8) | (uint32_t)b1];
        uint32_t apex_base = (band_a << 12) | (dr << 8) | (d2_cat << 6) | (coup_b << 5);
        uint32_t h2 = (((uint32_t)b2 * 1315423911u) ^ ((uint32_t)b1 * 2654435761u)) & a.c2_m;
        uint32_t h3 = (((uint32_t)b3 * 97531u) ^ h2) & a.c3_m;
        uint32_t h4 = (((uint32_t)b4 * 19349663u) ^ h3) & a.c4_m;
        uint32_t h6 = (((uint32_t)b6 * 83492791u) ^ ((uint32_t)b5 * 73856093u) ^ h4) & a.c6_m;
        uint32_t hsk = (((uint32_t)b5 * 19349663u) ^ ((uint32_t)b3 * 1315423911u) ^ ((uint32_t)b1 * 2654435761u)) & a.csk_m;
        uint32_t wh_base = (num_len > 0) ? ((num_len * 2654435761u) ^ ((uint32_t)b1 * 97531u)) : ((word_hash >> 13) ^ (word_first * 19349663u));
        uint32_t wp_base = (((prev_word_hash * 2654435761u) ^ word_hash) ^ (word_len * 97531u) ^ (word_first * 1315423911u)) >> 13;

        int skip_ctx_learn = (m3_len >= 12);
        uint32_t reg_id = (((uint32_t)b1 >> 4) << 2) | ((uint32_t)(ct_lut[b1] & 1u) << 1) | ((m1_len > 0 || m3_len > 0) ? 1u : 0u);
        int32_t * SHARK_RESTRICT w = a.w + (reg_id & (COL01_REGIMES - 1)) * COL01_NUM_EXP;
        uint32_t partial = 1u, rec_rank = 0u;
        int32_t lk[COL01_NUM_EXP];

        for (int shift = 7; shift >= 0; shift--) {
            int min_r = (int)(partial & ((1u << (7 - shift)) - 1u)) << (shift + 1);
            if (SHARK_UNLIKELY(min_r + (1 << shift) >= n_act)) { partial = (partial << 1); rec_rank = (rec_rank << 1); continue; }
            uint32_t i0 = partial, i1 = ((uint32_t)b1 << 8) | partial;
            uint32_t i2 = (h2 ^ partial) & a.c2_m, i3 = (h3 ^ partial) & a.c3_m, i4 = (h4 ^ partial) & a.c4_m;
            uint32_t i6 = (h6 ^ partial) & a.c6_m, isk = (hsk ^ partial) & a.csk_m;
            uint32_t iw = (wh_base ^ partial) & a.cw_m, iwp = (wp_base ^ partial) & a.cw_m, ipyr = (apex_base ^ partial) & 65535u;
            uint8_t ih1 = a.ind1_st[i1], ih2 = a.ind2_st[i2], ih4 = a.ind4_st[i4];

            lk[E_C0] = col01_eval_ctx(a.c0, i0, lap_lut, str_lut); lk[E_C1] = col01_eval_ctx(a.c1, i1, lap_lut, str_lut);
            lk[E_C2] = col01_eval_ctx(a.c2, i2, lap_lut, str_lut); lk[E_C3] = col01_eval_ctx(a.c3, i3, lap_lut, str_lut);
            lk[E_C4] = col01_eval_ctx(a.c4, i4, lap_lut, str_lut); lk[E_C6] = col01_eval_ctx(a.c6, i6, lap_lut, str_lut);
            lk[E_CS] = lk[E_C1]; lk[E_SKIP] = col01_eval_ctx(a.cskip, isk, lap_lut, str_lut);
            lk[E_CW] = col01_eval_ctx(a.cw, iw, lap_lut, str_lut); lk[E_CWP] = col01_eval_ctx(a.cwp, iwp, lap_lut, str_lut);
            lk[E_IND1] = col01_eval_ctx(a.ind_cnt, ih1, lap_lut, str_lut); lk[E_IND2] = col01_eval_ctx(a.ind_cnt, ih2, lap_lut, str_lut);
            lk[E_IND4] = col01_eval_ctx(a.ind_cnt, ih4, lap_lut, str_lut); lk[E_PYR] = col01_eval_ctx(a.pyr, ipyr, lap_lut, str_lut);

            uint32_t cur_prefix = partial & ((1u << (7 - shift)) - 1u);
            lk[E_M1] = 0; lk[E_M2] = 0; lk[E_M3] = 0;
            if (m1_ref >= 0) { uint8_t rr = b2r[dst[m1_ref]]; if (((uint32_t)rr >> (shift + 1)) == cur_prefix) { int32_t c = col01_clamp(300 + m1_len * 75, 0, 2040); lk[E_M1] = ((rr >> shift) & 1) ? c : -c; } else m1_ref = -1; }
            if (m2_ref >= 0) { uint8_t br = b2r[dst[m2_ref]]; if (((uint32_t)br >> (shift + 1)) == cur_prefix) { int32_t c = col01_clamp(240 + m2_len * 65, 0, 1900); lk[E_M2] = ((br >> shift) & 1) ? c : -c; } else m2_ref = -1; }
            if (m3_ref >= 0) { uint8_t lr = b2r[dst[m3_ref]]; if (((uint32_t)lr >> (shift + 1)) == cur_prefix) { int32_t c = col01_clamp(520 + m3_len * 95, 0, 2047); lk[E_M3] = ((lr >> shift) & 1) ? c : -c; } else { m3_ref = -1; lzp_p = -1; lzp_l = 0; } }

            int32_t acc = 0;
            for (int k = 0; k < COL01_NUM_EXP; k++) acc += w[k] * lk[k];
            int32_t p_raw = sq_lut[col01_clamp((acc >> 8) + 2048, 0, 4095)];
            uint32_t apm1_b = i1 * 33u + ((uint32_t)p_raw >> 7);
            int32_t rem1 = p_raw & 127, p1_a = a.apm1[apm1_b], p1_b = a.apm1[apm1_b + 1];
            int32_t p_apm1 = (p1_a * (128 - rem1) + p1_b * rem1) >> 7;
            uint32_t ctx2_apm = (((h2 & 0x3FFu) ^ ((word_hash >> 16) & 0x3FFu)) << 8) | partial;
            uint32_t apm2_b = ctx2_apm * 33u + ((uint32_t)p_apm1 >> 7);
            int32_t rem2 = p_apm1 & 127, p2_a = a.apm2[apm2_b], p2_b = a.apm2[apm2_b + 1];
            int32_t p_apm2 = (p2_a * (128 - rem2) + p2_b * rem2) >> 7;
            int32_t l_mix = ((int32_t)str_lut[p_raw] + (int32_t)str_lut[p_apm1] + 2 * (int32_t)str_lut[p_apm2]) >> 2;
            uint32_t p1 = (uint32_t)sq_lut[col01_clamp(l_mix + 2048, 0, 4095)];
            uint32_t p0 = COL01_RANS_M - p1, slot = state & mask;
            int bit;
            if (slot < p0) { bit = 0; state = p0 * (state >> COL01_RANS_BITS) + slot; }
            else           { bit = 1; state = p1 * (state >> COL01_RANS_BITS) + (slot - p0); }
            while (state < COL01_RANS_L && pos > hdr_len) {
                if (SHARK_UNLIKELY(pos < hdr_len + 2)) { col01_arena_free(&a); return SHARK_ERR_COL01_STREAM_TRUNC; }
                pos -= 2; state = (state << 16) | (uint32_t)p_body[pos] | ((uint32_t)p_body[pos + 1] << 8);
            }
            int32_t target = bit ? 4095 : 1, err = target - p_raw;
            surprise_ema += (abs(err) - surprise_ema) >> 5;
            if (!skip_ctx_learn) {
                col01_bump_cap(a.c0, i0, bit, cnt_cap); col01_bump_cap(a.c1, i1, bit, cnt_cap);
                col01_bump_cap(a.c2, i2, bit, cnt_cap); col01_bump_cap(a.c3, i3, bit, cnt_cap);
                col01_bump_cap(a.c4, i4, bit, cnt_cap); col01_bump_cap(a.c6, i6, bit, cnt_cap);
                col01_bump_cap(a.cskip, isk, bit, cnt_cap); col01_bump_cap(a.cw, iw, bit, cnt_cap);
                col01_bump_cap(a.cwp, iwp, bit, cnt_cap); col01_bump_cap(a.pyr, ipyr, bit, cnt_cap);
                col01_bump_cap(a.ind_cnt, ih1, bit, cnt_cap); col01_bump_cap(a.ind_cnt, ih2, bit, cnt_cap);
                col01_bump_cap(a.ind_cnt, ih4, bit, cnt_cap);
            }
            a.ind1_st[i1] = (uint8_t)((ih1 << 1) | (uint8_t)bit);
            a.ind2_st[i2] = (uint8_t)((ih2 << 1) | (uint8_t)bit);
            a.ind4_st[i4] = (uint8_t)((ih4 << 1) | (uint8_t)bit);
            a.apm1[apm1_b] = (uint16_t)col01_clamp(p1_a + ((target - p1_a) >> apm_shift), 1, 4095);
            a.apm1[apm1_b + 1] = (uint16_t)col01_clamp(p1_b + ((target - p1_b) >> apm_shift), 1, 4095);
            a.apm2[apm2_b] = (uint16_t)col01_clamp(p2_a + ((target - p2_a) >> (apm_shift + 1)), 1, 4095);
            a.apm2[apm2_b + 1] = (uint16_t)col01_clamp(p2_b + ((target - p2_b) >> (apm_shift + 1)), 1, 4095);
            for (int k = 0; k < COL01_NUM_EXP; k++) if (lk[k] != 0) w[k] = col01_clamp(w[k] + ((err * lk[k]) >> 17), -4096, 4096);
            partial = (partial << 1) | (uint32_t)bit; rec_rank = (rec_rank << 1) | (uint32_t)bit;
        }
        uint8_t rb_final = r2b[rec_rank]; dst[idx] = rb_final;
        uint8_t ct = ct_lut[rb_final];
        if (ct == 2u) { num_len++; if (word_hash != 0u) { prev_word_hash = word_hash; word_hash = 0u; word_len = 0u; word_first = 0u; } }
        else if (ct == 1u) { if (word_len == 0u) word_first = (uint32_t)rb_final; word_hash = ((word_hash * 16777619u) ^ (uint32_t)rb_final) & 0xFFFFFFFFu; word_len++; num_len = 0u; }
        else { if (word_hash != 0u) prev_word_hash = word_hash; word_hash = 0u; word_len = 0u; num_len = 0u; word_first = 0u; }
    }
    col01_arena_free(&a);
    return (state == COL01_RANS_L && pos == hdr_len) ? SHARK_OK : SHARK_ERR_COL01_RANS_END;
}

/**
 * @brief      COL_01 Context-Adaptive rANS-256 Forward Entropy Encoder (REF_06_01_01).
 * @math       17-expert logit mixer (64 regimes) -> 2-stage APM -> backward 32-bit rANS (0 float).
 * @complexity O(N) time, bounded arena memory proportional to table_scale in {1,2,4,16,32,64}.
 * @return     Compressed byte count (> 0) on success, or negative SHARK_ERR_* code (< 0) on error.
 */
SHARK_WORKER_API int32_t shark_worker_col_01_rans_ctx_fwd(
    const uint8_t *src, int32_t n, uint8_t table_scale, uint8_t *dst, int32_t dst_cap
) {
    return col_01_text_rans_ctx_1d_rw22_ref_06_01_01_fwd(src, n, table_scale, dst, dst_cap);
}

/**
 * @brief      COL_01 Context-Adaptive rANS-256 Inverse Entropy Decoder (REF_06_01_01).
 * @invariant  Recovers exact original byte sequence X of length expected_n (rc == SHARK_OK = 0).
 * @return     SHARK_OK (0) on exact reconstruction, or negative SHARK_ERR_* code (< 0) on error.
 */
SHARK_WORKER_API int32_t shark_worker_col_01_rans_ctx_inv(
    const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n
) {
    return col_01_text_rans_ctx_1d_rw22_ref_06_01_01_inv(src, src_len, dst, expected_n);
}



