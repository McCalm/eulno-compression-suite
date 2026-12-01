/* ==============================================================================
 * FILE:         eulno_shark_fast_core.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       C99 17-Expert Knowledge-Tetrahedron Bit-Mixer (v6.3.1)
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v6.3.1 (HARDENED_SAFE - NULL-Checked Tables & Bounds)
 * DATE:         2026-12-01 05:31
 *
 * DESCRIPTION:  Hardens v6.3.0 with complete NULL checks across all lookup
 *               table and tetra-header allocations, strict odd-byte rANS
 *               renormalization guards, and thread-safe one-time init.
 * ============================================================================== */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define EULNO_EXPORT __declspec(dllexport)
static INIT_ONCE TABLES_ONCE = INIT_ONCE_STATIC_INIT;
#else
#include <pthread.h>
#define EULNO_EXPORT __attribute__((visibility("default")))
static pthread_once_t TABLES_ONCE = PTHREAD_ONCE_INIT;
#endif

enum {
    RANS_B_BITS   = 12,
    RANS_B_M      = 4096,
    RANS_B_L      = 65536,
    LUT_SZ        = 4096,
    LAP_SZ        = 65536,
    BYTE_SZ       = 256,
    REGIMES       = 64,
    MAX_SAFE_N    = 134217728,
    E_C0 = 0, E_C1, E_C2, E_C3, E_C4, E_C6, E_CS, E_SKIP, E_CW, E_CWP,
    E_IND1, E_IND2, E_IND4, E_PYR, E_M1, E_M2, E_M3,
    NUM_EXP
};

static int16_t  *STRETCH_LUT   = NULL;
static uint16_t *SQUASH_LUT    = NULL;
static uint16_t *LAPLACE_LUT   = NULL;
static uint8_t  *CHAR_TYPE_LUT = NULL;
static void build_tables_impl(void) {
    int16_t  *t_st = malloc(LUT_SZ * sizeof(int16_t));
    uint16_t *t_sq = malloc(LUT_SZ * sizeof(uint16_t));
    uint16_t *t_la = malloc(LAP_SZ * sizeof(uint16_t));
    uint8_t  *t_ct = malloc(BYTE_SZ * sizeof(uint8_t));
    if (!t_st || !t_sq || !t_la || !t_ct) {
        free(t_st); free(t_sq); free(t_la); free(t_ct);
        return;
    }
    for (int p = 0; p < LUT_SZ; p++) {
        double pf = (p < 1 ? 1 : (p > 4095 ? 4095 : p)) / 4096.0;
        int val = (int)llround(256.0 * log(pf / (1.0 - pf)));
        *(t_st + p) = (int16_t)(val < -2047 ? -2047 : (val > 2047 ? 2047 : val));
    }
    for (int idx = 0; idx < LUT_SZ; idx++) {
        double pf = 1.0 / (1.0 + exp(-((idx - 2048) / 256.0)));
        int q = (int)llround(pf * 4096.0);
        *(t_sq + idx) = (uint16_t)(q < 1 ? 1 : (q > 4095 ? 4095 : q));
    }
    for (int n0 = 0; n0 < BYTE_SZ; n0++) {
        int base = n0 << 8;
        for (int n1 = 0; n1 < BYTE_SZ; n1++) {
            int p = ((n1 << 12) + 2048) / (n0 + n1 + 1);
            *(t_la + (base | n1)) = (uint16_t)(p < 1 ? 1 : (p > 4095 ? 4095 : p));
        }
    }
    for (int b = 0; b < BYTE_SZ; b++) {
        if (b >= 48 && b <= 57) *(t_ct + b) = 2u;
        else if ((b >= 65 && b <= 90) || (b >= 97 && b <= 122) || b == 95 || b >= 128) *(t_ct + b) = 1u;
        else *(t_ct + b) = 0u;
    }
    STRETCH_LUT = t_st; SQUASH_LUT = t_sq; LAPLACE_LUT = t_la; CHAR_TYPE_LUT = t_ct;
}

#ifdef _WIN32
static BOOL CALLBACK init_tables_win32(PINIT_ONCE once, PVOID param, PVOID *ctx) {
    (void)once; (void)param; (void)ctx; build_tables_impl(); return TRUE;
}
static int init_tables(void) {
    InitOnceExecuteOnce(&TABLES_ONCE, init_tables_win32, NULL, NULL);
    return (STRETCH_LUT && SQUASH_LUT && LAPLACE_LUT && CHAR_TYPE_LUT) ? 1 : 0;
}
#else
static int init_tables(void) {
    pthread_once(&TABLES_ONCE, build_tables_impl);
    return (STRETCH_LUT && SQUASH_LUT && LAPLACE_LUT && CHAR_TYPE_LUT) ? 1 : 0;
}
#endif
static inline int is_valid_params(int32_t n, uint8_t stride, uint8_t table_scale) {
    if (n <= 0 || n > MAX_SAFE_N || stride == 0) return 0;
    return (table_scale == 1 || table_scale == 2 || table_scale == 4 || table_scale == 16);
}

static inline void bump_counter_cap(uint8_t *tbl, uint32_t idx, int bit, uint8_t cap) {
    uint32_t off = (idx << 1) + (uint32_t)bit;
    uint8_t val = *(tbl + off);
    if (val < cap) *(tbl + off) = (uint8_t)(val + 1);
    else {
        *(tbl + (idx << 1))     = (uint8_t)((*(tbl + (idx << 1)) + 1) >> 1);
        *(tbl + (idx << 1) + 1) = (uint8_t)((*(tbl + (idx << 1) + 1) + 1) >> 1);
    }
}

static inline int clamp_i(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static inline int probe_match(int32_t cand, int32_t idx, const uint8_t *hist, uint8_t b1, uint8_t b2, int max_depth) {
    if (cand < 6 || cand >= idx || *(hist + cand - 1) != b1 || *(hist + cand - 2) != b2) return 0;
    int m_len = 2;
    while (m_len < max_depth && cand - m_len - 1 >= 0 && *(hist + cand - m_len - 1) == *(hist + idx - m_len - 1)) m_len++;
    return m_len;
}

static int32_t build_tetra_header(
    const uint8_t *src, int32_t n, uint8_t *b2r, uint8_t *r2b,
    uint8_t *c1_tbl, uint8_t *coupled_map, uint8_t *out_hdr
) {
    uint32_t *cnt = calloc(256, sizeof(uint32_t));
    uint32_t *pcnt = calloc(65536, sizeof(uint32_t));
    uint8_t *used = calloc(256, 1);
    uint8_t *p_used = calloc(65536, 1);
    uint8_t *p_buf = malloc(512 * 3);
    if (!cnt || !pcnt || !used || !p_used || !p_buf) {
        free(cnt); free(pcnt); free(used); free(p_used); free(p_buf);
        return -2;
    }
    for (int32_t i = 0; i < n; i++) (*(cnt + *(src + i)))++;
    for (int32_t i = 1; i < n; i++) (*(pcnt + (((uint32_t)*(src + i - 1) << 8) | (uint32_t)*(src + i))))++;

    int n_act = 0;
    for (int r = 0; r < 256; r++) {
        int best_b = -1; uint32_t best_c = 0;
        for (int b = 0; b < 256; b++) {
            if (!*(used + b) && *(cnt + b) > best_c) { best_c = *(cnt + b); best_b = b; }
        }
        if (best_b < 0) break;
        *(used + best_b) = 1u;
        *(b2r + best_b) = (uint8_t)n_act;
        *(r2b + n_act)  = (uint8_t)best_b;
        n_act++;
    }
    int n_pairs = 0;
    for (int k = 0; k < 512; k++) {
        int best_code = -1; uint32_t best_pc = 0;
        for (int code = 0; code < 65536; code++) {
            if (!*(p_used + code) && *(pcnt + code) > best_pc) {
                int bp = code >> 8;
                if (*(cnt + bp) >= 8u && (*(pcnt + code) * 100u / *(cnt + bp)) >= 35u) {
                    best_pc = *(pcnt + code); best_code = code;
                }
            }
        }
        if (best_code < 0) break;
        *(p_used + best_code) = 1u;
        *(coupled_map + best_code) = 1u;
        uint8_t bp = (uint8_t)(best_code >> 8), bn = (uint8_t)(best_code & 0xFF);
        uint32_t boost = (best_pc * 120u) / *(cnt + bp);
        uint8_t bst = (uint8_t)(boost < 8u ? 8u : (boost > 120u ? 120u : boost));
        *(p_buf + n_pairs * 3) = bp; *(p_buf + n_pairs * 3 + 1) = bn; *(p_buf + n_pairs * 3 + 2) = bst;
        n_pairs++;

        uint8_t rn = *(b2r + bn);
        uint32_t partial = 1u;
        for (int shift = 7; shift >= 0; shift--) {
            int bit = (rn >> shift) & 1;
            uint32_t ix = (((uint32_t)bp << 8) | partial) << 1;
            uint32_t v = (uint32_t)*(c1_tbl + ix + bit) + (uint32_t)bst;
            *(c1_tbl + ix + bit) = (uint8_t)(v > 200u ? 200u : v);
            if (*(c1_tbl + ix + (1 - bit)) == 0u) *(c1_tbl + ix + (1 - bit)) = 1u;
            partial = (partial << 1) | (uint32_t)bit;
        }
    }

    *(out_hdr + 0) = (uint8_t)(n_act & 0xFF); *(out_hdr + 1) = (uint8_t)((n_act >> 8) & 0xFF);
    *(out_hdr + 2) = (uint8_t)(n_pairs & 0xFF); *(out_hdr + 3) = (uint8_t)((n_pairs >> 8) & 0xFF);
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
} G8ArenaV63;

static void arena_free(G8ArenaV63 *a) {
    free(a->c0); free(a->c1); free(a->c2); free(a->c3); free(a->c4); free(a->c6);
    free(a->cs); free(a->cskip); free(a->cw); free(a->cwp); free(a->pyr);
    free(a->ind1_st); free(a->ind2_st); free(a->ind4_st); free(a->ind_cnt); free(a->coupled_map);
    free(a->m_ring); free(a->lzp_tbl); free(a->apm1); free(a->apm2); free(a->w);
}

static int arena_alloc(G8ArenaV63 *a, uint8_t table_scale) {
    uint32_t scale = (uint32_t)table_scale;
    uint32_t c2_sz  = (1u << 18) * scale; a->c2_m  = c2_sz - 1u;
    uint32_t c3_sz  = (1u << 19) * scale; a->c3_m  = c3_sz - 1u;
    uint32_t c4_sz  = (1u << 20) * scale; a->c4_m  = c4_sz - 1u;
    uint32_t c6_sz  = (1u << 20) * scale; a->c6_m  = c6_sz - 1u;
    uint32_t csk_sz = (1u << 19) * scale; a->csk_m = csk_sz - 1u;
    uint32_t cw_sz  = (1u << 19) * scale; a->cw_m  = cw_sz - 1u;
    uint32_t mt_sz  = (1u << 18) * scale; a->mt_m  = mt_sz - 1u;
    uint32_t lzp_sz = (1u << 21);         a->lzp_m = lzp_sz - 1u;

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
    a->w = malloc(REGIMES * NUM_EXP * sizeof(int32_t));
    if (!a->c0 || !a->c1 || !a->c2 || !a->c3 || !a->c4 || !a->c6 || !a->cs || !a->cskip ||
        !a->cw || !a->cwp || !a->pyr || !a->ind1_st || !a->ind2_st || !a->ind4_st || !a->ind_cnt ||
        !a->coupled_map || !a->m_ring || !a->lzp_tbl || !a->apm1 || !a->apm2 || !a->w) return 0;

    memset(a->m_ring, -1, mt_sz * 4u * sizeof(int32_t));
    memset(a->lzp_tbl, -1, lzp_sz * 4u * sizeof(int32_t));
    for (uint32_t c = 0; c < 65536u; c++)
        for (uint32_t q = 0; q < 33u; q++) *(a->apm1 + c * 33u + q) = (uint16_t)clamp_i((int)(q * 128u), 1, 4095);
    for (uint32_t c = 0; c < 262144u; c++)
        for (uint32_t q = 0; q < 33u; q++) *(a->apm2 + c * 33u + q) = (uint16_t)clamp_i((int)(q * 128u), 1, 4095);
    int32_t w_base = 56;
    for (int r = 0; r < REGIMES; r++) {
        int32_t *wr = a->w + r * NUM_EXP;
        for (int k = 0; k < NUM_EXP; k++) *(wr + k) = w_base;
        *(wr + E_PYR) = 82; *(wr + E_M1) = 86; *(wr + E_M3) = 102;
    }
    return 1;
}
EULNO_EXPORT int32_t eulno_g8_v51_encode(
    const uint8_t *src, int32_t n, uint8_t stride, uint8_t table_scale,
    uint8_t *dst, int32_t dst_cap, uint32_t *out_final_state
) {
    if (!src || !dst || !out_final_state || !is_valid_params(n, stride, table_scale) || dst_cap < 2048) return -1;
    if (!init_tables()) return -2;
    G8ArenaV63 a = {0};
    uint8_t *bits = malloc((size_t)n * 8u);
    uint16_t *p1s = malloc((size_t)n * 8u * sizeof(uint16_t));
    uint8_t *b2r = calloc(256, 1), *r2b = calloc(256, 1);
    int32_t *lk = malloc(NUM_EXP * sizeof(int32_t));
    if (!bits || !p1s || !b2r || !r2b || !lk || !arena_alloc(&a, table_scale)) {
        free(bits); free(p1s); free(b2r); free(r2b); free(lk); arena_free(&a); return -2;
    }

    int32_t hdr_len = build_tetra_header(src, n, b2r, r2b, a.c1, a.coupled_map, dst);
    if (hdr_len < 0) {
        free(bits); free(p1s); free(b2r); free(r2b); free(lk); arena_free(&a); return hdr_len;
    }
    int n_act = (int)*(dst + 0) | ((int)*(dst + 1) << 8);
    uint32_t word_hash = 0, prev_word_hash = 0, word_len = 0, num_len = 0, word_first = 0;
    int32_t surprise_ema = 1400, act_p1 = -1, act_p2 = -1, act_l1 = 0, act_l2 = 0, lzp_p = -1, lzp_l = 0;

    for (int32_t idx = 0; idx < n; idx++) {
        uint8_t byte_val = *(src + idx), rank_val = *(b2r + byte_val);
        uint8_t b1 = (idx >= 1) ? *(src + idx - 1) : 0, b2 = (idx >= 2) ? *(src + idx - 2) : 0;
        uint8_t b3 = (idx >= 3) ? *(src + idx - 3) : 0, b4 = (idx >= 4) ? *(src + idx - 4) : 0;
        uint8_t b5 = (idx >= 5) ? *(src + idx - 5) : 0, b6 = (idx >= 6) ? *(src + idx - 6) : 0;
        uint8_t b7 = (idx >= 7) ? *(src + idx - 7) : 0, b8 = (idx >= 8) ? *(src + idx - 8) : 0;
        uint8_t bs = (idx >= (int32_t)stride) ? *(src + idx - stride) : 0;
        int max_depth = (surprise_ema < 950) ? 512 : ((surprise_ema < 1650) ? 256 : 64);
        int apm_shift = (surprise_ema < 950) ? 4   : ((surprise_ema < 1650) ? 5   : 6);
        uint8_t cnt_cap = (surprise_ema > 1450) ? 160u : 254u;

        if (act_p1 >= 0) { if (*(src + act_p1) == b1 && act_l1 < max_depth) { act_p1++; act_l1++; } else { act_p1 = -1; act_l1 = 0; } }
        if (act_p2 >= 0) { if (*(src + act_p2) == b1 && act_l2 < max_depth) { act_p2++; act_l2++; } else { act_p2 = -1; act_l2 = 0; } }
        if (lzp_p >= 0)  { if (*(src + lzp_p) == b1 && lzp_l < 8192) { lzp_p++; lzp_l++; } else { lzp_p = -1; lzp_l = 0; } }

        if (idx >= 8) {
            uint64_t sig8 = ((uint64_t)b8 << 56) | ((uint64_t)b7 << 48) | ((uint64_t)b6 << 40) | ((uint64_t)b5 << 32) |
                            ((uint64_t)b4 << 24) | ((uint64_t)b3 << 16) | ((uint64_t)b2 << 8)  | (uint64_t)b1;
            uint32_t lbase = ((uint32_t)((sig8 * 11400714819323198485ULL) >> 43) & a.lzp_m) << 2;
            for (int slot_i = 0; slot_i < 4; slot_i++) {
                int32_t lcand = *(a.lzp_tbl + lbase + (uint32_t)slot_i);
                if (lzp_p < 0 && lcand >= 8 && lcand < idx &&
                    *(src + lcand - 1) == b1 && *(src + lcand - 2) == b2 && *(src + lcand - 3) == b3 && *(src + lcand - 4) == b4) {
                    lzp_p = lcand; lzp_l = 8;
                }
            }
            *(a.lzp_tbl + lbase + 3u) = *(a.lzp_tbl + lbase + 2u);
            *(a.lzp_tbl + lbase + 2u) = *(a.lzp_tbl + lbase + 1u);
            *(a.lzp_tbl + lbase + 1u) = *(a.lzp_tbl + lbase);
            *(a.lzp_tbl + lbase) = idx;
        }
        int32_t m1_ref = act_p1, m2_ref = act_p2, m3_ref = lzp_p;
        int m1_len = act_l1, m2_len = act_l2, m3_len = lzp_l;
        if (idx >= 6) {
            uint32_t mh = (((uint32_t)b4 * 97531u) ^ ((uint32_t)b3 * 1315423911u) ^
                           ((uint32_t)b2 * 2654435761u) ^ ((uint32_t)b1 * 2246822519u)) & a.mt_m;
            uint32_t rbase = mh << 2;
            int worst_slot = 0, worst_len = 1 << 20;
            for (uint32_t s = 0; s < 4u; s++) {
                int32_t cand = *(a.m_ring + rbase + s);
                int clen = probe_match(cand, idx, src, b1, b2, max_depth);
                if (clen < worst_len) { worst_len = clen; worst_slot = (int)s; }
                if (clen > m1_len) { m2_len = m1_len; m2_ref = m1_ref; m1_len = clen; m1_ref = cand; }
                else if (clen > m2_len && cand != m1_ref) { m2_len = clen; m2_ref = cand; }
            }
            *(a.m_ring + rbase + (uint32_t)worst_slot) = idx;
        }
        act_p1 = m1_ref; act_l1 = m1_len; act_p2 = m2_ref; act_l2 = m2_len;

        int r1 = (idx >= 1) ? (int)*(b2r + b1) : 0, r2 = (idx >= 2) ? (int)*(b2r + b2) : 0, r3 = (idx >= 3) ? (int)*(b2r + b3) : 0;
        int d1_now = r1 - r2, d1_prev = r2 - r3, d2_raw = d1_now - d1_prev;
        uint32_t d2_cat = (d2_raw <= -8) ? 0u : ((d2_raw >= 8) ? 1u : ((abs(d1_now) <= 2 && abs(d1_prev) <= 2) ? 2u : 3u));
        uint32_t dr = (uint32_t)(clamp_i(d1_now, -7, 7) + 7);
        uint32_t band_a = (uint32_t)clamp_i(r1 >> 2, 0, 15);
        uint32_t coup_b = (uint32_t)*(a.coupled_map + (((uint32_t)b2 << 8) | (uint32_t)b1));
        uint32_t apex_base = (band_a << 12) | (dr << 8) | (d2_cat << 6) | (coup_b << 5);

        uint32_t h2 = (((uint32_t)b2 * 1315423911u) ^ ((uint32_t)b1 * 2654435761u)) & a.c2_m;
        uint32_t h3 = (((uint32_t)b3 * 97531u) ^ h2) & a.c3_m;
        uint32_t h4 = (((uint32_t)b4 * 19349663u) ^ h3) & a.c4_m;
        uint32_t h6 = (((uint32_t)b6 * 83492791u) ^ ((uint32_t)b5 * 73856093u) ^ h4) & a.c6_m;
        uint32_t hsk = (((uint32_t)b5 * 19349663u) ^ ((uint32_t)b3 * 1315423911u) ^ ((uint32_t)b1 * 2654435761u)) & a.csk_m;
        uint32_t wh_base = (num_len > 0) ? ((num_len * 2654435761u) ^ ((uint32_t)b1 * 97531u)) : ((word_hash >> 13) ^ (word_first * 19349663u));
        uint32_t wp_base = (((prev_word_hash * 2654435761u) ^ word_hash) ^ (word_len * 97531u) ^ (word_first * 1315423911u)) >> 13;
        int skip_ctx_learn = (m3_len >= 12);

        uint32_t reg_id = (((uint32_t)b1 >> 4) << 2) | ((uint32_t)(*(CHAR_TYPE_LUT + b1) & 1u) << 1) | ((m1_len > 0 || m3_len > 0) ? 1u : 0u);
        int32_t *w = a.w + (reg_id & (REGIMES - 1)) * NUM_EXP;
        uint32_t partial = 1u;
        size_t base_bit = (size_t)idx * 8u;
        for (int shift = 7; shift >= 0; shift--) {
            int bit = (rank_val >> shift) & 1;
            int min_r = (int)(partial & ((1u << (7 - shift)) - 1u)) << (shift + 1);
            if (min_r + (1 << shift) >= n_act) {
                *(bits + base_bit + (size_t)(7 - shift)) = (uint8_t)bit;
                *(p1s + base_bit + (size_t)(7 - shift)) = 0u;
                partial = (partial << 1) | (uint32_t)bit; continue;
            }
            uint32_t i0 = partial, i1 = ((uint32_t)b1 << 8) | partial;
            uint32_t i2 = (h2 ^ partial) & a.c2_m, i3 = (h3 ^ partial) & a.c3_m, i4 = (h4 ^ partial) & a.c4_m;
            uint32_t i6 = (h6 ^ partial) & a.c6_m, isk = (hsk ^ partial) & a.csk_m;
            uint32_t is_idx = ((uint32_t)bs << 8) | partial, iw = (wh_base ^ partial) & a.cw_m, iwp = (wp_base ^ partial) & a.cw_m;
            uint32_t ipyr = (apex_base ^ partial) & 65535u;
            uint8_t  ih1 = *(a.ind1_st + i1), ih2 = *(a.ind2_st + i2), ih4 = *(a.ind4_st + i4);
            *(lk + E_C0)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.c0 + (i0 << 1)) << 8) | *(a.c0 + (i0 << 1) + 1))));
            *(lk + E_C1)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.c1 + (i1 << 1)) << 8) | *(a.c1 + (i1 << 1) + 1))));
            *(lk + E_C2)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.c2 + (i2 << 1)) << 8) | *(a.c2 + (i2 << 1) + 1))));
            *(lk + E_C3)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.c3 + (i3 << 1)) << 8) | *(a.c3 + (i3 << 1) + 1))));
            *(lk + E_C4)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.c4 + (i4 << 1)) << 8) | *(a.c4 + (i4 << 1) + 1))));
            *(lk + E_C6)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.c6 + (i6 << 1)) << 8) | *(a.c6 + (i6 << 1) + 1))));
            *(lk + E_CS)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.cs + (is_idx << 1)) << 8) | *(a.cs + (is_idx << 1) + 1))));
            *(lk + E_SKIP) = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.cskip + (isk << 1)) << 8) | *(a.cskip + (isk << 1) + 1))));
            *(lk + E_CW)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.cw + (iw << 1)) << 8) | *(a.cw + (iw << 1) + 1))));
            *(lk + E_CWP)  = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.cwp + (iwp << 1)) << 8) | *(a.cwp + (iwp << 1) + 1))));
            *(lk + E_IND1) = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.ind_cnt + ((uint32_t)ih1 << 1)) << 8) | *(a.ind_cnt + ((uint32_t)ih1 << 1) + 1))));
            *(lk + E_IND2) = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.ind_cnt + ((uint32_t)ih2 << 1)) << 8) | *(a.ind_cnt + ((uint32_t)ih2 << 1) + 1))));
            *(lk + E_IND4) = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.ind_cnt + ((uint32_t)ih4 << 1)) << 8) | *(a.ind_cnt + ((uint32_t)ih4 << 1) + 1))));
            *(lk + E_PYR)  = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.pyr + (ipyr << 1)) << 8) | *(a.pyr + (ipyr << 1) + 1))));

            uint32_t cur_prefix = partial & ((1u << (7 - shift)) - 1u);
            *(lk + E_M1) = 0; *(lk + E_M2) = 0; *(lk + E_M3) = 0;
            if (m1_ref >= 0) { uint8_t rr = *(b2r + *(src + m1_ref)); if (((uint32_t)rr >> (shift + 1)) == cur_prefix) { int32_t c = clamp_i(300 + m1_len * 75, 0, 2040); *(lk + E_M1) = ((rr >> shift) & 1) ? c : -c; } else m1_ref = -1; }
            if (m2_ref >= 0) { uint8_t br = *(b2r + *(src + m2_ref)); if (((uint32_t)br >> (shift + 1)) == cur_prefix) { int32_t c = clamp_i(240 + m2_len * 65, 0, 1900); *(lk + E_M2) = ((br >> shift) & 1) ? c : -c; } else m2_ref = -1; }
            if (m3_ref >= 0) { uint8_t lr = *(b2r + *(src + m3_ref)); if (((uint32_t)lr >> (shift + 1)) == cur_prefix) { int32_t c = clamp_i(520 + m3_len * 95, 0, 2047); *(lk + E_M3) = ((lr >> shift) & 1) ? c : -c; } else { m3_ref = -1; lzp_p = -1; lzp_l = 0; } }

            int64_t acc = 0;
            for (int k = 0; k < NUM_EXP; k++) acc += (int64_t)*(w + k) * (int64_t)*(lk + k);
            int32_t p_raw = *(SQUASH_LUT + clamp_i((int)(acc >> 8) + 2048, 0, 4095));

            uint32_t apm1_b = i1 * 33u + ((uint32_t)p_raw >> 7);
            int32_t rem1 = p_raw & 127, p1_a = *(a.apm1 + apm1_b), p1_b = *(a.apm1 + apm1_b + 1);
            int32_t p_apm1 = (p1_a * (128 - rem1) + p1_b * rem1) >> 7;
            uint32_t ctx2_apm = (((h2 & 0x3FFu) ^ ((word_hash >> 16) & 0x3FFu)) << 8) | partial;
            uint32_t apm2_b = ctx2_apm * 33u + ((uint32_t)p_apm1 >> 7);
            int32_t rem2 = p_apm1 & 127, p2_a = *(a.apm2 + apm2_b), p2_b = *(a.apm2 + apm2_b + 1);
            int32_t p_apm2 = (p2_a * (128 - rem2) + p2_b * rem2) >> 7;
            int32_t l_mix = ((int32_t)*(STRETCH_LUT + p_raw) + (int32_t)*(STRETCH_LUT + p_apm1) + 2 * (int32_t)*(STRETCH_LUT + p_apm2)) >> 2;
            int32_t p_final = *(SQUASH_LUT + clamp_i(l_mix + 2048, 0, 4095));

            *(bits + base_bit + (size_t)(7 - shift)) = (uint8_t)bit; *(p1s + base_bit + (size_t)(7 - shift)) = (uint16_t)p_final;
            int32_t target = bit ? 4095 : 1, err = target - p_raw;
            surprise_ema += (abs(err) - surprise_ema) >> 5;
            if (!skip_ctx_learn) {
                bump_counter_cap(a.c0, i0, bit, cnt_cap); bump_counter_cap(a.c1, i1, bit, cnt_cap);
                bump_counter_cap(a.c2, i2, bit, cnt_cap); bump_counter_cap(a.c3, i3, bit, cnt_cap);
                bump_counter_cap(a.c4, i4, bit, cnt_cap); bump_counter_cap(a.c6, i6, bit, cnt_cap);
                bump_counter_cap(a.cs, is_idx, bit, cnt_cap); bump_counter_cap(a.cskip, isk, bit, cnt_cap);
                bump_counter_cap(a.cw, iw, bit, cnt_cap); bump_counter_cap(a.cwp, iwp, bit, cnt_cap);
                bump_counter_cap(a.pyr, ipyr, bit, cnt_cap);
                bump_counter_cap(a.ind_cnt, ih1, bit, cnt_cap); bump_counter_cap(a.ind_cnt, ih2, bit, cnt_cap);
                bump_counter_cap(a.ind_cnt, ih4, bit, cnt_cap);
            }
            *(a.ind1_st + i1) = (uint8_t)((ih1 << 1) | (uint8_t)bit);
            *(a.ind2_st + i2) = (uint8_t)((ih2 << 1) | (uint8_t)bit);
            *(a.ind4_st + i4) = (uint8_t)((ih4 << 1) | (uint8_t)bit);
            *(a.apm1 + apm1_b) = (uint16_t)clamp_i(p1_a + ((target - p1_a) >> apm_shift), 1, 4095);
            *(a.apm1 + apm1_b + 1) = (uint16_t)clamp_i(p1_b + ((target - p1_b) >> apm_shift), 1, 4095);
            *(a.apm2 + apm2_b) = (uint16_t)clamp_i(p2_a + ((target - p2_a) >> (apm_shift + 1)), 1, 4095);
            *(a.apm2 + apm2_b + 1) = (uint16_t)clamp_i(p2_b + ((target - p2_b) >> (apm_shift + 1)), 1, 4095);
            for (int k = 0; k < NUM_EXP; k++) if (*(lk + k) != 0) *(w + k) = clamp_i(*(w + k) + ((err * *(lk + k)) >> 17), -4096, 4096);
            partial = (partial << 1) | (uint32_t)bit;
        }
        uint8_t ct = *(CHAR_TYPE_LUT + byte_val);
        if (ct == 2u) { num_len++; if (word_hash != 0u) { prev_word_hash = word_hash; word_hash = 0u; word_len = 0u; word_first = 0u; } }
        else if (ct == 1u) { if (word_len == 0u) word_first = (uint32_t)byte_val; word_hash = ((word_hash * 16777619u) ^ (uint32_t)byte_val) & 0xFFFFFFFFu; word_len++; num_len = 0u; }
        else { if (word_hash != 0u) prev_word_hash = word_hash; word_hash = 0u; word_len = 0u; num_len = 0u; word_first = 0u; }
    }

    uint32_t state = RANS_B_L; int32_t out_pos = hdr_len;
    for (int64_t i = (int64_t)n * 8 - 1; i >= 0; i--) {
        uint16_t p1 = *(p1s + i); if (p1 == 0u) continue;
        uint8_t bit = *(bits + i);
        uint32_t f = bit ? (uint32_t)p1 : ((uint32_t)RANS_B_M - (uint32_t)p1);
        uint32_t c = bit ? ((uint32_t)RANS_B_M - (uint32_t)p1) : 0u;
        uint32_t x_max = ((RANS_B_L >> RANS_B_BITS) << 16) * f;
        while (state >= x_max) {

            if (out_pos + 2 > dst_cap) { free(bits); free(p1s); free(b2r); free(r2b); free(lk); arena_free(&a); return -3; }
            *(dst + out_pos++) = (uint8_t)(state & 0xFFu); *(dst + out_pos++) = (uint8_t)((state >> 8) & 0xFFu);
            state >>= 16;
        }
        state = ((state / f) << RANS_B_BITS) + (state % f) + c;
    }
    *out_final_state = state; free(bits); free(p1s); free(b2r); free(r2b); free(lk); arena_free(&a);
    return out_pos;
}
EULNO_EXPORT int32_t eulno_g8_v51_decode(
    const uint8_t *src, int32_t src_len, uint8_t stride, uint8_t table_scale,
    uint32_t init_state, uint8_t *dst, int32_t expected_n
) {
    if (!src || src_len < 4 || !dst || !is_valid_params(expected_n, stride, table_scale)) return -1;
    if (!init_tables()) return -2;
    G8ArenaV63 a = {0};
    uint8_t *b2r = calloc(256, 1), *r2b = calloc(256, 1);
    int32_t *lk = malloc(NUM_EXP * sizeof(int32_t));
    if (!b2r || !r2b || !lk || !arena_alloc(&a, table_scale)) {
        free(b2r); free(r2b); free(lk); arena_free(&a); return -2;
    }

    int n_act = (int)*(src + 0) | ((int)*(src + 1) << 8);
    int n_pairs = (int)*(src + 2) | ((int)*(src + 3) << 8);
    int32_t hdr_len = 4 + n_act + n_pairs * 3;
    if (n_act <= 0 || n_act > 256 || n_pairs < 0 || n_pairs > 512 || src_len < hdr_len) {
        free(b2r); free(r2b); free(lk); arena_free(&a); return -1;
    }
    for (int r = 0; r < n_act; r++) {
        uint8_t b = *(src + 4 + r);
        *(r2b + r) = b; *(b2r + b) = (uint8_t)r;
    }
    const uint8_t *p_ptr = src + 4 + n_act;
    for (int k = 0; k < n_pairs; k++) {
        uint8_t bp = *(p_ptr + k * 3), bn = *(p_ptr + k * 3 + 1), bst = *(p_ptr + k * 3 + 2);
        *(a.coupled_map + (((uint32_t)bp << 8) | (uint32_t)bn)) = 1u;
        uint8_t rn = *(b2r + bn);
        uint32_t partial = 1u;
        for (int shift = 7; shift >= 0; shift--) {
            int bit = (rn >> shift) & 1;
            uint32_t ix = (((uint32_t)bp << 8) | partial) << 1;
            uint32_t v = (uint32_t)*(a.c1 + ix + bit) + (uint32_t)bst;
            *(a.c1 + ix + bit) = (uint8_t)(v > 200u ? 200u : v);
            if (*(a.c1 + ix + (1 - bit)) == 0u) *(a.c1 + ix + (1 - bit)) = 1u;
            partial = (partial << 1) | (uint32_t)bit;
        }
    }

    uint32_t word_hash = 0, prev_word_hash = 0, word_len = 0, num_len = 0, word_first = 0, state = init_state;
    int32_t surprise_ema = 1400, pos = src_len, act_p1 = -1, act_p2 = -1, act_l1 = 0, act_l2 = 0, lzp_p = -1, lzp_l = 0;
    const uint32_t mask = RANS_B_M - 1u;
    for (int32_t idx = 0; idx < expected_n; idx++) {
        uint8_t b1 = (idx >= 1) ? *(dst + idx - 1) : 0, b2 = (idx >= 2) ? *(dst + idx - 2) : 0;
        uint8_t b3 = (idx >= 3) ? *(dst + idx - 3) : 0, b4 = (idx >= 4) ? *(dst + idx - 4) : 0;
        uint8_t b5 = (idx >= 5) ? *(dst + idx - 5) : 0, b6 = (idx >= 6) ? *(dst + idx - 6) : 0;
        uint8_t b7 = (idx >= 7) ? *(dst + idx - 7) : 0, b8 = (idx >= 8) ? *(dst + idx - 8) : 0;
        uint8_t bs = (idx >= (int32_t)stride) ? *(dst + idx - stride) : 0;
        int max_depth = (surprise_ema < 950) ? 512 : ((surprise_ema < 1650) ? 256 : 64);
        int apm_shift = (surprise_ema < 950) ? 4   : ((surprise_ema < 1650) ? 5   : 6);
        uint8_t cnt_cap = (surprise_ema > 1450) ? 160u : 254u;

        if (act_p1 >= 0) { if (*(dst + act_p1) == b1 && act_l1 < max_depth) { act_p1++; act_l1++; } else { act_p1 = -1; act_l1 = 0; } }
        if (act_p2 >= 0) { if (*(dst + act_p2) == b1 && act_l2 < max_depth) { act_p2++; act_l2++; } else { act_p2 = -1; act_l2 = 0; } }
        if (lzp_p >= 0)  { if (*(dst + lzp_p) == b1 && lzp_l < 8192) { lzp_p++; lzp_l++; } else { lzp_p = -1; lzp_l = 0; } }

        if (idx >= 8) {
            uint64_t sig8 = ((uint64_t)b8 << 56) | ((uint64_t)b7 << 48) | ((uint64_t)b6 << 40) | ((uint64_t)b5 << 32) |
                            ((uint64_t)b4 << 24) | ((uint64_t)b3 << 16) | ((uint64_t)b2 << 8)  | (uint64_t)b1;
            uint32_t lbase = ((uint32_t)((sig8 * 11400714819323198485ULL) >> 43) & a.lzp_m) << 2;
            for (int slot_i = 0; slot_i < 4; slot_i++) {
                int32_t lcand = *(a.lzp_tbl + lbase + (uint32_t)slot_i);
                if (lzp_p < 0 && lcand >= 8 && lcand < idx &&
                    *(dst + lcand - 1) == b1 && *(dst + lcand - 2) == b2 && *(dst + lcand - 3) == b3 && *(dst + lcand - 4) == b4) {
                    lzp_p = lcand; lzp_l = 8;
                }
            }
            *(a.lzp_tbl + lbase + 3u) = *(a.lzp_tbl + lbase + 2u);
            *(a.lzp_tbl + lbase + 2u) = *(a.lzp_tbl + lbase + 1u);
            *(a.lzp_tbl + lbase + 1u) = *(a.lzp_tbl + lbase);
            *(a.lzp_tbl + lbase) = idx;
        }
        int32_t m1_ref = act_p1, m2_ref = act_p2, m3_ref = lzp_p;
        int m1_len = act_l1, m2_len = act_l2, m3_len = lzp_l;
        if (idx >= 6) {
            uint32_t mh = (((uint32_t)b4 * 97531u) ^ ((uint32_t)b3 * 1315423911u) ^
                           ((uint32_t)b2 * 2654435761u) ^ ((uint32_t)b1 * 2246822519u)) & a.mt_m;
            uint32_t rbase = mh << 2;
            int worst_slot = 0, worst_len = 1 << 20;
            for (uint32_t s = 0; s < 4u; s++) {
                int32_t cand = *(a.m_ring + rbase + s);
                int clen = probe_match(cand, idx, dst, b1, b2, max_depth);
                if (clen < worst_len) { worst_len = clen; worst_slot = (int)s; }
                if (clen > m1_len) { m2_len = m1_len; m2_ref = m1_ref; m1_len = clen; m1_ref = cand; }
                else if (clen > m2_len && cand != m1_ref) { m2_len = clen; m2_ref = cand; }
            }
            *(a.m_ring + rbase + (uint32_t)worst_slot) = idx;
        }
        act_p1 = m1_ref; act_l1 = m1_len; act_p2 = m2_ref; act_l2 = m2_len;
        int r1 = (idx >= 1) ? (int)*(b2r + b1) : 0, r2 = (idx >= 2) ? (int)*(b2r + b2) : 0, r3 = (idx >= 3) ? (int)*(b2r + b3) : 0;
        int d1_now = r1 - r2, d1_prev = r2 - r3, d2_raw = d1_now - d1_prev;
        uint32_t d2_cat = (d2_raw <= -8) ? 0u : ((d2_raw >= 8) ? 1u : ((abs(d1_now) <= 2 && abs(d1_prev) <= 2) ? 2u : 3u));
        uint32_t dr = (uint32_t)(clamp_i(d1_now, -7, 7) + 7);
        uint32_t band_a = (uint32_t)clamp_i(r1 >> 2, 0, 15);
        uint32_t coup_b = (uint32_t)*(a.coupled_map + (((uint32_t)b2 << 8) | (uint32_t)b1));
        uint32_t apex_base = (band_a << 12) | (dr << 8) | (d2_cat << 6) | (coup_b << 5);

        uint32_t h2 = (((uint32_t)b2 * 1315423911u) ^ ((uint32_t)b1 * 2654435761u)) & a.c2_m;
        uint32_t h3 = (((uint32_t)b3 * 97531u) ^ h2) & a.c3_m;
        uint32_t h4 = (((uint32_t)b4 * 19349663u) ^ h3) & a.c4_m;
        uint32_t h6 = (((uint32_t)b6 * 83492791u) ^ ((uint32_t)b5 * 73856093u) ^ h4) & a.c6_m;
        uint32_t hsk = (((uint32_t)b5 * 19349663u) ^ ((uint32_t)b3 * 1315423911u) ^ ((uint32_t)b1 * 2654435761u)) & a.csk_m;
        uint32_t wh_base = (num_len > 0) ? ((num_len * 2654435761u) ^ ((uint32_t)b1 * 97531u)) : ((word_hash >> 13) ^ (word_first * 19349663u));
        uint32_t wp_base = (((prev_word_hash * 2654435761u) ^ word_hash) ^ (word_len * 97531u) ^ (word_first * 1315423911u)) >> 13;
        int skip_ctx_learn = (m3_len >= 12);

        uint32_t reg_id = (((uint32_t)b1 >> 4) << 2) | ((uint32_t)(*(CHAR_TYPE_LUT + b1) & 1u) << 1) | ((m1_len > 0 || m3_len > 0) ? 1u : 0u);
        int32_t *w = a.w + (reg_id & (REGIMES - 1)) * NUM_EXP;
        uint32_t partial = 1u, rec_rank = 0u;

        for (int shift = 7; shift >= 0; shift--) {
            int min_r = (int)(partial & ((1u << (7 - shift)) - 1u)) << (shift + 1);
            if (min_r + (1 << shift) >= n_act) { partial = (partial << 1); rec_rank = (rec_rank << 1); continue; }
            uint32_t i0 = partial, i1 = ((uint32_t)b1 << 8) | partial;
            uint32_t i2 = (h2 ^ partial) & a.c2_m, i3 = (h3 ^ partial) & a.c3_m, i4 = (h4 ^ partial) & a.c4_m;
            uint32_t i6 = (h6 ^ partial) & a.c6_m, isk = (hsk ^ partial) & a.csk_m;
            uint32_t is_idx = ((uint32_t)bs << 8) | partial, iw = (wh_base ^ partial) & a.cw_m, iwp = (wp_base ^ partial) & a.cw_m;
            uint32_t ipyr = (apex_base ^ partial) & 65535u;
            uint8_t  ih1 = *(a.ind1_st + i1), ih2 = *(a.ind2_st + i2), ih4 = *(a.ind4_st + i4);

            *(lk + E_C0)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.c0 + (i0 << 1)) << 8) | *(a.c0 + (i0 << 1) + 1))));
            *(lk + E_C1)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.c1 + (i1 << 1)) << 8) | *(a.c1 + (i1 << 1) + 1))));
            *(lk + E_C2)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.c2 + (i2 << 1)) << 8) | *(a.c2 + (i2 << 1) + 1))));
            *(lk + E_C3)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.c3 + (i3 << 1)) << 8) | *(a.c3 + (i3 << 1) + 1))));
            *(lk + E_C4)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.c4 + (i4 << 1)) << 8) | *(a.c4 + (i4 << 1) + 1))));
            *(lk + E_C6)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.c6 + (i6 << 1)) << 8) | *(a.c6 + (i6 << 1) + 1))));
            *(lk + E_CS)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.cs + (is_idx << 1)) << 8) | *(a.cs + (is_idx << 1) + 1))));
            *(lk + E_SKIP) = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.cskip + (isk << 1)) << 8) | *(a.cskip + (isk << 1) + 1))));
            *(lk + E_CW)   = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.cw + (iw << 1)) << 8) | *(a.cw + (iw << 1) + 1))));
            *(lk + E_CWP)  = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.cwp + (iwp << 1)) << 8) | *(a.cwp + (iwp << 1) + 1))));
            *(lk + E_IND1) = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.ind_cnt + ((uint32_t)ih1 << 1)) << 8) | *(a.ind_cnt + ((uint32_t)ih1 << 1) + 1))));
            *(lk + E_IND2) = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.ind_cnt + ((uint32_t)ih2 << 1)) << 8) | *(a.ind_cnt + ((uint32_t)ih2 << 1) + 1))));
            *(lk + E_IND4) = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.ind_cnt + ((uint32_t)ih4 << 1)) << 8) | *(a.ind_cnt + ((uint32_t)ih4 << 1) + 1))));
            *(lk + E_PYR)  = *(STRETCH_LUT + *(LAPLACE_LUT + (((uint32_t)*(a.pyr + (ipyr << 1)) << 8) | *(a.pyr + (ipyr << 1) + 1))));
            uint32_t cur_prefix = partial & ((1u << (7 - shift)) - 1u);
            *(lk + E_M1) = 0; *(lk + E_M2) = 0; *(lk + E_M3) = 0;
            if (m1_ref >= 0) { uint8_t rr = *(b2r + *(dst + m1_ref)); if (((uint32_t)rr >> (shift + 1)) == cur_prefix) { int32_t c = clamp_i(300 + m1_len * 75, 0, 2040); *(lk + E_M1) = ((rr >> shift) & 1) ? c : -c; } else m1_ref = -1; }
            if (m2_ref >= 0) { uint8_t br = *(b2r + *(dst + m2_ref)); if (((uint32_t)br >> (shift + 1)) == cur_prefix) { int32_t c = clamp_i(240 + m2_len * 65, 0, 1900); *(lk + E_M2) = ((br >> shift) & 1) ? c : -c; } else m2_ref = -1; }
            if (m3_ref >= 0) { uint8_t lr = *(b2r + *(dst + m3_ref)); if (((uint32_t)lr >> (shift + 1)) == cur_prefix) { int32_t c = clamp_i(520 + m3_len * 95, 0, 2047); *(lk + E_M3) = ((lr >> shift) & 1) ? c : -c; } else { m3_ref = -1; lzp_p = -1; lzp_l = 0; } }

            int64_t acc = 0;
            for (int k = 0; k < NUM_EXP; k++) acc += (int64_t)*(w + k) * (int64_t)*(lk + k);
            int32_t p_raw = *(SQUASH_LUT + clamp_i((int)(acc >> 8) + 2048, 0, 4095));

            uint32_t apm1_b = i1 * 33u + ((uint32_t)p_raw >> 7);
            int32_t rem1 = p_raw & 127, p1_a = *(a.apm1 + apm1_b), p1_b = *(a.apm1 + apm1_b + 1);
            int32_t p_apm1 = (p1_a * (128 - rem1) + p1_b * rem1) >> 7;
            uint32_t ctx2_apm = (((h2 & 0x3FFu) ^ ((word_hash >> 16) & 0x3FFu)) << 8) | partial;
            uint32_t apm2_b = ctx2_apm * 33u + ((uint32_t)p_apm1 >> 7);
            int32_t rem2 = p_apm1 & 127, p2_a = *(a.apm2 + apm2_b), p2_b = *(a.apm2 + apm2_b + 1);
            int32_t p_apm2 = (p2_a * (128 - rem2) + p2_b * rem2) >> 7;
            int32_t l_mix = ((int32_t)*(STRETCH_LUT + p_raw) + (int32_t)*(STRETCH_LUT + p_apm1) + 2 * (int32_t)*(STRETCH_LUT + p_apm2)) >> 2;
            uint32_t p1 = (uint32_t)*(SQUASH_LUT + clamp_i(l_mix + 2048, 0, 4095));
            uint32_t p0 = RANS_B_M - p1, slot = state & mask;
            int bit;
            if (slot < p0) { bit = 0; state = p0 * (state >> RANS_B_BITS) + slot; }
            else           { bit = 1; state = p1 * (state >> RANS_B_BITS) + (slot - p0); }
            while (state < RANS_B_L && pos > hdr_len) {
                if (pos < hdr_len + 2) { free(b2r); free(r2b); free(lk); arena_free(&a); return -3; }
                pos -= 2; state = (state << 16) | (uint32_t)*(src + pos) | ((uint32_t)*(src + pos + 1) << 8);
            }

            int32_t target = bit ? 4095 : 1, err = target - p_raw;
            surprise_ema += (abs(err) - surprise_ema) >> 5;
            if (!skip_ctx_learn) {
                bump_counter_cap(a.c0, i0, bit, cnt_cap); bump_counter_cap(a.c1, i1, bit, cnt_cap);
                bump_counter_cap(a.c2, i2, bit, cnt_cap); bump_counter_cap(a.c3, i3, bit, cnt_cap);
                bump_counter_cap(a.c4, i4, bit, cnt_cap); bump_counter_cap(a.c6, i6, bit, cnt_cap);
                bump_counter_cap(a.cs, is_idx, bit, cnt_cap); bump_counter_cap(a.cskip, isk, bit, cnt_cap);
                bump_counter_cap(a.cw, iw, bit, cnt_cap); bump_counter_cap(a.cwp, iwp, bit, cnt_cap);
                bump_counter_cap(a.pyr, ipyr, bit, cnt_cap);
                bump_counter_cap(a.ind_cnt, ih1, bit, cnt_cap); bump_counter_cap(a.ind_cnt, ih2, bit, cnt_cap);
                bump_counter_cap(a.ind_cnt, ih4, bit, cnt_cap);
            }
            *(a.ind1_st + i1) = (uint8_t)((ih1 << 1) | (uint8_t)bit);
            *(a.ind2_st + i2) = (uint8_t)((ih2 << 1) | (uint8_t)bit);
            *(a.ind4_st + i4) = (uint8_t)((ih4 << 1) | (uint8_t)bit);
            *(a.apm1 + apm1_b) = (uint16_t)clamp_i(p1_a + ((target - p1_a) >> apm_shift), 1, 4095);
            *(a.apm1 + apm1_b + 1) = (uint16_t)clamp_i(p1_b + ((target - p1_b) >> apm_shift), 1, 4095);
            *(a.apm2 + apm2_b) = (uint16_t)clamp_i(p2_a + ((target - p2_a) >> (apm_shift + 1)), 1, 4095);
            *(a.apm2 + apm2_b + 1) = (uint16_t)clamp_i(p2_b + ((target - p2_b) >> (apm_shift + 1)), 1, 4095);
            for (int k = 0; k < NUM_EXP; k++) if (*(lk + k) != 0) *(w + k) = clamp_i(*(w + k) + ((err * *(lk + k)) >> 17), -4096, 4096);
            partial = (partial << 1) | (uint32_t)bit; rec_rank = (rec_rank << 1) | (uint32_t)bit;
        }
        uint8_t rb_final = *(r2b + rec_rank); *(dst + idx) = rb_final;
        uint8_t ct = *(CHAR_TYPE_LUT + rb_final);
        if (ct == 2u) { num_len++; if (word_hash != 0u) { prev_word_hash = word_hash; word_hash = 0u; word_len = 0u; word_first = 0u; } }
        else if (ct == 1u) { if (word_len == 0u) word_first = (uint32_t)rb_final; word_hash = ((word_hash * 16777619u) ^ (uint32_t)rb_final) & 0xFFFFFFFFu; word_len++; num_len = 0u; }
        else { if (word_hash != 0u) prev_word_hash = word_hash; word_hash = 0u; word_len = 0u; num_len = 0u; word_first = 0u; }
    }
    free(b2r); free(r2b); free(lk); arena_free(&a);
    return (state == RANS_B_L && pos == hdr_len) ? 0 : -4;
}
