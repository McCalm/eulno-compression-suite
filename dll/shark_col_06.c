/* ==============================================================================
 * FILE:         dll/shark_col_06.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * CODENAME:     EULNO
 * PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
 * MODULE:       COL_06 — 22-Expert Log-Depth-Rank & 4-Stage Logit-APM Mixer (--mode max)
 * VERSION:      v2.1.0-beta
 * DATE:         2026-12-23 04:17
 *
 * DESCRIPTION:  Canonical implementation of COL_06_LDR22_MAX_1D_RW22_REF_06_06_01
 *               (see REF_INDEX.md § 16). High-precision neural context mixer for
 *               --mode max combining 22 statistical and structural experts across
 *               128 adaptive regimes, multi-timescale gradient weights (fast, med,
 *               slow meta-blender), a 4-stage cascaded Adaptive Probability Map
 *               (APM1..APM4), Log-Depth Rank symbol binarization (5/8/10 bits),
 *               and backward 32-bit rANS-256 coding (0 float, § 1).
 * ============================================================================== */

#include "shark_worker_internal.h"

enum {
    COL06_REGIMES = 128,
    C6_E_C0 = 0, C6_E_C1, C6_E_C2, C6_E_C3, C6_E_C4, C6_E_C5, C6_E_C6, C6_E_C8, C6_E_C10, C6_E_C12,
    C6_E_SKIP1, C6_E_SKIP2, C6_E_CW, C6_E_CWP, C6_E_CWP2, C6_E_IND1, C6_E_IND2, C6_E_IND4,
    C6_E_PYR, C6_E_M1, C6_E_M2, C6_E_M3,
    COL06_NUM_EXP
};

static inline int col06_rank_to_ld(uint8_t r, uint32_t *out_code) {
    if (r < 16u) { *out_code = (uint32_t)r; return 5; }
    if (r < 80u) { *out_code = (2u << 6) | (uint32_t)(r - 16u); return 8; }
    *out_code = (3u << 8) | (uint32_t)r; return 10;
}

static int32_t col06_build_header(
    const uint8_t *src, int32_t n, uint8_t *b2r, uint8_t *r2b,
    uint8_t *c1_tbl, uint8_t *coupled_map, uint8_t *out_hdr
) {
    uint32_t *cnt = calloc(256, sizeof(uint32_t)), *pcnt = calloc(65536, sizeof(uint32_t));
    uint8_t *used = calloc(256, 1), *p_used = calloc(65536, 1), *p_buf = malloc(512 * 3);
    if (!cnt || !pcnt || !used || !p_used || !p_buf) { free(cnt); free(pcnt); free(used); free(p_used); free(p_buf); return SHARK_ERR_OOM; }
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
        uint32_t code_b = 0; int nbits = col06_rank_to_ld(b2r[bn], &code_b);
        uint32_t partial = 1u;
        for (int shift = nbits - 1; shift >= 0; shift--) {
            int bit = (code_b >> shift) & 1; uint32_t ix = (((uint32_t)bp << 11) | partial) << 1;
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
    uint8_t *c0, *c1, *c2, *c3, *c4, *c5, *c6, *c8, *c10, *c12;
    uint8_t *csk1, *csk2, *cw, *cwp, *cwp2, *pyr;
    uint8_t *ind1_st, *ind2_st, *ind4_st, *ind_cnt, *coupled_map, *b2r, *r2b;
    int32_t *m_ring, *lzp_tbl;
    uint16_t *apm1, *apm2, *apm3, *apm4;
    int32_t *w_fast, *w_med, *w_slow, *w_meta, *vec_buf;
    uint32_t m_c2, m_c3, m_c4, m_c5, m_c6, m_c8, m_c10, m_c12, m_cw, m_mt, m_lzp;
} Col06Arena;

static void col06_arena_free(Col06Arena *a) {
    free(a->c0); free(a->c1); free(a->c2); free(a->c3); free(a->c4); free(a->c5);
    free(a->c6); free(a->c8); free(a->c10); free(a->c12); free(a->csk1); free(a->csk2);
    free(a->cw); free(a->cwp); free(a->cwp2); free(a->pyr);
    free(a->ind1_st); free(a->ind2_st); free(a->ind4_st); free(a->ind_cnt);
    free(a->coupled_map); free(a->b2r); free(a->r2b);
    free(a->m_ring); free(a->lzp_tbl);
    free(a->apm1); free(a->apm2); free(a->apm3); free(a->apm4);
    free(a->w_fast); free(a->w_med); free(a->w_slow); free(a->w_meta); free(a->vec_buf);
}

static int col06_arena_alloc(Col06Arena *a) {
    uint32_t sz_c2 = 1u << 21; a->m_c2 = sz_c2 - 1u;
    uint32_t sz_c3 = 1u << 22; a->m_c3 = sz_c3 - 1u;
    uint32_t sz_c4 = 1u << 22; a->m_c4 = sz_c4 - 1u;
    uint32_t sz_c5 = 1u << 22; a->m_c5 = sz_c5 - 1u;
    uint32_t sz_c6 = 1u << 22; a->m_c6 = sz_c6 - 1u;
    uint32_t sz_c8 = 1u << 22; a->m_c8 = sz_c8 - 1u;
    uint32_t sz_c10 = 1u << 22; a->m_c10 = sz_c10 - 1u;
    uint32_t sz_c12 = 1u << 22; a->m_c12 = sz_c12 - 1u;
    uint32_t sz_cw = 1u << 22; a->m_cw = sz_cw - 1u;
    uint32_t sz_mt = 1u << 21; a->m_mt = sz_mt - 1u;
    uint32_t sz_lzp = 1u << 21; a->m_lzp = sz_lzp - 1u;

    a->c0 = calloc(2048 * 2, 1); a->c1 = calloc(524288u * 2u, 1);
    a->c2 = calloc((size_t)sz_c2 * 2u, 1); a->c3 = calloc((size_t)sz_c3 * 2u, 1);
    a->c4 = calloc((size_t)sz_c4 * 2u, 1); a->c5 = calloc((size_t)sz_c5 * 2u, 1);
    a->c6 = calloc((size_t)sz_c6 * 2u, 1); a->c8 = calloc((size_t)sz_c8 * 2u, 1);
    a->c10 = calloc((size_t)sz_c10 * 2u, 1); a->c12 = calloc((size_t)sz_c12 * 2u, 1);
    a->csk1 = calloc((size_t)sz_c4 * 2u, 1); a->csk2 = calloc((size_t)sz_c4 * 2u, 1);
    a->cw = calloc((size_t)sz_cw * 2u, 1); a->cwp = calloc((size_t)sz_cw * 2u, 1);
    a->cwp2 = calloc((size_t)sz_cw * 2u, 1); a->pyr = calloc(65536 * 2, 1);
    a->ind1_st = calloc(524288u, 1); a->ind2_st = calloc(sz_c2, 1);
    a->ind4_st = calloc(sz_c4, 1); a->ind_cnt = calloc(256 * 2, 1);
    a->coupled_map = calloc(65536, 1); a->b2r = calloc(256, 1); a->r2b = calloc(256, 1);
    a->m_ring = malloc((size_t)sz_mt * 8u * sizeof(int32_t));
    a->lzp_tbl = malloc((size_t)sz_lzp * 8u * sizeof(int32_t));
    a->apm1 = malloc(524288u * 33u * sizeof(uint16_t));
    a->apm2 = malloc(1048576u * 33u * sizeof(uint16_t));
    a->apm3 = malloc(1048576u * 33u * sizeof(uint16_t));
    a->apm4 = malloc(1048576u * 33u * sizeof(uint16_t));
    a->w_fast = malloc(COL06_REGIMES * COL06_NUM_EXP * sizeof(int32_t));
    a->w_med = malloc(COL06_REGIMES * COL06_NUM_EXP * sizeof(int32_t));
    a->w_slow = malloc(COL06_REGIMES * COL06_NUM_EXP * sizeof(int32_t));
    a->w_meta = malloc(COL06_REGIMES * 3 * sizeof(int32_t));
    a->vec_buf = calloc(COL06_NUM_EXP, sizeof(int32_t));
    if (!a->c0 || !a->c1 || !a->c2 || !a->c3 || !a->c4 || !a->c5 || !a->c6 || !a->c8 ||
        !a->c10 || !a->c12 || !a->csk1 || !a->csk2 || !a->cw || !a->cwp || !a->cwp2 || !a->pyr ||
        !a->ind1_st || !a->ind2_st || !a->ind4_st || !a->ind_cnt || !a->coupled_map ||
        !a->b2r || !a->r2b || !a->m_ring || !a->lzp_tbl || !a->apm1 || !a->apm2 ||
        !a->apm3 || !a->apm4 || !a->w_fast || !a->w_med || !a->w_slow || !a->w_meta || !a->vec_buf) return 0;

    memset(a->m_ring, -1, (size_t)sz_mt * 8u * sizeof(int32_t));
    memset(a->lzp_tbl, -1, (size_t)sz_lzp * 8u * sizeof(int32_t));
    for (uint32_t c = 0; c < 524288u; c++) for (uint32_t q = 0; q < 33u; q++) a->apm1[c * 33u + q] = (uint16_t)col01_clamp((int)(q * 128u), 1, 4095);
    for (uint32_t c = 0; c < 1048576u; c++) {
        for (uint32_t q = 0; q < 33u; q++) {
            uint16_t iq = (uint16_t)col01_clamp((int)(q * 128u), 1, 4095);
            a->apm2[c * 33u + q] = iq; a->apm3[c * 33u + q] = iq; a->apm4[c * 33u + q] = iq;
        }
    }
    for (int r = 0; r < COL06_REGIMES; r++) {
        for (int k = 0; k < COL06_NUM_EXP; k++) { a->w_fast[r * COL06_NUM_EXP + k] = 44; a->w_med[r * COL06_NUM_EXP + k] = 52; a->w_slow[r * COL06_NUM_EXP + k] = 60; }
        a->w_meta[r * 3 + 0] = 1365; a->w_meta[r * 3 + 1] = 1365; a->w_meta[r * 3 + 2] = 1366;
    }
    return 1;
}

typedef struct {
    uint32_t h2, h3, h4, h5, h6, h8, h10, h12, hsk1, hsk2, hw, hwp, hwp2, apex;
    int32_t m1_ref, m2_ref, m3_ref, m1_len, m2_len, m3_len, surprise_ema;
    uint8_t b1, cnt_cap;
    int apm_shift, skip_learn;
} Col06Step;

static inline void col06_prepare_byte(
    Col06Arena *a, const uint8_t *hist, int32_t idx, Col06Step *c,
    uint32_t *wh, uint32_t *wph, uint32_t *wph2, uint32_t *wlen, uint32_t *nlen, uint32_t *wfirst
) {
    uint8_t b1 = (idx >= 1) ? hist[idx - 1] : 0, b2 = (idx >= 2) ? hist[idx - 2] : 0;
    uint8_t b3 = (idx >= 3) ? hist[idx - 3] : 0, b4 = (idx >= 4) ? hist[idx - 4] : 0;
    uint8_t b5 = (idx >= 5) ? hist[idx - 5] : 0, b6 = (idx >= 6) ? hist[idx - 6] : 0;
    uint8_t b7 = (idx >= 7) ? hist[idx - 7] : 0, b8 = (idx >= 8) ? hist[idx - 8] : 0;
    uint8_t b9 = (idx >= 9) ? hist[idx - 9] : 0, b10 = (idx >= 10) ? hist[idx - 10] : 0;
    uint8_t b11 = (idx >= 11) ? hist[idx - 11] : 0, b12 = (idx >= 12) ? hist[idx - 12] : 0;
    c->b1 = b1;
    int max_d = (c->surprise_ema < 950) ? 1024 : ((c->surprise_ema < 1650) ? 512 : 128);
    c->apm_shift = (c->surprise_ema < 950) ? 4 : ((c->surprise_ema < 1650) ? 5 : 6);
    c->cnt_cap = (c->surprise_ema > 1450) ? 160u : 254u;

    if (c->m1_ref >= 0) { if (hist[c->m1_ref] == b1 && c->m1_len < max_d) { c->m1_ref++; c->m1_len++; } else { c->m1_ref = -1; c->m1_len = 0; } }
    if (c->m2_ref >= 0) { if (hist[c->m2_ref] == b1 && c->m2_len < max_d) { c->m2_ref++; c->m2_len++; } else { c->m2_ref = -1; c->m2_len = 0; } }
    if (c->m3_ref >= 0) { if (hist[c->m3_ref] == b1 && c->m3_len < 16384) { c->m3_ref++; c->m3_len++; } else { c->m3_ref = -1; c->m3_len = 0; } }
    if (idx >= 8) {
        uint64_t sig8 = ((uint64_t)b8 << 56) | ((uint64_t)b7 << 48) | ((uint64_t)b6 << 40) | ((uint64_t)b5 << 32) |
                        ((uint64_t)b4 << 24) | ((uint64_t)b3 << 16) | ((uint64_t)b2 << 8) | (uint64_t)b1;
        uint32_t lbase = ((uint32_t)((sig8 * 11400714819323198485ULL) >> 43) & a->m_lzp) << 3;
        for (int s = 0; s < 8; s++) {
            int32_t lc = a->lzp_tbl[lbase + (uint32_t)s];
            if (c->m3_ref < 0 && lc >= 8 && lc < idx && hist[lc - 1] == b1 && hist[lc - 2] == b2 && hist[lc - 3] == b3 && hist[lc - 4] == b4) { c->m3_ref = lc; c->m3_len = 8; }
        }
        for (int s = 7; s >= 1; s--) a->lzp_tbl[lbase + (uint32_t)s] = a->lzp_tbl[lbase + (uint32_t)(s - 1)];
        a->lzp_tbl[lbase] = idx;
    }
    if (idx >= 8) {
        uint32_t mh = (((uint32_t)b6 * 83492791u) ^ ((uint32_t)b4 * 97531u) ^ ((uint32_t)b2 * 2654435761u) ^ ((uint32_t)b1 * 2246822519u)) & a->m_mt;
        uint32_t rbase = mh << 3;
        int w_slot = 0, w_len = 1 << 20;
        for (uint32_t s = 0; s < 8u; s++) {
            int32_t cand = a->m_ring[rbase + s];
            int cl = (cand >= 8 && cand < idx && hist[cand - 1] == b1 && hist[cand - 2] == b2) ? 2 : 0;
            if (cl == 2) { while (cl < max_d && cand - cl - 1 >= 0 && hist[cand - cl - 1] == hist[idx - cl - 1]) cl++; }
            if (cl < w_len) { w_len = cl; w_slot = (int)s; }
            if (cl > c->m1_len) { c->m2_len = c->m1_len; c->m2_ref = c->m1_ref; c->m1_len = cl; c->m1_ref = cand; }
            else if (cl > c->m2_len && cand != c->m1_ref) { c->m2_len = cl; c->m2_ref = cand; }
        }
        a->m_ring[rbase + (uint32_t)w_slot] = idx;
    }

    int r1 = (idx >= 1) ? (int)a->b2r[b1] : 0, r2 = (idx >= 2) ? (int)a->b2r[b2] : 0, r3 = (idx >= 3) ? (int)a->b2r[b3] : 0;
    int d1_now = r1 - r2, d2_raw = d1_now - (r2 - r3);
    uint32_t d2_cat = (d2_raw <= -8) ? 0u : ((d2_raw >= 8) ? 1u : ((abs(d1_now) <= 2 && abs(r2 - r3) <= 2) ? 2u : 3u));
    uint32_t coup_b = (uint32_t)a->coupled_map[((uint32_t)b2 << 8) | (uint32_t)b1];
    c->apex = ((uint32_t)col01_clamp(r1 >> 2, 0, 15) << 12) | ((uint32_t)(col01_clamp(d1_now, -7, 7) + 7) << 8) | (d2_cat << 6) | (coup_b << 5);
    c->h2 = (((uint32_t)b2 * 1315423911u) ^ ((uint32_t)b1 * 2654435761u)) & a->m_c2;
    c->h3 = (((uint32_t)b3 * 97531u) ^ c->h2) & a->m_c3;
    c->h4 = (((uint32_t)b4 * 19349663u) ^ c->h3) & a->m_c4;
    c->h5 = (((uint32_t)b5 * 73856093u) ^ c->h4) & a->m_c5;
    c->h6 = (((uint32_t)b6 * 83492791u) ^ c->h5) & a->m_c6;
    c->h8 = (((uint32_t)b8 * 2246822519u) ^ ((uint32_t)b7 * 3266489917u) ^ c->h6) & a->m_c8;
    c->h10 = (((uint32_t)b10 * 668265263u) ^ ((uint32_t)b9 * 374761393u) ^ c->h8) & a->m_c10;
    c->h12 = (((uint32_t)b12 * 16777619u) ^ ((uint32_t)b11 * 2166136261u) ^ c->h10) & a->m_c12;
    c->hsk1 = (((uint32_t)b5 * 19349663u) ^ ((uint32_t)b3 * 1315423911u) ^ ((uint32_t)b1 * 2654435761u)) & a->m_c4;
    c->hsk2 = (((uint32_t)b6 * 83492791u) ^ ((uint32_t)b4 * 97531u) ^ ((uint32_t)b2 * 2654435761u)) & a->m_c4;
    c->hw = (*nlen > 0u) ? ((*nlen * 2654435761u) ^ ((uint32_t)b1 * 97531u)) : ((*wh >> 6) ^ (*wfirst * 19349663u));
    c->hwp = ((*wph * 2654435761u) ^ *wh ^ (*wlen * 97531u) ^ (*wfirst * 1315423911u)) >> 6;
    c->hwp2 = ((*wph2 * 19349663u) ^ (*wph * 1315423911u) ^ *wh) >> 6;
    c->skip_learn = (c->m3_len >= 12);
    uint8_t ct = COL01_CHAR_TYPE_LUT[b1];
    if (ct == 2u) { (*nlen)++; if (*wh != 0u) { *wph2 = *wph; *wph = *wh; *wh = 0u; *wlen = 0u; *wfirst = 0u; } }
    else if (ct == 1u) { if (*wlen == 0u) *wfirst = (uint32_t)b1; *wh = ((*wh * 16777619u) ^ (uint32_t)b1); (*wlen)++; *nlen = 0u; }
    else { if (*wh != 0u) { *wph2 = *wph; *wph = *wh; } *wh = 0u; *wlen = 0u; *nlen = 0u; *wfirst = 0u; }
}

static inline uint16_t col06_eval_bit(
    Col06Arena *a, const uint8_t *hist, Col06Step *c, uint32_t partial,
    int known_bit, int is_decode, uint32_t *state, const uint8_t *stream, int32_t *pos, int32_t hdr_len
) {
    const int16_t *str_lut = COL01_STRETCH_LUT;
    const uint16_t *sq_lut = COL01_SQUASH_LUT, *lap_lut = COL01_LAPLACE_LUT;
    uint32_t i0 = partial & 2047u, i1 = (((uint32_t)c->b1 << 11) | partial) & 524287u;
    uint32_t i2 = (c->h2 ^ partial) & a->m_c2, i3 = (c->h3 ^ partial) & a->m_c3, i4 = (c->h4 ^ partial) & a->m_c4;
    uint32_t i5 = (c->h5 ^ partial) & a->m_c5, i6 = (c->h6 ^ partial) & a->m_c6, i8 = (c->h8 ^ partial) & a->m_c8;
    uint32_t i10 = (c->h10 ^ partial) & a->m_c10, i12 = (c->h12 ^ partial) & a->m_c12;
    uint32_t isk1 = (c->hsk1 ^ partial) & a->m_c4, isk2 = (c->hsk2 ^ partial) & a->m_c4;
    uint32_t iw = (c->hw ^ partial) & a->m_cw, iwp = (c->hwp ^ partial) & a->m_cw, iwp2 = (c->hwp2 ^ partial) & a->m_cw;
    uint32_t ipyr = (c->apex ^ partial) & 65535u;
    uint8_t ih1 = a->ind1_st[i1], ih2 = a->ind2_st[i2], ih4 = a->ind4_st[i4];

    int32_t *vec = a->vec_buf;
    vec[C6_E_C0] = col01_eval_ctx(a->c0, i0, lap_lut, str_lut); vec[C6_E_C1] = col01_eval_ctx(a->c1, i1, lap_lut, str_lut);
    vec[C6_E_C2] = col01_eval_ctx(a->c2, i2, lap_lut, str_lut); vec[C6_E_C3] = col01_eval_ctx(a->c3, i3, lap_lut, str_lut);
    vec[C6_E_C4] = col01_eval_ctx(a->c4, i4, lap_lut, str_lut); vec[C6_E_C5] = col01_eval_ctx(a->c5, i5, lap_lut, str_lut);
    vec[C6_E_C6] = col01_eval_ctx(a->c6, i6, lap_lut, str_lut); vec[C6_E_C8] = col01_eval_ctx(a->c8, i8, lap_lut, str_lut);
    vec[C6_E_C10] = col01_eval_ctx(a->c10, i10, lap_lut, str_lut); vec[C6_E_C12] = col01_eval_ctx(a->c12, i12, lap_lut, str_lut);
    vec[C6_E_SKIP1] = col01_eval_ctx(a->csk1, isk1, lap_lut, str_lut); vec[C6_E_SKIP2] = col01_eval_ctx(a->csk2, isk2, lap_lut, str_lut);
    vec[C6_E_CW] = col01_eval_ctx(a->cw, iw, lap_lut, str_lut); vec[C6_E_CWP] = col01_eval_ctx(a->cwp, iwp, lap_lut, str_lut);
    vec[C6_E_CWP2] = col01_eval_ctx(a->cwp2, iwp2, lap_lut, str_lut); vec[C6_E_PYR] = col01_eval_ctx(a->pyr, ipyr, lap_lut, str_lut);
    vec[C6_E_IND1] = col01_eval_ctx(a->ind_cnt, ih1, lap_lut, str_lut); vec[C6_E_IND2] = col01_eval_ctx(a->ind_cnt, ih2, lap_lut, str_lut);
    vec[C6_E_IND4] = col01_eval_ctx(a->ind_cnt, ih4, lap_lut, str_lut);

    int bit_idx = 31 - __builtin_clz(partial);
    vec[C6_E_M1] = 0; vec[C6_E_M2] = 0; vec[C6_E_M3] = 0;
    if (c->m1_ref >= 0) { uint32_t mc = 0; int ml = col06_rank_to_ld(a->b2r[hist[c->m1_ref]], &mc); int ms = ml - 1 - bit_idx; if (ms >= 0 && ((1u << bit_idx) | (mc >> (ms + 1))) == partial) { int32_t v = col01_clamp(320 + c->m1_len * 75, 0, 2045); vec[C6_E_M1] = ((mc >> ms) & 1) ? v : -v; } else c->m1_ref = -1; }
    if (c->m2_ref >= 0) { uint32_t mc = 0; int ml = col06_rank_to_ld(a->b2r[hist[c->m2_ref]], &mc); int ms = ml - 1 - bit_idx; if (ms >= 0 && ((1u << bit_idx) | (mc >> (ms + 1))) == partial) { int32_t v = col01_clamp(250 + c->m2_len * 65, 0, 1950); vec[C6_E_M2] = ((mc >> ms) & 1) ? v : -v; } else c->m2_ref = -1; }
    if (c->m3_ref >= 0) { uint32_t mc = 0; int ml = col06_rank_to_ld(a->b2r[hist[c->m3_ref]], &mc); int ms = ml - 1 - bit_idx; if (ms >= 0 && ((1u << bit_idx) | (mc >> (ms + 1))) == partial) { int32_t v = col01_clamp(540 + c->m3_len * 95, 0, 2047); vec[C6_E_M3] = ((mc >> ms) & 1) ? v : -v; } else { c->m3_ref = -1; c->m3_len = 0; } }

    uint32_t reg = (((uint32_t)c->b1 >> 3) << 2) | ((uint32_t)(COL01_CHAR_TYPE_LUT[c->b1] & 1u) << 1) | ((c->m1_len > 0 || c->m3_len > 0) ? 1u : 0u);
    uint32_t r_off = (reg & (COL06_REGIMES - 1)) * COL06_NUM_EXP;
    int32_t *wf = a->w_fast + r_off, *wm = a->w_med + r_off, *ws = a->w_slow + r_off, *wmeta = a->w_meta + (reg & (COL06_REGIMES - 1)) * 3;
    int64_t af = 0, am = 0, as = 0;
    for (int k = 0; k < COL06_NUM_EXP; k++) { int64_t vk = (int64_t)vec[k]; af += (int64_t)wf[k] * vk; am += (int64_t)wm[k] * vk; as += (int64_t)ws[k] * vk; }
    int32_t pf_l = col01_clamp((int)(af >> 8), -2047, 2047), pm_l = col01_clamp((int)(am >> 8), -2047, 2047), ps_l = col01_clamp((int)(as >> 8), -2047, 2047);
    int32_t p_raw = sq_lut[col01_clamp((int)(((int64_t)wmeta[0] * pf_l + (int64_t)wmeta[1] * pm_l + (int64_t)wmeta[2] * ps_l) >> 12), -2047, 2047) + 2048];

    uint32_t b_a1 = i1 * 33u + ((uint32_t)p_raw >> 7); int32_t r1 = p_raw & 127, a1_0 = a->apm1[b_a1], a1_1 = a->apm1[b_a1 + 1];
    int32_t p_a1 = (a1_0 * (128 - r1) + a1_1 * r1) >> 7;
    uint32_t b_a2 = ((((c->h2 & 0x1FFu) << 11) | i0) & 1048575u) * 33u + ((uint32_t)p_a1 >> 7); int32_t r2 = p_a1 & 127, a2_0 = a->apm2[b_a2], a2_1 = a->apm2[b_a2 + 1];
    int32_t p_a2 = (a2_0 * (128 - r2) + a2_1 * r2) >> 7;
    uint32_t b_a3 = ((((c->hw & 0x1FFu) << 11) | i0) & 1048575u) * 33u + ((uint32_t)p_a2 >> 7); int32_t r3 = p_a2 & 127, a3_0 = a->apm3[b_a3], a3_1 = a->apm3[b_a3 + 1];
    int32_t p_a3 = (a3_0 * (128 - r3) + a3_1 * r3) >> 7;
    uint32_t b_a4 = ((((c->h4 & 0x1FFu) << 11) | i0) & 1048575u) * 33u + ((uint32_t)p_a3 >> 7); int32_t r4 = p_a3 & 127, a4_0 = a->apm4[b_a4], a4_1 = a->apm4[b_a4 + 1];
    int32_t p_a4 = (a4_0 * (128 - r4) + a4_1 * r4) >> 7;
    uint16_t p1 = sq_lut[col01_clamp(((int32_t)str_lut[p_raw] + (int32_t)str_lut[p_a1] + (int32_t)str_lut[p_a2] + 2 * (int32_t)str_lut[p_a3] + 3 * (int32_t)str_lut[p_a4]) / 8 + 2048, 0, 4095)];

    int bit = known_bit;
    if (is_decode) {
        uint32_t p0 = COL01_RANS_M - (uint32_t)p1, slot = (*state) & (COL01_RANS_M - 1u);
        if (slot < p0) { bit = 0; *state = p0 * ((*state) >> COL01_RANS_BITS) + slot; }
        else           { bit = 1; *state = (uint32_t)p1 * ((*state) >> COL01_RANS_BITS) + (slot - p0); }
        while (*state < COL01_RANS_L && *pos > hdr_len) {
            if (*pos < hdr_len + 2) return 0xFFFFu;
            *pos -= 2; *state = ((*state) << 16) | (uint32_t)stream[*pos] | ((uint32_t)stream[*pos + 1] << 8);
        }
    }
    int32_t target = bit ? 4095 : 1, err = target - p_raw;
    c->surprise_ema += (abs(err) - c->surprise_ema) >> 5;
    if (!c->skip_learn) {
        col01_bump_cap(a->c0, i0, bit, c->cnt_cap); col01_bump_cap(a->c1, i1, bit, c->cnt_cap); col01_bump_cap(a->c2, i2, bit, c->cnt_cap);
        col01_bump_cap(a->c3, i3, bit, c->cnt_cap); col01_bump_cap(a->c4, i4, bit, c->cnt_cap); col01_bump_cap(a->c5, i5, bit, c->cnt_cap);
        col01_bump_cap(a->c6, i6, bit, c->cnt_cap); col01_bump_cap(a->c8, i8, bit, c->cnt_cap); col01_bump_cap(a->c10, i10, bit, c->cnt_cap);
        col01_bump_cap(a->c12, i12, bit, c->cnt_cap); col01_bump_cap(a->csk1, isk1, bit, c->cnt_cap); col01_bump_cap(a->csk2, isk2, bit, c->cnt_cap);
        col01_bump_cap(a->cw, iw, bit, c->cnt_cap); col01_bump_cap(a->cwp, iwp, bit, c->cnt_cap); col01_bump_cap(a->cwp2, iwp2, bit, c->cnt_cap);
        col01_bump_cap(a->pyr, ipyr, bit, c->cnt_cap); col01_bump_cap(a->ind_cnt, ih1, bit, c->cnt_cap);
        col01_bump_cap(a->ind_cnt, ih2, bit, c->cnt_cap); col01_bump_cap(a->ind_cnt, ih4, bit, c->cnt_cap);
    }
    a->ind1_st[i1] = (uint8_t)((ih1 << 1) | (uint8_t)bit); a->ind2_st[i2] = (uint8_t)((ih2 << 1) | (uint8_t)bit); a->ind4_st[i4] = (uint8_t)((ih4 << 1) | (uint8_t)bit);
    a->apm1[b_a1] = (uint16_t)col01_clamp(a1_0 + ((target - a1_0) >> c->apm_shift), 1, 4095); a->apm1[b_a1 + 1] = (uint16_t)col01_clamp(a1_1 + ((target - a1_1) >> c->apm_shift), 1, 4095);
    a->apm2[b_a2] = (uint16_t)col01_clamp(a2_0 + ((target - a2_0) >> (c->apm_shift + 1)), 1, 4095); a->apm2[b_a2 + 1] = (uint16_t)col01_clamp(a2_1 + ((target - a2_1) >> (c->apm_shift + 1)), 1, 4095);
    a->apm3[b_a3] = (uint16_t)col01_clamp(a3_0 + ((target - a3_0) >> (c->apm_shift + 1)), 1, 4095); a->apm3[b_a3 + 1] = (uint16_t)col01_clamp(a3_1 + ((target - a3_1) >> (c->apm_shift + 1)), 1, 4095);
    a->apm4[b_a4] = (uint16_t)col01_clamp(a4_0 + ((target - a4_0) >> (c->apm_shift + 2)), 1, 4095); a->apm4[b_a4 + 1] = (uint16_t)col01_clamp(a4_1 + ((target - a4_1) >> (c->apm_shift + 2)), 1, 4095);
    for (int k = 0; k < COL06_NUM_EXP; k++) { int32_t vk = vec[k]; if (vk != 0) { wf[k] = col01_clamp(wf[k] + ((err * vk) >> 16), -4096, 4096); wm[k] = col01_clamp(wm[k] + ((err * vk) >> 18), -4096, 4096); ws[k] = col01_clamp(ws[k] + ((err * vk) >> 20), -4096, 4096); } }
    wmeta[0] = col01_clamp(wmeta[0] + ((err * pf_l) >> 18), 256, 3072); wmeta[1] = col01_clamp(wmeta[1] + ((err * pm_l) >> 18), 256, 3072); wmeta[2] = col01_clamp(wmeta[2] + ((err * ps_l) >> 18), 256, 3072);
    return is_decode ? (uint16_t)bit : p1;
}

/**
 * @brief      COL_06 22-Expert Log-Depth-Rank & 4-Stage Logit-APM Encoder (REF_06_06_01).
 * @math       22-expert multi-timescale mixer + 4x APM + Log-Depth Rank rANS-256 (0 float).
 * @return     Compressed byte count (> 0) on success, or negative SHARK_ERR_* code (< 0) on error.
 */
SHARK_WORKER_API int32_t shark_worker_col_06_ldr22_max_fwd(
    const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap
) {
    if (!src || !dst || n <= 0 || n > COL01_MAX_SAFE_N) return SHARK_ERR_NULL_OR_BOUNDS;
    if (dst_cap < 4096) return SHARK_ERR_DST_CAP;
    if (!col01_init_tables()) return SHARK_ERR_OOM;
    Col06Arena a = {0};
    uint8_t *bits = malloc((size_t)n * 10u);
    uint16_t *p1s = malloc((size_t)n * 10u * sizeof(uint16_t));
    if (!bits || !p1s || !col06_arena_alloc(&a)) { free(bits); free(p1s); col06_arena_free(&a); return SHARK_ERR_OOM; }
    int32_t hdr_len = col06_build_header(src, n, a.b2r, a.r2b, a.c1, a.coupled_map, dst + 4);
    if (hdr_len < 0) { free(bits); free(p1s); col06_arena_free(&a); return hdr_len; }
    hdr_len += 4;
    Col06Step ctx = {0}; ctx.m1_ref = -1; ctx.m2_ref = -1; ctx.m3_ref = -1; ctx.surprise_ema = 1400;
    uint32_t wh = 0, wph = 0, wph2 = 0, wlen = 0, nlen = 0, wfirst = 0;
    int64_t tot_bits = 0;
    for (int32_t idx = 0; idx < n; idx++) {
        col06_prepare_byte(&a, src, idx, &ctx, &wh, &wph, &wph2, &wlen, &nlen, &wfirst);
        uint32_t code_b = 0; int nbits = col06_rank_to_ld(a.b2r[src[idx]], &code_b);
        uint32_t partial = 1u;
        for (int shift = nbits - 1; shift >= 0; shift--) {
            int bit = (code_b >> shift) & 1;
            bits[tot_bits] = (uint8_t)bit;
            p1s[tot_bits] = col06_eval_bit(&a, src, &ctx, partial, bit, 0, NULL, NULL, NULL, hdr_len);
            tot_bits++; partial = (partial << 1) | (uint32_t)bit;
        }
    }
    uint32_t state = COL01_RANS_L; int32_t out_pos = hdr_len;
    for (int64_t i = tot_bits - 1; i >= 0; i--) {
        uint16_t p1 = p1s[i]; uint8_t bit = bits[i];
        uint32_t f = bit ? (uint32_t)p1 : ((uint32_t)COL01_RANS_M - (uint32_t)p1);
        uint32_t c = bit ? ((uint32_t)COL01_RANS_M - (uint32_t)p1) : 0u;
        uint32_t x_max = ((COL01_RANS_L >> COL01_RANS_BITS) << 16) * f;
        while (state >= x_max) {
            if (out_pos + 2 > dst_cap) { free(bits); free(p1s); col06_arena_free(&a); return SHARK_ERR_DST_CAP; }
            dst[out_pos++] = (uint8_t)(state & 0xFFu); dst[out_pos++] = (uint8_t)((state >> 8) & 0xFFu); state >>= 16;
        }
        state = ((state / f) << COL01_RANS_BITS) + (state % f) + c;
    }
    shark_wr_le32(dst + 0, state);
    free(bits); free(p1s); col06_arena_free(&a);
    return (out_pos < n) ? out_pos : SHARK_ERR_MDL_BYPASS;
}

/**
 * @brief      COL_06 22-Expert Log-Depth-Rank & 4-Stage Logit-APM Decoder (REF_06_06_01).
 * @invariant  Recovers exact byte sequence X of length expected_n (rc == SHARK_OK = 0).
 * @return     SHARK_OK (0) on exact reconstruction, or negative SHARK_ERR_* code (< 0) on error.
 */
SHARK_WORKER_API int32_t shark_worker_col_06_ldr22_max_inv(
    const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n
) {
    if (!src || src_len < 8 || !dst || expected_n <= 0 || expected_n > COL01_MAX_SAFE_N) return SHARK_ERR_NULL_OR_BOUNDS;
    if (!col01_init_tables()) return SHARK_ERR_OOM;
    uint32_t init_state = shark_rd_le32(src + 0);
    const uint8_t *p_body = src + 4; int32_t body_len = src_len - 4;
    Col06Arena a = {0};
    if (!col06_arena_alloc(&a)) { col06_arena_free(&a); return SHARK_ERR_OOM; }
    int n_act = (int)p_body[0] | ((int)p_body[1] << 8), n_pairs = (int)p_body[2] | ((int)p_body[3] << 8);
    int32_t hdr_len = 4 + n_act + n_pairs * 3;
    if (n_act <= 0 || n_act > 256 || n_pairs < 0 || n_pairs > 512 || body_len < hdr_len) { col06_arena_free(&a); return SHARK_ERR_COL06_HDR; }
    for (int r = 0; r < n_act; r++) { uint8_t b = p_body[4 + r]; a.r2b[r] = b; a.b2r[b] = (uint8_t)r; }
    const uint8_t *p_ptr = p_body + 4 + n_act;
    for (int k = 0; k < n_pairs; k++) {
        uint8_t bp = p_ptr[k * 3], bn = p_ptr[k * 3 + 1], bst = p_ptr[k * 3 + 2];
        a.coupled_map[((uint32_t)bp << 8) | (uint32_t)bn] = 1u;
        uint32_t code_b = 0; int nbits = col06_rank_to_ld(a.b2r[bn], &code_b), partial = 1u;
        for (int shift = nbits - 1; shift >= 0; shift--) {
            int bit = (code_b >> shift) & 1; uint32_t ix = (((uint32_t)bp << 11) | partial) << 1;
            uint32_t v = (uint32_t)a.c1[ix + bit] + (uint32_t)bst;
            a.c1[ix + bit] = (uint8_t)(v > 200u ? 200u : v);
            if (a.c1[ix + (1 - bit)] == 0u) a.c1[ix + (1 - bit)] = 1u;
            partial = (partial << 1) | (uint32_t)bit;
        }
    }
    Col06Step ctx = {0}; ctx.m1_ref = -1; ctx.m2_ref = -1; ctx.m3_ref = -1; ctx.surprise_ema = 1400;
    uint32_t wh = 0, wph = 0, wph2 = 0, wlen = 0, nlen = 0, wfirst = 0, state = init_state;
    int32_t pos = body_len;
    for (int32_t idx = 0; idx < expected_n; idx++) {
        col06_prepare_byte(&a, dst, idx, &ctx, &wh, &wph, &wph2, &wlen, &nlen, &wfirst);
        uint16_t b0 = col06_eval_bit(&a, dst, &ctx, 1u, 0, 1, &state, p_body, &pos, hdr_len);
        if (b0 == 0xFFFFu) { col06_arena_free(&a); return SHARK_ERR_COL06_BIT_TRUNC; }
        uint32_t partial = 2u | (uint32_t)b0, code_b = (uint32_t)b0; int nbits = 5;
        if (b0 == 1u) {
            uint16_t b1 = col06_eval_bit(&a, dst, &ctx, partial, 0, 1, &state, p_body, &pos, hdr_len);
            if (b1 == 0xFFFFu) { col06_arena_free(&a); return SHARK_ERR_COL06_BIT_TRUNC; }
            partial = (partial << 1) | (uint32_t)b1; code_b = (code_b << 1) | (uint32_t)b1;
            nbits = (b1 == 0u) ? 8 : 10;
        }
        int rem = nbits - ((b0 == 0u) ? 1 : 2);
        for (int s = rem - 1; s >= 0; s--) {
            uint16_t bit = col06_eval_bit(&a, dst, &ctx, partial, 0, 1, &state, p_body, &pos, hdr_len);
            if (bit == 0xFFFFu) { col06_arena_free(&a); return SHARK_ERR_COL06_BIT_TRUNC; }
            partial = (partial << 1) | (uint32_t)bit; code_b = (code_b << 1) | (uint32_t)bit;
        }
        uint8_t rec_r = (nbits == 5) ? (uint8_t)code_b : ((nbits == 8) ? (uint8_t)((code_b & 63u) + 16u) : (uint8_t)(code_b & 255u));
        if ((int)rec_r >= n_act) { col06_arena_free(&a); return SHARK_ERR_COL06_RANK_OOB; }
        dst[idx] = a.r2b[rec_r];
    }
    int32_t rc = (state == COL01_RANS_L && pos == hdr_len) ? SHARK_OK : SHARK_ERR_COL06_RANS_END;
    col06_arena_free(&a);
    return rc;
}



