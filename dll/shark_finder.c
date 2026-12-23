/* ==============================================================================
 * FILE:         dll/shark_shark_holo_pyrrha.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       B2 Holo-Pyrrha — Native C99 Shift-Invariant Pyramid Macro-Scout (Pure Z)
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.4.25-beta
 * DATE:         2026-12-17 21:12
 *
 * DESCRIPTION:  100% deterministic C99 core for B2 Holo-Pyrrha macro-deduplication.
 *               Implements shift-invariant 4-vertex tetrahedral pyramid cuts and
 *               a flat O(1)-RAM integer open-addressing atlas (16,777,216 slots).
 * ============================================================================== */



#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifdef _OPENMP
#include <omp.h>
#endif

#ifdef _WIN32
#define SHARK_EXPORT __declspec(dllexport)
#else
#define SHARK_EXPORT __attribute__((visibility("default")))
#endif

typedef struct {
    uint32_t slots;
    uint32_t slot_mask;
    uint32_t max_entries;
    uint32_t count;
    uint64_t *k_hi;
    uint64_t *k_lo;
    uint64_t *val_pos;
} PyrrhaAtlasC;

SHARK_EXPORT void *shark_b2_atlas_create(uint32_t slots, uint32_t max_entries) {
    if (slots == 0 || (slots & (slots - 1u)) != 0u) return NULL;
    PyrrhaAtlasC *a = (PyrrhaAtlasC *)calloc(1, sizeof(PyrrhaAtlasC));
    if (!a) return NULL;
    a->slots = slots;
    a->slot_mask = slots - 1u;
    a->max_entries = max_entries;
    a->count = 0u;
    a->k_hi = (uint64_t *)calloc(slots, sizeof(uint64_t));
    a->k_lo = (uint64_t *)calloc(slots, sizeof(uint64_t));
    a->val_pos = (uint64_t *)malloc((size_t)slots * sizeof(uint64_t));
    if (!a->k_hi || !a->k_lo || !a->val_pos) {
        free(a->k_hi);
        free(a->k_lo);
        free(a->val_pos);
        free(a);
        return NULL;
    }
    memset(a->val_pos, 0xFF, (size_t)slots * sizeof(uint64_t));
    return (void *)a;
}

SHARK_EXPORT void shark_b2_atlas_destroy(void *handle) {
    PyrrhaAtlasC *a = (PyrrhaAtlasC *)handle;
    if (!a) return;
    free(a->k_hi);
    free(a->k_lo);
    free(a->val_pos);
    free(a);
}

SHARK_EXPORT uint32_t shark_b2_atlas_count(const void *handle) {
    const PyrrhaAtlasC *a = (const PyrrhaAtlasC *)handle;
    return a ? a->count : 0u;
}

static inline uint64_t atlas_probe_or_insert(
    PyrrhaAtlasC *a, int64_t m0, int64_t m1, int64_t m2, int64_t m3, uint32_t ln, uint64_t node_pos
) {
    const uint64_t empty_sentinel = 0xFFFFFFFFFFFFFFFFULL;
    uint64_t hi = ((uint64_t)((uint32_t)m0)) | (((uint64_t)((uint32_t)m1)) << 32);
    uint64_t lo = (((uint64_t)((uint32_t)m2)) | (((uint64_t)((uint32_t)m3)) << 32)) ^ (((uint64_t)(ln & 0xFFFFu)) << 17);
    if (hi == 0ULL && lo == 0ULL) hi = 1ULL;

    uint32_t idx = (uint32_t)((hi ^ (lo >> 13) ^ (lo << 7)) & (uint64_t)a->slot_mask);
    uint64_t *k_hi = a->k_hi;
    uint64_t *k_lo = a->k_lo;
    uint64_t *val_pos = a->val_pos;
    uint32_t mask = a->slot_mask;

    for (int step = 0; step < 64; step++) {
        uint64_t cur_v = val_pos[idx];
        if (cur_v == empty_sentinel) {
            if (a->count < a->max_entries) {
                k_hi[idx] = hi;
                k_lo[idx] = lo;
                val_pos[idx] = node_pos;
                a->count++;
            }
            return empty_sentinel;
        }
        if (k_hi[idx] == hi && k_lo[idx] == lo) {
            return cur_v;
        }
        idx = (idx + 1u) & mask;
    }
    return empty_sentinel;
}

/*
 * Scans a buffer [0..n), computes shift-invariant pyramid cuts and 4-vertex moments,
 * inserts/probes all nodes into the persistent C99 atlas, and writes candidate back-references
 * (st_rel, ref_pos, ln) into out_cands (capacity max_cands).
 * Returns consumed bytes (*out_used) and writes number of candidates into *out_cand_cnt.
 */
SHARK_EXPORT int32_t shark_b2_scan_block(
    void *handle,
    const uint8_t *buf,
    int32_t n,
    uint64_t base_off,
    uint32_t min_b,
    uint32_t max_b,
    uint32_t anchor_mask,
    uint64_t horizon,
    int32_t flush_all,
    uint32_t *out_cand_st,
    uint64_t *out_cand_ref,
    uint32_t *out_cand_ln,
    int32_t max_cands,
    int32_t *out_cand_cnt,
    int32_t *out_used
) {
    PyrrhaAtlasC *a = (PyrrhaAtlasC *)handle;
    if (!a || !buf || !out_cand_cnt || !out_used) return -1;
    *out_cand_cnt = 0;
    *out_used = 0;
    if (n <= 0 || ((uint32_t)n < min_b && !flush_all)) return 0;

    int32_t max_nodes = (n / (int32_t)(min_b > 0u ? min_b : 1u)) + 16;
    int32_t *n_cur = (int32_t *)malloc((size_t)max_nodes * sizeof(int32_t));
    int32_t *n_cut = (int32_t *)malloc((size_t)max_nodes * sizeof(int32_t));
    int64_t *n_mom = (int64_t *)malloc((size_t)max_nodes * 4u * sizeof(int64_t));
    if (!n_cur || !n_cut || !n_mom) {
        free(n_cur); free(n_cut); free(n_mom);
        return -2;
    }

    int32_t cur = 0;
    int32_t num_nodes = 0;
    while (cur < n && num_nodes < max_nodes) {
        int32_t rem = n - cur;
        if ((uint32_t)rem < max_b && !flush_all) break;
        int32_t lim = ((uint64_t)cur + (uint64_t)max_b > (uint64_t)n) ? n : (cur + (int32_t)max_b);
        int32_t start = cur + (int32_t)min_b;
        int32_t cut = lim;
        if (start < lim) {
            int32_t scan_end = lim - 3;
            for (int32_t p = start; p < scan_end; p++) {
                uint32_t w = (uint32_t)buf[p]
                           + ((uint32_t)buf[p + 1] << 3)
                           + ((uint32_t)buf[p + 2] << 6)
                           + ((uint32_t)buf[p + 3] << 9);
                if ((w & anchor_mask) == 0u) {
                    cut = p;
                    break;
                }
            }
        }
        if (cut > cur) {
            n_cur[num_nodes] = cur;
            n_cut[num_nodes] = cut;
            num_nodes++;
        }
        cur = cut;
    }

    int32_t k;
#ifdef _OPENMP
    #pragma omp parallel for schedule(dynamic, 32) if(num_nodes >= 64)
#endif
    for (k = 0; k < num_nodes; k++) {
        int32_t c0 = n_cur[k];
        int32_t c4 = n_cut[k];
        int32_t q  = (c4 - c0) >> 2;
        int32_t c1 = c0 + q;
        int32_t c2 = c0 + 2 * q;
        int32_t c3 = c0 + 3 * q;
        int64_t s0 = 0, s1 = 0, s2 = 0, s3 = 0;
        for (int32_t i = c0; i < c1; i++) s0 += (int64_t)buf[i];
        for (int32_t i = c1; i < c2; i++) s1 += (int64_t)buf[i];
        for (int32_t i = c2; i < c3; i++) s2 += (int64_t)buf[i];
        for (int32_t i = c3; i < c4; i++) s3 += (int64_t)buf[i];
        n_mom[k * 4 + 0] = s0;
        n_mom[k * 4 + 1] = s1;
        n_mom[k * 4 + 2] = s2;
        n_mom[k * 4 + 3] = s3;
    }

    int32_t cand_cnt = 0;
    const uint64_t empty_sentinel = 0xFFFFFFFFFFFFFFFFULL;
    for (k = 0; k < num_nodes; k++) {
        int32_t st = n_cur[k];
        int32_t ln = n_cut[k] - st;
        uint64_t node_pos = base_off + (uint64_t)st;
        uint64_t ref_pos = atlas_probe_or_insert(
            a, n_mom[k * 4 + 0], n_mom[k * 4 + 1], n_mom[k * 4 + 2], n_mom[k * 4 + 3],
            (uint32_t)ln, node_pos
        );
        if (ref_pos != empty_sentinel && (node_pos - ref_pos) > horizon && ln > 24) {
            if (cand_cnt < max_cands && out_cand_st && out_cand_ref && out_cand_ln) {
                out_cand_st[cand_cnt] = (uint32_t)st;
                out_cand_ref[cand_cnt] = ref_pos;
                out_cand_ln[cand_cnt] = (uint32_t)ln;
                cand_cnt++;
            }
        }
    }

    free(n_cur);
    free(n_cut);
    free(n_mom);
    *out_cand_cnt = cand_cnt;
    *out_used = cur;
    return 0;
}

SHARK_EXPORT int32_t shark_b2_expand_buffer(
    const uint8_t *comp_body,
    uint64_t comp_body_len,
    const uint64_t *o_pos_arr,
    const uint64_t *r_pos_arr,
    const uint32_t *r_len_arr,
    uint32_t num_refs,
    uint8_t *out_buf,
    uint64_t expected_orig
) {
    if (!out_buf && expected_orig > 0ULL) return -1;
    uint64_t cursor = 0ULL;
    uint64_t src_pos = 0ULL;

    for (uint32_t i = 0u; i < num_refs; i++) {
        uint64_t o_pos = o_pos_arr[i];
        uint64_t r_pos = r_pos_arr[i];
        uint64_t r_len = (uint64_t)r_len_arr[i];
        if (o_pos < cursor || r_len == 0ULL || (o_pos + r_len) > expected_orig) return -2;
        uint64_t lit_len = o_pos - cursor;
        if (lit_len > 0ULL) {
            if (!comp_body || (src_pos + lit_len) > comp_body_len) return -3;
            memcpy(out_buf + cursor, comp_body + src_pos, (size_t)lit_len);
            src_pos += lit_len;
        }
        if ((r_pos + r_len) > o_pos) return -4;
        memmove(out_buf + o_pos, out_buf + r_pos, (size_t)r_len);
        cursor = o_pos + r_len;
    }

    uint64_t rem_tail = expected_orig - cursor;
    if (rem_tail > 0ULL) {
        if (!comp_body || (src_pos + rem_tail) != comp_body_len) return -5;
        memcpy(out_buf + cursor, comp_body + src_pos, (size_t)rem_tail);
    } else if (src_pos != comp_body_len) {
        return -5;
    }
    return 0;
}


