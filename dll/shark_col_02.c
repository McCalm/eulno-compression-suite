/* ==============================================================================
 * FILE:         dll/shark_col_02.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * CODENAME:     EULNO
 * PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
 * MODULE:       COL_02 — Multi-Scale Pyramid-LZ & 64-MiB Solid Dictionary Collector
 * VERSION:      v2.1.0-beta
 * DATE:         2026-12-23 04:08
 *
 * DESCRIPTION:  Canonical implementation of COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01
 *               (see REF_INDEX.md § 16). Performs lossless multi-scale dictionary
 *               and stride-aware literal compression over binary executables, mixed
 *               archives, and cross-chunk solid dictionaries (up to 64 MiB prefix).
 *
 *               Mathematical & Algorithmic Model:
 *               Combines a 4-tier match hierarchy (static world dictionary, 64-slot
 *               LFU VIP anchor cache, 8-entry repeat-distance queue, 8-way long-range
 *               anchor table, 64-KiB near hash chain, and 4-way 64-bit LTM index)
 *               with a 12-state Markov FSM and a 32-bit carry-propagating binary
 *               range coder (12-bit probability grid M = 4096, 0 float, § 1).
 *               Complexity: O(N) bounded-probe search with 16-slot reusable arena pool.
 * ============================================================================== */

#include "shark_worker_internal.h"

#define COL02_ANCHOR_MULT  2654435761u
#define COL02_ANCHOR_BITS  21u
#define COL02_ANCHOR_SIZE  (1u << COL02_ANCHOR_BITS)
#define COL02_ANCHOR_WAYS  8u
#define COL02_LTM_BITS     21u
#define COL02_LTM_SIZE     (1u << COL02_LTM_BITS)
#define COL02_LTM_WAYS     4u
#define COL02_MAX_DIST     536870912
#define COL02_MIN_MATCH    3
#define COL02_MAX_MATCH    16777216
#define COL02_VIP_SLOTS    64u
#define COL02_RC_TOP       (1u << 24)
#define COL02_RC_CTX_MASK  0xFFFFu
#define COL02_LIT_CTX_BITS 16u
#define COL02_LIT_CTX_SIZE (1u << COL02_LIT_CTX_BITS)
#define COL02_NEAR_WIN     65536
#define COL02_NEAR_MASK    (COL02_NEAR_WIN - 1)
#define COL02_NEAR_BITS    16u
#define COL02_NEAR_SIZE    (1u << COL02_NEAR_BITS)
#define COL02_NEAR_STEPS   48u
#define COL02_POOL_SLOTS   16

static inline void col02_dist_to_slot(uint32_t dist_m1, uint8_t *slot, uint32_t *extra, uint8_t *ebits) {
    if (dist_m1 < 4u) { *slot = (uint8_t)(8u + dist_m1); *extra = 0u; *ebits = 0u; return; }
    uint32_t msb = 31u - (uint32_t)__builtin_clz(dist_m1);
    uint32_t sub = (dist_m1 >> (msb - 1u)) & 1u;
    uint8_t nb = (uint8_t)(msb - 1u);
    *slot = (uint8_t)(8u + (msb << 1) + sub); *ebits = nb; *extra = dist_m1 & ((1u << nb) - 1u);
}

static inline uint32_t col02_slot_to_dist(uint8_t slot, uint32_t extra, uint8_t *ebits) {
    if (slot < 12u) { *ebits = 0u; return (uint32_t)(slot - 8u); }
    uint32_t s = (uint32_t)(slot - 8u), msb = s >> 1, sub = s & 1u;
    uint8_t nb = (uint8_t)(msb - 1u); *ebits = nb;
    return ((2u | sub) << nb) | extra;
}

static inline uint8_t col02_slot_ebits(uint8_t slot) {
    return (slot < 12u) ? 0u : (uint8_t)(((uint32_t)(slot - 8u) >> 1) - 1u);
}

static inline uint32_t col02_next_state(uint32_t st, int kind) {
    if (kind == 0) return (st < 4u) ? 0u : ((st < 7u) ? (st - 3u) : (st - 6u));
    if (kind == 1) return (st < 4u) ? 4u : ((st < 7u) ? 5u : 6u);
    if (kind == 2) return (st < 4u) ? 7u : ((st < 7u) ? 8u : 9u);
    return (st < 7u) ? 10u : 11u;
}

static uint64_t col02_coincidence(const uint8_t *buf, int32_t n) {
    uint64_t cnt[256] = {0};
    for (int32_t i = 0; i < n; i++) cnt[buf[i]]++;
    uint64_t sum = 0;
    for (int s = 0; s < 256; s++) sum += cnt[s] * cnt[s];
    return sum;
}

static void col02_select_stride(const uint8_t *src, int32_t n, uint8_t *out_mode, uint16_t *out_stride) {
    static const uint16_t strides[] = {1, 2, 3, 4, 6, 8, 9, 12, 16, 18, 24, 32, 48, 64, 128, 256, 512, 1024, 4096};
    int32_t plen = (n < 65536) ? n : 65536;
    const uint8_t *p = src + ((n - plen) / 2);
    uint8_t *tmp = (uint8_t *)malloc((size_t)plen);
    *out_mode = 0u; *out_stride = 0u;
    if (!tmp) return;
    uint64_t best = col02_coincidence(p, plen);
    for (size_t k = 0; k < sizeof(strides) / sizeof(strides[0]); k++) {
        int32_t st = (int32_t)strides[k];
        if (st >= plen / 2) break;
        int32_t m = plen - st;
        for (int32_t i = 0; i < m; i++) tmp[i] = (uint8_t)(p[i + st] ^ p[i]);
        uint64_t sc_x = col02_coincidence(tmp, m);
        if (sc_x > best) { best = sc_x; *out_mode = 1u; *out_stride = (uint16_t)st; }
        for (int32_t i = 0; i < m; i++) tmp[i] = (uint8_t)(p[i + st] - p[i]);
        uint64_t sc_s = col02_coincidence(tmp, m);
        if (sc_s > best) { best = sc_s; *out_mode = 2u; *out_stride = (uint16_t)st; }
    }
    free(tmp);
}

typedef struct {
    int32_t pos;
    uint16_t score;
    uint16_t state_tag;
} col02_anchor_t;

static inline uint32_t col02_hash64_block(const uint8_t *p) {
    uint64_t a = 0u;
    memcpy(&a, p, 8u);
    uint64_t mix = a * 14029467366897019727ULL;
    return (uint32_t)(mix >> (64u - COL02_LTM_BITS));
}

static inline void col02_vip_insert_lfu(col02_anchor_t *slots, uint32_t count, int32_t pos, uint32_t init_score, uint16_t st_tag) {
    uint32_t min_idx = 0u;
    uint32_t min_sc = slots[0].score;
    uint16_t sc16 = (init_score > 65535u) ? 65535u : (uint16_t)init_score;
    for (uint32_t w = 0u; w < count; w++) {
        if (slots[w].pos < 0) { slots[w].pos = pos; slots[w].score = sc16; slots[w].state_tag = st_tag; return; }
        if (slots[w].score < min_sc) { min_sc = slots[w].score; min_idx = w; }
    }
    if (sc16 >= min_sc) {
        slots[min_idx].pos = pos;
        slots[min_idx].score = sc16;
        slots[min_idx].state_tag = st_tag;
    } else {
        slots[min_idx].score = (uint16_t)(min_sc >> 1);
    }
}

static inline int32_t col02_dist_bit_cost(int32_t dist) {
    uint32_t dm1 = (uint32_t)(dist - 1);
    if (dm1 < 4u) return 12;
    uint32_t msb = 31u - (uint32_t)__builtin_clz(dm1);
    return 12 + (int32_t)(msb - 1u);
}

static inline int32_t col02_extend_match64(const uint8_t *p1, const uint8_t *p2, int32_t ml, int32_t max_l) {
    while (ml + 8 <= max_l) {
        uint64_t a = 0u, b = 0u;
        memcpy(&a, p1 + ml, 8u);
        memcpy(&b, p2 + ml, 8u);
        uint64_t diff = a ^ b;
        if (diff != 0u) return ml + (int32_t)((uint32_t)__builtin_ctzll(diff) >> 3);
        ml += 8;
    }
    while (ml < max_l && p1[ml] == p2[ml]) ml++;
    return ml;
}

static inline void col02_pyramid_vip_search(
    const uint8_t *src, int32_t n, int32_t pos, int32_t min_back_pos, int update_tables, col02_anchor_t *anchors,
    int32_t *ltm_table, int32_t *near_head, int32_t *near_prev, const int32_t *rep,
    const int32_t *vip_pos, int32_t lit_cost_q3, uint32_t cur_state,
    int32_t *out_len, int32_t *out_dist, int32_t *out_vip_id, int32_t *out_gain, int32_t *out_back
) {
    (void)min_back_pos;
    uint32_t v4 = shark_rd_le32(src + pos);
    uint32_t v3 = v4 & 0x00FFFFFFu;
    int32_t max_l = n - pos;
    if (max_l > COL02_MAX_MATCH) max_l = COL02_MAX_MATCH;
    int32_t best_len = 0, best_dist = 0, best_vip = -1, best_gain = 0, best_back = 0;
    int32_t avg_b = (lit_cost_q3 + 4) >> 3;
    if (avg_b < 4) avg_b = 4;

    if (max_l >= 4) {
        int32_t wlim = (max_l < 8) ? max_l : 8;
        for (uint32_t wi = 0u; wi < SHARK_WDICT_COUNT; wi++) {
            const uint8_t *wp = SHARK_WORLD_DICT[wi];
            if (shark_rd_le32(wp) == v4) {
                int32_t ml = 4;
                while (ml < wlim && wp[ml] == src[pos + ml]) ml++;
                int32_t gain = ((ml * lit_cost_q3) >> 3) - 10;
                if (gain > best_gain) { best_gain = gain; best_len = ml; best_dist = 0; best_vip = 512 + (int32_t)wi; if (ml == wlim) break; }
            }
        }
    }
    for (int v = 0; v < (int)COL02_VIP_SLOTS; v++) {
        int32_t vp = vip_pos[v];
        if (vp >= 0 && vp < pos && shark_rd_le32(src + vp) == v4) {
            if (best_len >= 4 && best_len < max_l && src[vp + best_len] != src[pos + best_len]) continue;
            int32_t ml = col02_extend_match64(src + vp, src + pos, 4, max_l);
            int32_t gain = ((ml * lit_cost_q3) >> 3) - 10;
            if (gain > best_gain) { best_gain = gain; best_len = ml; best_dist = pos - vp; best_vip = v; if (ml >= 256 || ml == max_l) break; }
        }
    }
    for (int r = 0; r < 8 && best_len < max_l && best_len < 256; r++) {
        int32_t d = rep[r];
        if (d >= 1 && d <= pos && (shark_rd_le32(src + pos - d) & 0x00FFFFFFu) == v3) {
            int32_t ml = col02_extend_match64(src + pos - d, src + pos, 3, max_l);
            int32_t gain = ((ml * lit_cost_q3) >> 3) - (11 + r);
            if (gain > best_gain) { best_gain = gain; best_len = ml; best_dist = d; best_vip = (int)COL02_VIP_SLOTS + r; }
        }
    }
    uint32_t h = (v4 * COL02_ANCHOR_MULT) >> (32u - COL02_ANCHOR_BITS);
    col02_anchor_t *slot = anchors ? (anchors + ((size_t)h * COL02_ANCHOR_WAYS)) : NULL;
    if (slot) SHARK_PREFETCH(slot);
    int hit_w = -1;
    if (slot && best_len < max_l && best_len < 64) {
        for (uint32_t w = 0u; w < COL02_ANCHOR_WAYS; w++) {
            int32_t cand = slot[w].pos, dist = pos - cand;
            if (cand >= 0 && dist >= 1 && dist <= COL02_MAX_DIST && shark_rd_le32(src + cand) == v4) {
                int32_t dcost = col02_dist_bit_cost(dist);
                int32_t min_worth = (dcost / avg_b) + 1;
                if (min_worth < 4) min_worth = 4;
                if (min_worth > max_l) continue;
                if (best_len >= min_worth && best_len < max_l && src[cand + best_len] != src[pos + best_len]) continue;
                int32_t ml = col02_extend_match64(src + cand, src + pos, 4, max_l);
                int32_t gain = ((ml * lit_cost_q3) >> 3) - dcost;
                if (ml >= min_worth && gain > best_gain) {
                    best_gain = gain; best_len = ml; best_dist = dist; best_vip = -1; hit_w = (int)w;
                    if (ml >= 64 || ml == max_l) break;
                }
            }
        }
    }

    uint32_t nh = (v4 * COL02_ANCHOR_MULT) >> (32u - COL02_NEAR_BITS);
    int32_t ncand = near_head[nh];
    if (update_tables) { near_prev[pos & COL02_NEAR_MASK] = ncand; near_head[nh] = pos; }
    uint32_t nsteps = 0u;
    while (ncand >= 0 && nsteps < COL02_NEAR_STEPS && best_len < max_l && best_len < 64) {
        int32_t dist = pos - ncand;
        if (dist <= 0 || dist >= COL02_NEAR_WIN) break;
        int32_t next_ncand = near_prev[ncand & COL02_NEAR_MASK];
        if (next_ncand >= 0) SHARK_PREFETCH(src + next_ncand);
        int32_t dcost = col02_dist_bit_cost(dist);
        int32_t min_near = (dcost / avg_b) + 1;
        if (min_near < 4) min_near = 4;
        if (min_near <= max_l && shark_rd_le32(src + ncand) == v4) {
            if (best_len < min_near || best_len >= max_l || src[ncand + best_len] == src[pos + best_len]) {
                int32_t ml = col02_extend_match64(src + ncand, src + pos, 4, max_l);
                int32_t gain = ((ml * lit_cost_q3) >> 3) - dcost;
                if (ml >= min_near && gain > best_gain) {
                    best_gain = gain; best_len = ml; best_dist = dist; best_vip = -1; hit_w = -1;
                    if (ml >= 64) break;
                }
            }
        }
        ncand = next_ncand; nsteps++;
    }
    if (ltm_table && max_l >= 16 && best_len < 64 && ((pos & 1) == 0 || (pos & 3) == 1)) {
        uint32_t lh = col02_hash64_block(src + pos);
        int32_t *lslot = ltm_table + ((size_t)lh * COL02_LTM_WAYS);
        SHARK_PREFETCH(lslot);
        for (uint32_t lw = 0u; lw < COL02_LTM_WAYS; lw++) {
            int32_t lcand = lslot[lw];
            if (lcand >= 0 && (pos - lcand) >= 65536 && (pos - lcand) <= COL02_MAX_DIST && shark_rd_le32(src + lcand) == v4) {
                if (best_len >= 8 && best_len < max_l && src[lcand + best_len] != src[pos + best_len]) continue;
                int32_t tot_ml = col02_extend_match64(src + lcand, src + pos, 4, max_l);
                int32_t g = ((tot_ml * lit_cost_q3) >> 3) - col02_dist_bit_cost(pos - lcand);
                if (tot_ml >= 8 && g > best_gain) {
                    best_gain = g; best_len = tot_ml; best_dist = pos - lcand; best_vip = -2; hit_w = -1; best_back = 0;
                    if (tot_ml >= 256) break;
                }
            }
        }
        if (update_tables && ((pos & 3) == 0 || (pos & 3) == 1)) {
            for (uint32_t lw = COL02_LTM_WAYS - 1u; lw > 0u; lw--) lslot[lw] = lslot[lw - 1u];
            lslot[0] = pos;
        }
    }
    if (update_tables && slot) {
        if (hit_w >= 0) {
            uint32_t ns = (uint32_t)slot[hit_w].score + (uint32_t)best_len;
            slot[hit_w].score = (ns > 65535u) ? 65535u : (uint16_t)ns;
        }
        uint16_t tag16 = (uint16_t)((cur_state & 15u) | ((best_len > 255 ? 255 : best_len) << 8));
        slot[3] = slot[2]; slot[2] = slot[1]; slot[1] = slot[0];
        slot[0].pos = pos; slot[0].score = 4u; slot[0].state_tag = tag16;
        if (best_len >= 5 || (slot[4].pos >= 0 && (pos - slot[4].pos) >= 2048))
            col02_vip_insert_lfu(slot + 4, 4u, pos, (uint32_t)(best_len >= 5 ? best_len : 5), tag16);
        if (best_len >= 6 || slot[4].pos < 0 || (pos - slot[4].pos) >= 16384)
            col02_vip_insert_lfu(slot + 4, 4u, pos, (uint32_t)(best_len >= 6 ? best_len * 2 : 6), tag16);
    }
    *out_len = best_len; *out_dist = best_dist; *out_vip_id = best_vip; *out_gain = best_gain; *out_back = best_back;
}

static inline uint32_t col02_spatial_ctx16(const uint8_t *buf, int32_t pos, uint32_t after_match, uint8_t mismatch_b) {
    uint32_t p1 = (pos >= 1) ? (uint32_t)buf[pos - 1] : 0u;
    uint32_t hi = after_match ? (uint32_t)mismatch_b : ((pos >= 2) ? (uint32_t)buf[pos - 2] : 0u);
    return ((uint32_t)(pos & 3) << 14) | ((hi >> 2) << 8) | p1;
}

static inline uint32_t col02_stride_ctx16(const uint8_t *buf, int32_t pos, int32_t stride) {
    int32_t st = (stride >= 2) ? stride : 4;
    uint32_t up1 = (pos >= st) ? (uint32_t)buf[pos - st] : 0u;
    uint32_t up2 = (pos >= st * 2) ? (uint32_t)buf[pos - st * 2] : 0u;
    return ((uint32_t)(pos & 3) << 12) | ((up2 >> 4) << 8) | up1;
}

typedef struct {
    uint16_t flag_probs[48];
    uint16_t kind_probs[12][4];
    uint16_t rep_probs[12][8];
    uint16_t wdict_probs[256];
    uint16_t vip_probs[COL02_VIP_SLOTS];
    uint16_t len_choice[2];
    uint16_t len_choice2[2];
    uint16_t len_low[16][8];
    uint16_t len_mid[16][8];
    uint16_t len_high[256];
    uint16_t dslot_probs[16][64];
    uint16_t align_probs[16];
    uint16_t lit_probs[COL02_LIT_CTX_SIZE][256];
    uint16_t lit_stride_probs[16384][256];
    uint16_t lit_diff_probs[4096][256];
} col02_bitmodel_t;

static void col02_bitmodel_init(col02_bitmodel_t *bm) {
    uint16_t *p = (uint16_t *)bm;
    size_t cnt = sizeof(col02_bitmodel_t) / sizeof(uint16_t);
    for (size_t i = 0; i < cnt; i++) p[i] = 2048u;
}

typedef struct {
    uint8_t *dst;
    int32_t cap;
    int32_t out_pos;
    uint64_t low;
    uint32_t range;
    uint32_t cache;
    uint32_t ff_cnt;
    int started;
} col02_brc_enc_t;

static void col02_brc_enc_init(col02_brc_enc_t *rc, uint8_t *dst, int32_t cap) {
    rc->dst = dst; rc->cap = cap; rc->out_pos = 0;
    rc->low = 0u; rc->range = 0xFFFFFFFFu; rc->cache = 0u; rc->ff_cnt = 0u; rc->started = 0;
}

static inline int col02_brc_bit(col02_brc_enc_t *rc, uint16_t *prob, uint32_t bit, uint32_t shift) {
    uint32_t p = *prob;
    uint32_t bound = (rc->range >> 12) * p;
    if (bit == 0u) {
        rc->range = bound;
        if (shift > 0u) *prob = (uint16_t)(p + ((4096u - p) >> shift));
    } else {
        rc->low += bound;
        rc->range -= bound;
        if (shift > 0u) *prob = (uint16_t)(p - (p >> shift));
    }
    while (rc->range < COL02_RC_TOP) {
        if ((rc->low >> 32) != 0u || (uint32_t)rc->low < 0xFF000000u) {
            if (rc->out_pos + (int32_t)rc->ff_cnt + 2 > rc->cap) return -1;
            uint8_t carry = (uint8_t)(rc->low >> 32);
            if (rc->started) rc->dst[rc->out_pos++] = (uint8_t)(rc->cache + carry); else rc->started = 1;
            while (rc->ff_cnt > 0u) { rc->dst[rc->out_pos++] = (uint8_t)(0xFFu + carry); rc->ff_cnt--; }
            rc->cache = (uint8_t)((uint32_t)rc->low >> 24);
        } else rc->ff_cnt++;
        rc->low = ((uint32_t)rc->low) << 8;
        rc->range <<= 8;
    }
    return 0;
}

static inline int col02_brc_tree(col02_brc_enc_t *rc, uint16_t *tree, int bits, uint32_t sym, uint32_t shift) {
    uint32_t node = 1u;
    for (int b = bits - 1; b >= 0; b--) {
        uint32_t bit = (sym >> b) & 1u;
        if (col02_brc_bit(rc, tree + node, bit, shift) != 0) return -1;
        node = (node << 1) | bit;
    }
    return 0;
}

static inline int col02_brc_mix_tree_enc(col02_brc_enc_t *rc, uint16_t *t1, uint16_t *t2, uint8_t sym) {
    uint32_t node = 1u;
    for (int b = 7; b >= 0; b--) {
        uint32_t bit = ((uint32_t)sym >> b) & 1u;
        uint32_t p1 = t1[node], p2 = t2[node];
        uint32_t pmix = (p1 * 5u + p2 * 3u + 4u) >> 3;
        if (pmix < 1u) pmix = 1u; else if (pmix > 4095u) pmix = 4095u;
        uint16_t tmp_p = (uint16_t)pmix;
        if (col02_brc_bit(rc, &tmp_p, bit, 0u) != 0) return -1;
        if (bit == 0u) { t1[node] = (uint16_t)(p1 + ((4096u - p1) >> 4)); t2[node] = (uint16_t)(p2 + ((4096u - p2) >> 4)); }
        else           { t1[node] = (uint16_t)(p1 - (p1 >> 4));           t2[node] = (uint16_t)(p2 - (p2 >> 4)); }
        node = (node << 1) | bit;
    }
    return 0;
}

static int32_t col02_brc_finish(col02_brc_enc_t *rc) {
    for (int k = 0; k < 5; k++) {
        if ((rc->low >> 32) != 0u || (uint32_t)rc->low < 0xFF000000u) {
            if (rc->out_pos + (int32_t)rc->ff_cnt + 2 > rc->cap) return -1;
            uint8_t carry = (uint8_t)(rc->low >> 32);
            if (rc->started) rc->dst[rc->out_pos++] = (uint8_t)(rc->cache + carry); else rc->started = 1;
            while (rc->ff_cnt > 0u) { rc->dst[rc->out_pos++] = (uint8_t)(0xFFu + carry); rc->ff_cnt--; }
            rc->cache = (uint8_t)((uint32_t)rc->low >> 24);
        } else rc->ff_cnt++;
        rc->low = ((uint32_t)rc->low) << 8;
    }
    return rc->out_pos;
}

static int col02_brc_encode_len(col02_brc_enc_t *rc, col02_bitmodel_t *bm, uint32_t l_ctx, int32_t mlen) {
    uint32_t l = (uint32_t)(mlen - COL02_MIN_MATCH);
    if (l < 8u) {
        if (col02_brc_bit(rc, bm->len_choice + (l_ctx >> 3), 0u, 4u) != 0) return -1;
        return col02_brc_tree(rc, bm->len_low[l_ctx], 3, l, 4u);
    }
    if (col02_brc_bit(rc, bm->len_choice + (l_ctx >> 3), 1u, 4u) != 0) return -1;
    if (l < 16u) {
        if (col02_brc_bit(rc, bm->len_choice2 + (l_ctx >> 3), 0u, 4u) != 0) return -1;
        return col02_brc_tree(rc, bm->len_mid[l_ctx], 3, l - 8u, 4u);
    }
    if (col02_brc_bit(rc, bm->len_choice2 + (l_ctx >> 3), 1u, 4u) != 0) return -1;
    uint32_t rem = l - 16u;
    if (rem < 255u) return col02_brc_tree(rc, bm->len_high, 8, rem, 4u);
    if (col02_brc_tree(rc, bm->len_high, 8, 255u, 4u) != 0) return -1;
    uint32_t big = rem - 255u;
    if (big < 65535u) {
        for (int b = 15; b >= 0; b--) { uint16_t fx = 2048u; if (col02_brc_bit(rc, &fx, (big >> b) & 1u, 0u) != 0) return -1; }
        return 0;
    }
    for (int b = 15; b >= 0; b--) { uint16_t fx = 2048u; if (col02_brc_bit(rc, &fx, 1u, 0u) != 0) return -1; }
    uint32_t huge = big - 65535u;
    for (int b = 23; b >= 0; b--) { uint16_t fx = 2048u; if (col02_brc_bit(rc, &fx, (huge >> b) & 1u, 0u) != 0) return -1; }
    return 0;
}

typedef struct {
    const uint8_t *src;
    int32_t slen;
    int32_t in_pos;
    uint32_t range;
    uint32_t code;
    int32_t eof_reads;
} col02_brc_dec_t;

static void col02_brc_dec_init(col02_brc_dec_t *rc, const uint8_t *src, int32_t slen) {
    rc->src = src; rc->slen = slen; rc->in_pos = 0; rc->range = 0xFFFFFFFFu; rc->code = 0u; rc->eof_reads = 0;
    for (int k = 0; k < 4; k++) {
        uint8_t b = (rc->in_pos < slen) ? src[rc->in_pos++] : 0u;
        rc->code = (rc->code << 8) | b;
    }
}

static inline uint32_t col02_brc_dec_bit(col02_brc_dec_t *rc, uint16_t *prob, uint32_t shift) {
    uint32_t p = *prob, bound = (rc->range >> 12) * p, bit;
    if (rc->code < bound) { rc->range = bound; if (shift > 0u) *prob = (uint16_t)(p + ((4096u - p) >> shift)); bit = 0u; }
    else { rc->code -= bound; rc->range -= bound; if (shift > 0u) *prob = (uint16_t)(p - (p >> shift)); bit = 1u; }
    while (rc->range < COL02_RC_TOP) {
        rc->range <<= 8;
        if (rc->in_pos < rc->slen) {
            rc->code = (rc->code << 8) | rc->src[rc->in_pos++];
        } else {
            rc->eof_reads++;
            rc->code <<= 8;
        }
    }
    return bit;
}

static inline uint32_t col02_brc_dec_tree(col02_brc_dec_t *rc, uint16_t *tree, int bits, uint32_t shift) {
    uint32_t node = 1u;
    for (int b = 0; b < bits; b++) node = (node << 1) | col02_brc_dec_bit(rc, tree + node, shift);
    return node - (1u << bits);
}

static inline uint8_t col02_brc_mix_tree_dec(col02_brc_dec_t *rc, uint16_t *t1, uint16_t *t2) {
    uint32_t node = 1u;
    for (int b = 7; b >= 0; b--) {
        uint32_t p1 = t1[node], p2 = t2[node];
        uint32_t pmix = (p1 * 5u + p2 * 3u + 4u) >> 3;
        if (pmix < 1u) pmix = 1u; else if (pmix > 4095u) pmix = 4095u;
        uint16_t tmp_p = (uint16_t)pmix;
        uint32_t bit = col02_brc_dec_bit(rc, &tmp_p, 0u);
        if (bit == 0u) { t1[node] = (uint16_t)(p1 + ((4096u - p1) >> 4)); t2[node] = (uint16_t)(p2 + ((4096u - p2) >> 4)); }
        else           { t1[node] = (uint16_t)(p1 - (p1 >> 4));           t2[node] = (uint16_t)(p2 - (p2 >> 4)); }
        node = (node << 1) | bit;
    }
    return (uint8_t)(node & 0xFFu);
}

static int32_t col02_brc_decode_len(col02_brc_dec_t *rc, col02_bitmodel_t *bm, uint32_t l_ctx) {
    if (col02_brc_dec_bit(rc, bm->len_choice + (l_ctx >> 3), 4u) == 0u)
        return (int32_t)col02_brc_dec_tree(rc, bm->len_low[l_ctx], 3, 4u) + COL02_MIN_MATCH;
    if (col02_brc_dec_bit(rc, bm->len_choice2 + (l_ctx >> 3), 4u) == 0u)
        return (int32_t)col02_brc_dec_tree(rc, bm->len_mid[l_ctx], 3, 4u) + 8 + COL02_MIN_MATCH;
    uint32_t hi = col02_brc_dec_tree(rc, bm->len_high, 8, 4u);
    if (hi < 255u) return (int32_t)hi + 16 + COL02_MIN_MATCH;
    uint32_t big = 0u;
    for (int b = 15; b >= 0; b--) { uint16_t fx = 2048u; big = (big << 1) | col02_brc_dec_bit(rc, &fx, 0u); }
    if (big < 65535u) return (int32_t)(big + 255u + 16u) + COL02_MIN_MATCH;
    uint32_t huge = 0u;
    for (int b = 23; b >= 0; b--) { uint16_t fx = 2048u; huge = (huge << 1) | col02_brc_dec_bit(rc, &fx, 0u); }
    if (huge > (uint32_t)(COL02_MAX_MATCH - 65535 - 255 - 16 - COL02_MIN_MATCH)) return SHARK_ERR_COL02_LEN_OVERFLOW;
    return (int32_t)(huge + 65535u + 255u + 16u) + COL02_MIN_MATCH;
}

typedef struct {
    int in_use;
    col02_bitmodel_t *bm;
    col02_anchor_t *anchors;
    int32_t *ltm_table;
    int32_t *near_head;
    int32_t *near_prev;
    col02_anchor_t *cached_anchors;
    int32_t *cached_ltm;
    uint64_t cached_dict_sig;
    int32_t cached_dict_len;
    uint8_t *dec_comb;
    size_t dec_comb_cap;
    uint64_t dec_dict_sig;
    int32_t dec_dict_len;
} col02_arena_slot_t;

static col02_arena_slot_t g_col02_pool[COL02_POOL_SLOTS];

#ifdef _WIN32
static INIT_ONCE g_col02_lock_once = INIT_ONCE_STATIC_INIT;
static CRITICAL_SECTION g_col02_cs;
static BOOL CALLBACK col02_init_cs_cb(PINIT_ONCE o, PVOID p, PVOID *c) {
    (void)o; (void)p; (void)c; InitializeCriticalSection(&g_col02_cs); return TRUE;
}
static void col02_pool_lock(void) {
    InitOnceExecuteOnce(&g_col02_lock_once, col02_init_cs_cb, NULL, NULL);
    EnterCriticalSection(&g_col02_cs);
}
static void col02_pool_unlock(void) { LeaveCriticalSection(&g_col02_cs); }
static void col02_sleep_brief(void) { Sleep(1); }
#else
static pthread_mutex_t g_col02_mtx = PTHREAD_MUTEX_INITIALIZER;
static void col02_pool_lock(void) { pthread_mutex_lock(&g_col02_mtx); }
static void col02_pool_unlock(void) { pthread_mutex_unlock(&g_col02_mtx); }
static void col02_sleep_brief(void) { struct timespec ts = {0, 1000000L}; nanosleep(&ts, NULL); }
#endif

static uint64_t col02_dict_fingerprint64(const uint8_t *buf, int32_t len) {
    if (!buf || len <= 0) return 0u;
    uint64_t h = 14695981039346656037ULL ^ (uint64_t)len;
    int32_t step = (len > 65536) ? (len >> 10) : 64;
    if (step < 8) step = 8;
    for (int32_t p = 0; p + 8 <= len; p += step) {
        uint64_t v = 0u;
        memcpy(&v, buf + p, 8u);
        h ^= v;
        h *= 1099511628211ULL;
    }
    return h ? h : 1ULL;
}

static col02_arena_slot_t *col02_acquire_slot(int full_enc) {
    size_t anc_elems = (size_t)COL02_ANCHOR_SIZE * COL02_ANCHOR_WAYS;
    size_t ltm_elems = (size_t)COL02_LTM_SIZE * COL02_LTM_WAYS;
    for (;;) {
        col02_pool_lock();
        for (int i = 0; i < COL02_POOL_SLOTS; i++) {
            if (!g_col02_pool[i].in_use) {
                col02_arena_slot_t *sl = &g_col02_pool[i];
                if (!sl->bm) sl->bm = (col02_bitmodel_t *)malloc(sizeof(col02_bitmodel_t));
                if (full_enc) {
                    if (!sl->anchors) sl->anchors = (col02_anchor_t *)malloc(anc_elems * sizeof(col02_anchor_t));
                    if (!sl->ltm_table) sl->ltm_table = (int32_t *)malloc(ltm_elems * sizeof(int32_t));
                    if (!sl->near_head) sl->near_head = (int32_t *)malloc((size_t)COL02_NEAR_SIZE * sizeof(int32_t));
                    if (!sl->near_prev) sl->near_prev = (int32_t *)malloc((size_t)COL02_NEAR_WIN * sizeof(int32_t));
                    if (!sl->cached_anchors) sl->cached_anchors = (col02_anchor_t *)malloc(anc_elems * sizeof(col02_anchor_t));
                    if (!sl->cached_ltm) sl->cached_ltm = (int32_t *)malloc(ltm_elems * sizeof(int32_t));
                }
                int ok = (sl->bm != NULL) && (!full_enc || (sl->anchors && sl->ltm_table && sl->near_head && sl->near_prev));
                if (ok) sl->in_use = 1;
                col02_pool_unlock();
                return ok ? sl : NULL;
            }
        }
        col02_pool_unlock();
        col02_sleep_brief();
    }
}

static void col02_release_slot(col02_arena_slot_t *sl) {
    if (!sl) return;
    col02_pool_lock();
    sl->in_use = 0;
    col02_pool_unlock();
}

static int32_t col02_encode_state12_bit_ex(const uint8_t *src, int32_t start_pos, int32_t n, int32_t pitch, uint8_t *dst, int32_t dst_cap) {
    if (start_pos < 0 || start_pos > n || (n - start_pos) < 32 || n > COL02_MAX_DIST || dst_cap < 4096) return SHARK_ERR_NULL_OR_BOUNDS;
    col02_arena_slot_t *sl = col02_acquire_slot(1);
    if (!sl) return SHARK_ERR_COL02_ARENA_FAIL;
    size_t anc_elems = (size_t)COL02_ANCHOR_SIZE * COL02_ANCHOR_WAYS;
    size_t ltm_elems = (size_t)COL02_LTM_SIZE * COL02_LTM_WAYS;
    col02_bitmodel_t *bm = sl->bm;
    col02_anchor_t *anchors = sl->anchors;
    int32_t *ltm_table = sl->ltm_table;
    int32_t *near_head = sl->near_head;
    int32_t *near_prev = sl->near_prev;

    col02_bitmodel_init(bm);
    memset(near_head, 0xFF, (size_t)COL02_NEAR_SIZE * sizeof(int32_t));
    memset(near_prev, 0xFF, (size_t)COL02_NEAR_WIN * sizeof(int32_t));

    uint64_t d_sig = (start_pos > 0) ? col02_dict_fingerprint64(src, start_pos) : 0u;
    if (start_pos > 0 && sl->cached_anchors && sl->cached_ltm
        && sl->cached_dict_len == start_pos && sl->cached_dict_sig == d_sig) {
        memcpy(anchors, sl->cached_anchors, anc_elems * sizeof(col02_anchor_t));
        memcpy(ltm_table, sl->cached_ltm, ltm_elems * sizeof(int32_t));
    } else {
        for (size_t i = 0; i < anc_elems; i++) { anchors[i].pos = -1; anchors[i].score = 0u; anchors[i].state_tag = 0u; }
        memset(ltm_table, 0xFF, ltm_elems * sizeof(int32_t));
        int32_t dict_step = (start_pos > (32 * 1024 * 1024)) ? 4 : 2;
        for (int32_t wp = 0; wp + 8 <= start_pos; wp += dict_step) {
            uint32_t wv = shark_rd_le32(src + wp);
            uint32_t wh = (wv * COL02_ANCHOR_MULT) >> (32u - COL02_ANCHOR_BITS);
            col02_anchor_t *wslot = anchors + ((size_t)wh * COL02_ANCHOR_WAYS);
            wslot[3] = wslot[2]; wslot[2] = wslot[1]; wslot[1] = wslot[0];
            wslot[0].pos = wp; wslot[0].score = 8u; wslot[0].state_tag = 0u;
            if ((wp & 7) == 0) {
                uint32_t lh = col02_hash64_block(src + wp);
                int32_t *lslot = ltm_table + ((size_t)lh * COL02_LTM_WAYS);
                for (uint32_t lw = COL02_LTM_WAYS - 1u; lw > 0u; lw--) lslot[lw] = lslot[lw - 1u];
                lslot[0] = wp;
                col02_vip_insert_lfu(wslot + 4, 4u, wp, 16u, 0u);
            }
        }
        if (start_pos > 0 && sl->cached_anchors && sl->cached_ltm) {
            memcpy(sl->cached_anchors, anchors, anc_elems * sizeof(col02_anchor_t));
            memcpy(sl->cached_ltm, ltm_table, ltm_elems * sizeof(int32_t));
            sl->cached_dict_len = start_pos;
            sl->cached_dict_sig = d_sig;
        }
    }
    int32_t near_warm_start = (start_pos > COL02_NEAR_WIN) ? (start_pos - COL02_NEAR_WIN) : 0;
    for (int32_t wp = near_warm_start; wp + 4 <= start_pos; wp++) {
        uint32_t wv = shark_rd_le32(src + wp);
        uint32_t nh = (wv * COL02_ANCHOR_MULT) >> (32u - COL02_NEAR_BITS);
        near_prev[wp & COL02_NEAR_MASK] = near_head[nh];
        near_head[nh] = wp;
    }

    col02_brc_enc_t rc;
    col02_brc_enc_init(&rc, dst, dst_cap);
    uint32_t f_state = 0u, after_match = 0u, prev_ml = 0u, prev_ds = 0u;
    uint8_t mismatch_b = 0u;
    int32_t pos = start_pos, limit = n - 4, lit_cost_q3 = 56, enc_err = 0;
    int32_t rep[8] = {1, 2, 4, 8, 12, 16, 32, 64};
    if (pitch >= 16 && pitch < (n - start_pos)) { rep[4] = pitch; rep[5] = pitch * 2; rep[6] = 8; rep[7] = 16; }
    int32_t vip_pos[COL02_VIP_SLOTS];
    uint32_t vip_score[COL02_VIP_SLOTS];
    for (uint32_t v = 0u; v < COL02_VIP_SLOTS; v++) { vip_pos[v] = -1; vip_score[v] = 0u; }
    int32_t next_chk = start_pos + 32768, m_cnt = 0, last_mc = 0, fast_noise = 0;
    while (pos < n) {
        if (pos >= next_chk) { fast_noise = ((m_cnt - last_mc) < 8) ? 1 : 0; last_mc = m_cnt; next_chk = pos + 32768; }
        int32_t bl = 0, bd = 0, bvip = -1, bg = 0, bback = 0;
        if (pos <= limit && (!fast_noise || (pos & 7) == 0)) {
            col02_pyramid_vip_search(src, n, pos, pos, 1, anchors, ltm_table, near_head, near_prev, rep, vip_pos, lit_cost_q3, f_state, &bl, &bd, &bvip, &bg, &bback);
            if (bl >= COL02_MIN_MATCH && bl < 32 && (pos + 1) <= limit) {
                int32_t l1 = 0, d1 = 0, v1 = -1, g1 = 0, bk1 = 0;
                col02_pyramid_vip_search(src, n, pos + 1, pos + 1, 0, anchors, ltm_table, near_head, near_prev, rep, vip_pos, lit_cost_q3, f_state, &l1, &d1, &v1, &g1, &bk1);
                if (g1 > bg + ((lit_cost_q3 + 4) >> 3)) {
                    if (col02_brc_bit(&rc, bm->flag_probs + ((f_state << 2) | ((uint32_t)pos & 3u)), 0u, 4u) != 0) { enc_err = 1; break; }
                    f_state = col02_next_state(f_state, 0);
                    uint8_t was_mm = after_match;
                    uint32_t lc = col02_spatial_ctx16(src, pos, after_match, mismatch_b); after_match = 0u;
                    uint32_t ptop = bm->lit_probs[lc][1];
                    lit_cost_q3 += (((ptop > 3072u || ptop < 1024u) ? 32 : 56) - lit_cost_q3) >> 5;
                    if (was_mm) {
                        uint8_t pb = (pos > 0) ? src[pos - 1] : 0u;
                        uint32_t dc = (((uint32_t)pos & 3u) << 10) | ((uint32_t)pb << 2) | ((uint32_t)mismatch_b >> 6);
                        if (col02_brc_tree(&rc, bm->lit_diff_probs[dc], 8, (uint8_t)(src[pos] ^ mismatch_b), 4u) != 0) { enc_err = 1; break; }
                    } else {
                        uint32_t sc = col02_stride_ctx16(src, pos, pitch);
                        if (col02_brc_mix_tree_enc(&rc, bm->lit_probs[lc], bm->lit_stride_probs[sc], src[pos]) != 0) { enc_err = 1; break; }
                    }
                    pos++; bl = l1; bd = d1; bvip = v1;
                }
            }
        }
        if (bl >= COL02_MIN_MATCH) {
            if (col02_brc_bit(&rc, bm->flag_probs + ((f_state << 2) | ((uint32_t)pos & 3u)), 1u, 4u) != 0) { enc_err = 1; break; }
            uint32_t kind = (bvip >= 512) ? 3u : ((bvip >= (int)COL02_VIP_SLOTS) ? 0u : ((bvip >= 0) ? 2u : 1u));
            if (col02_brc_tree(&rc, bm->kind_probs[f_state], 2, kind, 4u) != 0) { enc_err = 1; break; }
            uint32_t l_ctx = ((kind == 0u) ? 8u : 0u) | (prev_ml & 7u);
            if (col02_brc_encode_len(&rc, bm, l_ctx, bl) != 0) { enc_err = 1; break; }
            prev_ml = (uint32_t)(bl - COL02_MIN_MATCH); after_match = 1u;
            int32_t ms = pos - bd;
            if (bvip >= 512) {
                uint32_t wi = (uint32_t)(bvip - 512);
                mismatch_b = (bl < 8) ? SHARK_WORLD_DICT[wi][bl] : 0u;
                f_state = col02_next_state(f_state, 3);
                if (col02_brc_tree(&rc, bm->wdict_probs, 8, wi, 4u) != 0) { enc_err = 1; break; }
            } else if (bvip >= (int)COL02_VIP_SLOTS) {
                mismatch_b = (ms + bl < pos) ? src[ms + bl] : 0u;
                f_state = col02_next_state(f_state, 2);
                int r_idx = bvip - (int)COL02_VIP_SLOTS;
                if (col02_brc_tree(&rc, bm->rep_probs[f_state], 3, (uint32_t)r_idx, 4u) != 0) { enc_err = 1; break; }
                int32_t dk = rep[r_idx];
                for (int r = r_idx; r > 0; r--) rep[r] = rep[r - 1];
                rep[0] = dk;
            } else if (bvip >= 0) {
                mismatch_b = (ms + bl < pos) ? src[ms + bl] : 0u;
                f_state = col02_next_state(f_state, 3);
                if (col02_brc_tree(&rc, bm->vip_probs, 6, (uint32_t)bvip, 4u) != 0) { enc_err = 1; break; }
                vip_score[bvip] += (uint32_t)bl;
                int32_t sh = ms + bl; if (sh < pos) vip_pos[bvip] = sh;
            } else {
                mismatch_b = (ms + bl < pos) ? src[ms + bl] : 0u;
                f_state = col02_next_state(f_state, 1);
                uint8_t sl_d = 0u, nb = 0u; uint32_t ex = 0u;
                col02_dist_to_slot((uint32_t)(bd - 1), &sl_d, &ex, &nb);
                uint32_t lbkt = (bl == 3) ? 0u : ((bl == 4) ? 1u : ((bl < 12) ? 2u : 3u));
                uint32_t dctx = ((prev_ds & 3u) << 2) | lbkt;
                prev_ds = (uint32_t)sl_d;
                if (col02_brc_tree(&rc, bm->dslot_probs[dctx], 6, sl_d, 4u) != 0) { enc_err = 1; break; }
                if (nb >= 4u) {
                    for (int b = (int)nb - 1; b >= 4; b--) { uint16_t fx = 2048u; if (col02_brc_bit(&rc, &fx, (ex >> b) & 1u, 0u) != 0) { enc_err = 1; break; } }
                    if (enc_err || col02_brc_tree(&rc, bm->align_probs, 4, ex & 15u, 4u) != 0) { enc_err = 1; break; }
                } else if (nb > 0u) {
                    for (int b = (int)nb - 1; b >= 0; b--) { uint16_t fx = 2048u; if (col02_brc_bit(&rc, &fx, (ex >> b) & 1u, 0u) != 0) { enc_err = 1; break; } }
                }
                if (enc_err) break;
                for (int r = 7; r > 0; r--) rep[r] = rep[r - 1];
                rep[0] = bd;
                if (bl >= 5) {
                    uint32_t mv = 0u;
                    for (uint32_t v = 1u; v < COL02_VIP_SLOTS; v++) if (vip_score[v] < vip_score[mv]) mv = v;
                    uint32_t scn = (bl > 32) ? 32u : (uint32_t)bl;
                    if (scn >= vip_score[mv]) { int32_t sh = ms + bl; vip_pos[mv] = (sh < pos) ? sh : ms; vip_score[mv] = scn; }
                    else vip_score[mv] >>= 1;
                }
            }
            m_cnt++;
            int32_t ins_end = pos + ((bl < 16) ? bl : 16);
            for (int32_t p2 = pos + 1; p2 < ins_end && p2 <= limit; p2++) {
                uint32_t v2 = shark_rd_le32(src + p2);
                uint32_t nh2 = (v2 * COL02_ANCHOR_MULT) >> (32u - COL02_NEAR_BITS);
                near_prev[p2 & COL02_NEAR_MASK] = near_head[nh2]; near_head[nh2] = p2;
                uint32_t h2 = (v2 * COL02_ANCHOR_MULT) >> (32u - COL02_ANCHOR_BITS);
                col02_anchor_t *sl2 = anchors + ((size_t)h2 * COL02_ANCHOR_WAYS);
                sl2[3] = sl2[2]; sl2[2] = sl2[1]; sl2[1] = sl2[0]; sl2[0].pos = p2; sl2[0].score = 4u;
                if (((p2 - pos) & 3) == 0 && bl >= 8) col02_vip_insert_lfu(sl2 + 4, 4u, p2, (uint32_t)bl, 0u);
            }
            pos += bl;
        } else {
            if (col02_brc_bit(&rc, bm->flag_probs + ((f_state << 2) | ((uint32_t)pos & 3u)), 0u, 4u) != 0) { enc_err = 1; break; }
            f_state = col02_next_state(f_state, 0);
            uint8_t was_mm = after_match;
            uint32_t lc = col02_spatial_ctx16(src, pos, after_match, mismatch_b); after_match = 0u;
            uint32_t ptop = bm->lit_probs[lc][1];
            lit_cost_q3 += (((ptop > 3072u || ptop < 1024u) ? 32 : 56) - lit_cost_q3) >> 5;
            if (was_mm) {
                uint8_t pb = (pos > 0) ? src[pos - 1] : 0u;
                uint32_t dc = (((uint32_t)pos & 3u) << 10) | ((uint32_t)pb << 2) | ((uint32_t)mismatch_b >> 6);
                if (col02_brc_tree(&rc, bm->lit_diff_probs[dc], 8, (uint8_t)(src[pos] ^ mismatch_b), 4u) != 0) { enc_err = 1; break; }
            } else {
                uint32_t sc = col02_stride_ctx16(src, pos, pitch);
                if (col02_brc_mix_tree_enc(&rc, bm->lit_probs[lc], bm->lit_stride_probs[sc], src[pos]) != 0) { enc_err = 1; break; }
            }
            pos++;
        }
    }
    int32_t res_len = enc_err ? SHARK_ERR_DST_CAP : col02_brc_finish(&rc);
    col02_release_slot(sl);
    return res_len;
}

static inline void col02_fast_copy_match(uint8_t *dst_p, const uint8_t *src_p, int32_t len) {
    ptrdiff_t dist = dst_p - src_p;
    if (dist >= (ptrdiff_t)len) memcpy(dst_p, src_p, (size_t)len);
    else if (dist == 1) memset(dst_p, *src_p, (size_t)len);
    else for (int32_t k = 0; k < len; k++) dst_p[k] = src_p[k];
}

static int32_t col02_decode_state12_bit_ex(const uint8_t *src, int32_t slen, int32_t pitch, uint8_t *dst, int32_t start_pos, int32_t exp_n) {
    if (!src || !dst || slen < 5 || start_pos < 0 || start_pos > exp_n) return SHARK_ERR_NULL_OR_BOUNDS;
    col02_arena_slot_t *sl = col02_acquire_slot(0);
    if (!sl) return SHARK_ERR_COL02_ARENA_FAIL;
    col02_bitmodel_t *bm = sl->bm;
    col02_bitmodel_init(bm);
    col02_brc_dec_t rc;
    col02_brc_dec_init(&rc, src, slen);
    uint32_t f_state = 0u, after_match = 0u, prev_ml = 0u, prev_ds = 0u;
    uint8_t mismatch_b = 0u;
    int32_t pos = start_pos, dec_err = 0;
    int32_t rep[8] = {1, 2, 4, 8, 12, 16, 32, 64};
    if (pitch >= 16 && pitch < (exp_n - start_pos)) { rep[4] = pitch; rep[5] = pitch * 2; rep[6] = 8; rep[7] = 16; }
    int32_t vip_pos[COL02_VIP_SLOTS];
    uint32_t vip_score[COL02_VIP_SLOTS];
    for (uint32_t v = 0u; v < COL02_VIP_SLOTS; v++) { vip_pos[v] = -1; vip_score[v] = 0u; }

    while (pos < exp_n) {
        if (rc.eof_reads > 24) { dec_err = SHARK_ERR_COL02_EOF; break; }
        if (col02_brc_dec_bit(&rc, bm->flag_probs + ((f_state << 2) | ((uint32_t)pos & 3u)), 4u)) {
            uint32_t kind = col02_brc_dec_tree(&rc, bm->kind_probs[f_state], 2, 4u);
            uint32_t l_ctx = ((kind == 0u) ? 8u : 0u) | (prev_ml & 7u);
            int32_t bl = col02_brc_decode_len(&rc, bm, l_ctx);
            if (bl < COL02_MIN_MATCH || bl > COL02_MAX_MATCH || bl > (exp_n - pos)) { dec_err = SHARK_ERR_COL02_MATCH_OOB; break; }
            prev_ml = (uint32_t)(bl - COL02_MIN_MATCH); after_match = 1u;
            if (kind == 3u) {
                f_state = col02_next_state(f_state, 3);
                uint32_t wi = col02_brc_dec_tree(&rc, bm->wdict_probs, 8, 4u);
                if (wi >= SHARK_WDICT_COUNT || bl > 8) { dec_err = SHARK_ERR_COL02_MATCH_OOB; break; }
                for (int32_t k = 0; k < bl; k++) dst[pos + k] = SHARK_WORLD_DICT[wi][k];
                mismatch_b = (bl < 8) ? SHARK_WORLD_DICT[wi][bl] : 0u;
            } else if (kind == 0u) {
                f_state = col02_next_state(f_state, 2);
                uint32_t rid = col02_brc_dec_tree(&rc, bm->rep_probs[f_state], 3, 4u);
                int32_t dist = rep[rid];
                for (int r = (int)rid; r > 0; r--) rep[r] = rep[r - 1];
                rep[0] = dist;
                int32_t so = pos - dist;
                if (dist <= 0 || so < 0) { dec_err = SHARK_ERR_COL02_MATCH_OOB; break; }
                col02_fast_copy_match(dst + pos, dst + so, bl);
                mismatch_b = (so + bl < pos) ? dst[so + bl] : 0u;
            } else if (kind == 2u) {
                f_state = col02_next_state(f_state, 3);
                uint32_t vid = col02_brc_dec_tree(&rc, bm->vip_probs, 6, 4u);
                int32_t so = vip_pos[vid];
                if (so < 0 || so >= pos) { dec_err = SHARK_ERR_COL02_MATCH_OOB; break; }
                vip_score[vid] += (uint32_t)bl;
                int32_t sh = so + bl; if (sh < pos) vip_pos[vid] = sh;
                col02_fast_copy_match(dst + pos, dst + so, bl);
                mismatch_b = (so + bl < pos) ? dst[so + bl] : 0u;
            } else {
                f_state = col02_next_state(f_state, 1);
                uint32_t lbkt = (bl == 3) ? 0u : ((bl == 4) ? 1u : ((bl < 12) ? 2u : 3u));
                uint8_t sl_d = (uint8_t)col02_brc_dec_tree(&rc, bm->dslot_probs[((prev_ds & 3u) << 2) | lbkt], 6, 4u);
                prev_ds = (uint32_t)sl_d;
                uint8_t nb = col02_slot_ebits(sl_d), dummy = 0u;
                uint32_t ex = 0u;
                if (nb >= 4u) {
                    uint32_t hi = 0u;
                    for (int b = (int)nb - 1; b >= 4; b--) { uint16_t fx = 2048u; hi = (hi << 1) | col02_brc_dec_bit(&rc, &fx, 0u); }
                    ex = (hi << 4) | col02_brc_dec_tree(&rc, bm->align_probs, 4, 4u);
                } else if (nb > 0u) {
                    for (int b = (int)nb - 1; b >= 0; b--) { uint16_t fx = 2048u; ex = (ex << 1) | col02_brc_dec_bit(&rc, &fx, 0u); }
                }
                int32_t dist = (int32_t)(col02_slot_to_dist(sl_d, ex, &dummy) + 1u);
                if (dist <= 0 || dist > pos) { dec_err = SHARK_ERR_COL02_MATCH_OOB; break; }
                for (int r = 7; r > 0; r--) rep[r] = rep[r - 1];
                rep[0] = dist;
                int32_t so = pos - dist;
                col02_fast_copy_match(dst + pos, dst + so, bl);
                mismatch_b = (so + bl < pos) ? dst[so + bl] : 0u;
                if (bl >= 5) {
                    uint32_t mv = 0u;
                    for (uint32_t v = 1u; v < COL02_VIP_SLOTS; v++) if (vip_score[v] < vip_score[mv]) mv = v;
                    uint32_t scn = (bl > 32) ? 32u : (uint32_t)bl;
                    if (scn >= vip_score[mv]) { int32_t sh = so + bl; vip_pos[mv] = (sh < pos) ? sh : so; vip_score[mv] = scn; }
                    else vip_score[mv] >>= 1;
                }
            }
            pos += bl;
        } else {
            f_state = col02_next_state(f_state, 0);
            uint8_t was_mm = after_match;
            uint32_t lc = col02_spatial_ctx16(dst, pos, after_match, mismatch_b); after_match = 0u;
            if (was_mm) {
                uint8_t pb = (pos > 0) ? dst[pos - 1] : 0u;
                uint32_t dc = (((uint32_t)pos & 3u) << 10) | ((uint32_t)pb << 2) | ((uint32_t)mismatch_b >> 6);
                dst[pos] = (uint8_t)((uint8_t)col02_brc_dec_tree(&rc, bm->lit_diff_probs[dc], 8, 4u) ^ mismatch_b);
            } else {
                uint32_t sc = col02_stride_ctx16(dst, pos, pitch);
                dst[pos] = col02_brc_mix_tree_dec(&rc, bm->lit_probs[lc], bm->lit_stride_probs[sc]);
            }
            pos++;
        }
    }
    col02_release_slot(sl);
    if (dec_err != 0) return dec_err;
    return (pos == exp_n) ? SHARK_OK : SHARK_ERR_COL02_MATCH_OOB;
}

/* REF_06_02_01: COL_02 Pyramid-LZ Dictionary Collector (Forward & Inverse) */
static int32_t col_02_binary_pyrlz_1d_rw22_ref_06_02_01_fwd(
    const uint8_t *dict, int32_t dict_len, const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap
) {
    if (!dst || n < 0 || n > COL02_MAX_DIST) return SHARK_ERR_NULL_OR_BOUNDS;
    if (dst_cap < 15) return SHARK_ERR_DST_CAP;
    memcpy(dst, "EZF2", 4u);
    if (n == 0) { dst[4] = 0u; shark_wr_le16(dst + 5, 0u); shark_wr_le32(dst + 7, 0u); shark_wr_le32(dst + 11, 0u); return 15; }
    if (!src) return SHARK_ERR_NULL_OR_BOUNDS;
    int32_t pitch = 0;
    if (n >= 512) {
        uint8_t dm = 0u; uint16_t st = 0u;
        col02_select_stride(src, n, &dm, &st);
        if (dm != 0u && st >= 2u) pitch = (int32_t)st;
    }
    int32_t eff_dict = (dict && dict_len >= 65536 && n >= 4096 && ((int64_t)dict_len + (int64_t)n) <= COL02_MAX_DIST) ? dict_len : 0;
    int32_t tot_n = eff_dict + n;
    uint8_t *comb = (uint8_t *)malloc((size_t)tot_n);
    if (!comb) return SHARK_ERR_OOM;
    if (eff_dict > 0) memcpy(comb, dict, (size_t)eff_dict);
    memcpy(comb + eff_dict, src, (size_t)n);
    int32_t enc_len = col02_encode_state12_bit_ex(comb, eff_dict, tot_n, pitch, dst + 15, dst_cap - 15);
    free(comb);
    if (enc_len > 0 && (15 + enc_len) < n) {
        dst[4] = (eff_dict > 0) ? 21u : 20u;
        shark_wr_le16(dst + 5, (uint16_t)((pitch > 0 && pitch <= 65535) ? pitch : 0));
        shark_wr_le32(dst + 7, (uint32_t)n);
        shark_wr_le32(dst + 11, (uint32_t)eff_dict);
        return 15 + enc_len;
    }
    if (dst_cap < 15 + n) return SHARK_ERR_DST_CAP;
    dst[4] = 255u; shark_wr_le16(dst + 5, 0u); shark_wr_le32(dst + 7, (uint32_t)n); shark_wr_le32(dst + 11, 0u);
    memcpy(dst + 15, src, (size_t)n);
    return 15 + n;
}

static int32_t col_02_binary_pyrlz_1d_rw22_ref_06_02_01_inv(
    const uint8_t *dict, int32_t dict_len, const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n
) {
    if (!src || src_len < 15 || expected_n < 0 || expected_n > COL02_MAX_DIST) return SHARK_ERR_NULL_OR_BOUNDS;
    if (memcmp(src, "EZF2", 4u) != 0) return SHARK_ERR_COL02_MAGIC;
    uint8_t mode = src[4];
    int32_t pitch = (int32_t)shark_rd_le16(src + 5);
    uint32_t orig_len = shark_rd_le32(src + 7);
    int32_t d_len = (int32_t)shark_rd_le32(src + 11);
    if ((int32_t)orig_len != expected_n) return SHARK_ERR_COL02_MAGIC;
    if (expected_n == 0) return (src_len == 15) ? SHARK_OK : SHARK_ERR_COL02_MAGIC;
    if (!dst) return SHARK_ERR_NULL_OR_BOUNDS;
    const uint8_t *body = src + 15;
    int32_t body_len = src_len - 15;
    if (mode == 255u) { if (body_len != expected_n) return SHARK_ERR_COL02_MATCH_OOB; memcpy(dst, body, (size_t)expected_n); return SHARK_OK; }
    if (mode == 20u) return col02_decode_state12_bit_ex(body, body_len, pitch, dst, 0, expected_n);
    if (mode == 21u) {
        if (!dict || dict_len != d_len || d_len < 0) return SHARK_ERR_COL02_DICT_MISMATCH;
        size_t tot_n = (size_t)d_len + (size_t)expected_n;
        col02_arena_slot_t *sl = col02_acquire_slot(0);
        if (!sl) return SHARK_ERR_COL02_ARENA_FAIL;
        if (sl->dec_comb_cap < tot_n) {
            uint8_t *nb = (uint8_t *)realloc(sl->dec_comb, tot_n);
            if (!nb) { col02_release_slot(sl); return SHARK_ERR_OOM; }
            sl->dec_comb = nb; sl->dec_comb_cap = tot_n; sl->dec_dict_len = -1;
        }
        uint64_t d_sig = col02_dict_fingerprint64(dict, d_len);
        if (sl->dec_dict_len != d_len || sl->dec_dict_sig != d_sig) {
            memcpy(sl->dec_comb, dict, (size_t)d_len);
            sl->dec_dict_len = d_len; sl->dec_dict_sig = d_sig;
        }

        int32_t rc = col02_decode_state12_bit_ex(body, body_len, pitch, sl->dec_comb, d_len, (int32_t)tot_n);
        if (rc == SHARK_OK) memcpy(dst, sl->dec_comb + d_len, (size_t)expected_n);
        col02_release_slot(sl);
        return rc;
    }
    return SHARK_ERR_COL02_MODE;
}

/**
 * @brief      COL_02 Multi-Scale Pyramid-LZ & 64-MiB Solid Dictionary Encoder (REF_06_02_01).
 * @math       4-tier match search + 12-state Markov FSM + 32-bit binary range coder (0 float).
 * @return     Compressed byte count (> 0) on success, or negative SHARK_ERR_* code (< 0) on error.
 */
SHARK_WORKER_API int32_t shark_worker_col_02_binary_pyrlz_fwd(
    const uint8_t *dict, int32_t dict_len, const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap
) {
    return col_02_binary_pyrlz_1d_rw22_ref_06_02_01_fwd(dict, dict_len, src, n, dst, dst_cap);
}

/**
 * @brief      COL_02 Multi-Scale Pyramid-LZ & 64-MiB Solid Dictionary Decoder (REF_06_02_01).
 * @invariant  Recovers exact byte sequence X of length expected_n (rc == SHARK_OK = 0).
 * @return     SHARK_OK (0) on exact reconstruction, or negative SHARK_ERR_* code (< 0) on error.
 */
SHARK_WORKER_API int32_t shark_worker_col_02_binary_pyrlz_inv(
    const uint8_t *dict, int32_t dict_len, const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n
) {
    return col_02_binary_pyrlz_1d_rw22_ref_06_02_01_inv(dict, dict_len, src, src_len, dst, expected_n);
}


