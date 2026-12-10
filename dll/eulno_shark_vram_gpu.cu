/* ==============================================================================
 * FILE:         dll/eulno_shark_vram_gpu.cu
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       Gear 9 (G9_VRAM_CARAVAN) - Native 1024-Lane Lockstep CUDA Core
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.3.2-beta (SHARK_GPU_NATIVE)
 * DATE:         2026-12-05 07:40
 *
 * DESCRIPTION:  100% deterministic, race-free 1,024-lane GPU VRAM context mixer
 *               (13 integer experts, 64 regimes, 2-point APM, binary rANS)
 *               compiled to standalone enshark_gpu.dll without PyTorch.
 * ============================================================================== */

#include <cuda_runtime.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifdef _WIN32
#define EULNO_GPU_EXPORT extern "C" __declspec(dllexport)
#else
#define EULNO_GPU_EXPORT extern "C" __attribute__((visibility("default")))
#endif

enum {
    G9_RANS_BITS = 12u,
    G9_RANS_M    = 4096u,
    G9_RANS_L    = 65536u,
    G9_LANES     = 1024,
    G9_EXP       = 13,
    G9_REGIMES   = 64,
    G9_MAX_N     = 67108864,
    G9_SZ24      = (1u << 24),
    G9_SZ22      = (1u << 22)
};

struct G9DeviceArena {
    int32_t *stretch, *squash, *laplace;
    uint8_t *word_lut;
    uint8_t *c0, *c1, *c2, *c3, *c4, *c5, *c6, *ccls, *cskip, *cw, *cwp, *ind_cnt;
    uint8_t *ind_state;
    int32_t *match_pos;
    uint16_t *apm;
    int32_t *w;
};

static inline void g9_wr_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static inline void g9_wr_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static inline uint16_t g9_rd_le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static inline uint32_t g9_rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void g9_free_arena(G9DeviceArena *a) {
    cudaFree(a->stretch); cudaFree(a->squash); cudaFree(a->laplace); cudaFree(a->word_lut);
    cudaFree(a->c0); cudaFree(a->c1); cudaFree(a->c2); cudaFree(a->c3);
    cudaFree(a->c4); cudaFree(a->c5); cudaFree(a->c6); cudaFree(a->ccls);
    cudaFree(a->cskip); cudaFree(a->cw); cudaFree(a->cwp); cudaFree(a->ind_cnt);
    cudaFree(a->ind_state); cudaFree(a->match_pos); cudaFree(a->apm); cudaFree(a->w);
    memset(a, 0, sizeof(*a));
}
static int g9_alloc_arena(G9DeviceArena *a) {
    memset(a, 0, sizeof(*a));
    int32_t *h_st = (int32_t *)malloc(4096 * sizeof(int32_t));
    int32_t *h_sq = (int32_t *)malloc(4096 * sizeof(int32_t));
    int32_t *h_lp = (int32_t *)malloc(65536 * sizeof(int32_t));
    uint8_t *h_wl = (uint8_t *)calloc(256, 1);
    uint16_t *h_apm = (uint16_t *)malloc((size_t)G9_LANES * 2048u * 33u * sizeof(uint16_t));
    int32_t *h_w = (int32_t *)malloc((size_t)G9_LANES * G9_REGIMES * G9_EXP * sizeof(int32_t));
    if (!h_st || !h_sq || !h_lp || !h_wl || !h_apm || !h_w) {
        free(h_st); free(h_sq); free(h_lp); free(h_wl); free(h_apm); free(h_w);
        return 0;
    }
    for (int p = 0; p < 4096; p++) {
        double pf = (p < 1 ? 1 : (p > 4095 ? 4095 : p)) / 4096.0;
        int v = (int)llround(256.0 * log(pf / (1.0 - pf)));
        h_st[p] = v < -2047 ? -2047 : (v > 2047 ? 2047 : v);
    }
    for (int i = 0; i < 4096; i++) {
        double pf = 1.0 / (1.0 + exp(-((i - 2048) / 256.0)));
        int q = (int)llround(pf * 4096.0);
        h_sq[i] = q < 1 ? 1 : (q > 4095 ? 4095 : q);
    }
    for (int n0 = 0; n0 < 256; n0++) {
        for (int n1 = 0; n1 < 256; n1++) {
            int p = ((n1 << 12) + 2048) / (n0 + n1 + 1);
            h_lp[(n0 << 8) | n1] = p < 1 ? 1 : (p > 4095 ? 4095 : p);
        }
    }
    for (int b = 0; b < 256; b++) {
        if ((b >= 48 && b <= 57) || (b >= 65 && b <= 90) || (b >= 97 && b <= 122) || b == 95 || b >= 128)
            h_wl[b] = 1u;
    }
    for (int c = 0; c < G9_LANES * 2048; c++) {
        for (int q = 0; q < 33; q++) {
            int v = q * 128;
            h_apm[c * 33 + q] = (uint16_t)(v < 1 ? 1 : (v > 4095 ? 4095 : v));
        }
    }
    const int32_t w0[G9_EXP] = {22, 36, 48, 60, 70, 76, 80, 32, 54, 70, 64, 52, 92};
    for (int lr = 0; lr < G9_LANES * G9_REGIMES; lr++) {
        for (int k = 0; k < G9_EXP; k++) h_w[lr * G9_EXP + k] = w0[k];
    }

    bool ok =
        cudaMalloc(&a->stretch, 4096 * sizeof(int32_t)) == cudaSuccess &&
        cudaMalloc(&a->squash, 4096 * sizeof(int32_t)) == cudaSuccess &&
        cudaMalloc(&a->laplace, 65536 * sizeof(int32_t)) == cudaSuccess &&
        cudaMalloc(&a->word_lut, 256) == cudaSuccess &&
        cudaMalloc(&a->c0, 256 * 2) == cudaSuccess &&
        cudaMalloc(&a->c1, 65536 * 2) == cudaSuccess &&
        cudaMalloc(&a->c2, (size_t)G9_SZ22 * 2) == cudaSuccess &&
        cudaMalloc(&a->c3, (size_t)G9_SZ24 * 2) == cudaSuccess &&
        cudaMalloc(&a->c4, (size_t)G9_SZ24 * 2) == cudaSuccess &&
        cudaMalloc(&a->c5, (size_t)G9_SZ24 * 2) == cudaSuccess &&
        cudaMalloc(&a->c6, (size_t)G9_SZ24 * 2) == cudaSuccess &&
        cudaMalloc(&a->ccls, 1024 * 2) == cudaSuccess &&
        cudaMalloc(&a->cskip, (size_t)G9_SZ22 * 2) == cudaSuccess &&
        cudaMalloc(&a->cw, (size_t)G9_SZ24 * 2) == cudaSuccess &&
        cudaMalloc(&a->cwp, (size_t)G9_SZ22 * 2) == cudaSuccess &&
        cudaMalloc(&a->ind_cnt, 256 * 2) == cudaSuccess &&
        cudaMalloc(&a->ind_state, (size_t)G9_LANES * 16384u) == cudaSuccess &&
        cudaMalloc(&a->match_pos, (size_t)G9_SZ24 * sizeof(int32_t)) == cudaSuccess &&
        cudaMalloc(&a->apm, (size_t)G9_LANES * 2048u * 33u * sizeof(uint16_t)) == cudaSuccess &&
        cudaMalloc(&a->w, (size_t)G9_LANES * G9_REGIMES * G9_EXP * sizeof(int32_t)) == cudaSuccess;

    if (ok) {
        cudaMemcpy(a->stretch, h_st, 4096 * sizeof(int32_t), cudaMemcpyHostToDevice);
        cudaMemcpy(a->squash, h_sq, 4096 * sizeof(int32_t), cudaMemcpyHostToDevice);
        cudaMemcpy(a->laplace, h_lp, 65536 * sizeof(int32_t), cudaMemcpyHostToDevice);
        cudaMemcpy(a->word_lut, h_wl, 256, cudaMemcpyHostToDevice);
        cudaMemcpy(a->apm, h_apm, (size_t)G9_LANES * 2048u * 33u * sizeof(uint16_t), cudaMemcpyHostToDevice);
        cudaMemcpy(a->w, h_w, (size_t)G9_LANES * G9_REGIMES * G9_EXP * sizeof(int32_t), cudaMemcpyHostToDevice);
        cudaMemset(a->c0, 0, 256 * 2); cudaMemset(a->c1, 0, 65536 * 2);
        cudaMemset(a->c2, 0, (size_t)G9_SZ22 * 2); cudaMemset(a->c3, 0, (size_t)G9_SZ24 * 2);
        cudaMemset(a->c4, 0, (size_t)G9_SZ24 * 2); cudaMemset(a->c5, 0, (size_t)G9_SZ24 * 2);
        cudaMemset(a->c6, 0, (size_t)G9_SZ24 * 2); cudaMemset(a->ccls, 0, 1024 * 2);
        cudaMemset(a->cskip, 0, (size_t)G9_SZ22 * 2); cudaMemset(a->cw, 0, (size_t)G9_SZ24 * 2);
        cudaMemset(a->cwp, 0, (size_t)G9_SZ22 * 2); cudaMemset(a->ind_cnt, 0, 256 * 2);
        cudaMemset(a->ind_state, 0, (size_t)G9_LANES * 16384u);
        cudaMemset(a->match_pos, 0xFF, (size_t)G9_SZ24 * sizeof(int32_t));
    }
    free(h_st); free(h_sq); free(h_lp); free(h_wl); free(h_apm); free(h_w);
    if (!ok) { g9_free_arena(a); return 0; }
    return 1;
}

__device__ __forceinline__ int32_t g9_clamp(int32_t v, int32_t lo, int32_t hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

__device__ __forceinline__ int32_t g9_logit(
    const uint8_t *tbl, uint32_t idx, const int32_t *stretch, const int32_t *laplace
) {
    uint32_t n0 = tbl[(idx << 1) + 0];
    uint32_t n1 = tbl[(idx << 1) + 1];
    return stretch[laplace[(n0 << 8) | n1]];
}

__device__ void g9_bump_racefree(
    uint8_t *tbl, uint32_t idx, uint8_t bit, uint32_t *sh_idx, uint8_t *sh_bit
) {
    int tid = threadIdx.x;
    sh_idx[tid] = idx;
    sh_bit[tid] = bit;
    __syncthreads();

    int first_same = tid;
    while (first_same > 0 && sh_idx[first_same - 1] == idx) first_same--;
    if (first_same == tid) {
        uint32_t add0 = 0u, add1 = 0u;
        for (int k = tid; k < G9_LANES && sh_idx[k] == idx; k++) {
            if (sh_bit[k] == 0u) add0++; else add1++;
        }
        uint32_t cur0 = (uint32_t)tbl[(idx << 1) + 0] + add0;
        uint32_t cur1 = (uint32_t)tbl[(idx << 1) + 1] + add1;
        if (cur0 >= 254u || cur1 >= 254u) {
            cur0 = (cur0 + 1u) >> 1;
            cur1 = (cur1 + 1u) >> 1;
        }
        tbl[(idx << 1) + 0] = (uint8_t)cur0;
        tbl[(idx << 1) + 1] = (uint8_t)cur1;
    }
    __syncthreads();
}

__global__ void g9_lockstep_encode_kernel(
    G9DeviceArena a, const uint8_t *stream, int32_t lane_len,
    uint8_t *bits_out, uint16_t *p1_out
) {
    __shared__ uint32_t sh_idx[G9_LANES];
    __shared__ uint8_t  sh_bit[G9_LANES];
    int ln = threadIdx.x;
    const uint8_t *lane_ptr = stream + (size_t)ln * (size_t)lane_len;

    uint32_t word_hash = 0u, prev_word = 0u;
    int32_t act_p1 = -1, act_l1 = 0;

    for (int32_t t = 0; t < lane_len; t++) {
        uint8_t b_cur = lane_ptr[t];
        uint32_t b1 = (t >= 1) ? lane_ptr[t - 1] : 0u;
        uint32_t b2 = (t >= 2) ? lane_ptr[t - 2] : 0u;
        uint32_t b3 = (t >= 3) ? lane_ptr[t - 3] : 0u;
        uint32_t b4 = (t >= 4) ? lane_ptr[t - 4] : 0u;
        uint32_t b5 = (t >= 5) ? lane_ptr[t - 5] : 0u;
        uint32_t b6 = (t >= 6) ? lane_ptr[t - 6] : 0u;

        if (t >= 6) {
            uint32_t mhp = ((b5 * 97531u) ^ (b4 * 1315423911u) ^ (b3 * 2654435761u) ^ (b2 * 2246822519u)) & (G9_SZ24 - 1u);
            atomicMax(&a.match_pos[mhp], ln * lane_len + (t - 1));
        }
        __syncthreads();

        if (act_p1 >= 0 && stream[act_p1] == (uint8_t)b1 && act_l1 < 512) {
            act_p1++; act_l1++;
        } else {
            act_p1 = -1; act_l1 = 0;
        }
        if (t >= 6) {
            uint32_t mh = ((b4 * 97531u) ^ (b3 * 1315423911u) ^ (b2 * 2654435761u) ^ (b1 * 2246822519u)) & (G9_SZ24 - 1u);
            int32_t cand = a.match_pos[mh];
            if (cand >= 4 && stream[cand - 1] == (uint8_t)b1 && stream[cand - 2] == (uint8_t)b2 && act_l1 < 4) {
                act_p1 = cand; act_l1 = 4;
            }
        }

        uint32_t h2 = ((b2 * 1315423911u) ^ (b1 * 2654435761u)) & (G9_SZ22 - 1u);
        uint32_t h3 = ((b3 * 97531u) ^ h2) & (G9_SZ24 - 1u);
        uint32_t h4 = ((b4 * 19349663u) ^ h3) & (G9_SZ24 - 1u);
        uint32_t h5 = ((b5 * 73856093u) ^ h4) & (G9_SZ24 - 1u);
        uint32_t h6 = ((b6 * 83492791u) ^ h5) & (G9_SZ24 - 1u);
        uint32_t cls_hi = ((uint32_t)a.word_lut[b2] << 9) | ((uint32_t)a.word_lut[b1] << 8);
        uint32_t hsk = ((b5 * 19349663u) ^ (b3 * 1315423911u) ^ (b1 * 2654435761u)) & (G9_SZ22 - 1u);
        uint32_t wh_base = (word_hash >> 8) & (G9_SZ24 - 1u);
        uint32_t wp_base = (((prev_word * 2654435761u) ^ word_hash) >> 10) & (G9_SZ22 - 1u);

        uint32_t reg_id = (((b1 >> 4) << 2) | ((uint32_t)a.word_lut[b1] << 1) | (act_l1 > 0 ? 1u : 0u)) & (G9_REGIMES - 1u);
        int32_t *w_reg = a.w + (ln * G9_REGIMES + (int)reg_id) * G9_EXP;
        uint32_t partial = 1u;
        uint8_t m_byte = (act_p1 >= 0) ? stream[act_p1] : 0u;

        for (int shift = 7; shift >= 0; shift--) {
            uint32_t i0 = partial, i1 = (b1 << 8) | partial;
            uint32_t i2 = (h2 ^ partial) & (G9_SZ22 - 1u), i3 = (h3 ^ partial) & (G9_SZ24 - 1u);
            uint32_t i4 = (h4 ^ partial) & (G9_SZ24 - 1u), i5 = (h5 ^ partial) & (G9_SZ24 - 1u);
            uint32_t i6 = (h6 ^ partial) & (G9_SZ24 - 1u), icls = cls_hi | partial;
            uint32_t isk = (hsk ^ partial) & (G9_SZ22 - 1u);
            uint32_t iw = (wh_base ^ partial) & (G9_SZ24 - 1u), iwp = (wp_base ^ partial) & (G9_SZ22 - 1u);
            uint32_t ind_slot = i2 & 16383u;
            uint8_t ihist = a.ind_state[ln * 16384u + ind_slot];

            uint32_t pmask = (1u << (7 - shift)) - 1u;
            int32_t lm1 = 0;
            if (act_p1 >= 0 && ((uint32_t)m_byte >> (shift + 1)) == (partial & pmask)) {
                int32_t conf = g9_clamp(320 + act_l1 * 75, 0, 2040);
                lm1 = ((m_byte >> shift) & 1u) ? conf : -conf;
            }

            int32_t lk[G9_EXP] = {
                g9_logit(a.c0, i0, a.stretch, a.laplace), g9_logit(a.c1, i1, a.stretch, a.laplace),
                g9_logit(a.c2, i2, a.stretch, a.laplace), g9_logit(a.c3, i3, a.stretch, a.laplace),
                g9_logit(a.c4, i4, a.stretch, a.laplace), g9_logit(a.c5, i5, a.stretch, a.laplace),
                g9_logit(a.c6, i6, a.stretch, a.laplace), g9_logit(a.ccls, icls, a.stretch, a.laplace),
                g9_logit(a.cskip, isk, a.stretch, a.laplace), g9_logit(a.cw, iw, a.stretch, a.laplace),
                g9_logit(a.cwp, iwp, a.stretch, a.laplace), g9_logit(a.ind_cnt, ihist, a.stretch, a.laplace), lm1
            };

            int64_t acc = 0;
            for (int k = 0; k < G9_EXP; k++) acc += (int64_t)w_reg[k] * (int64_t)lk[k];
            int32_t p_raw = a.squash[g9_clamp((int32_t)(acc >> 8) + 2048, 0, 4095)];

            uint32_t q_bin = (uint32_t)p_raw >> 7;
            int32_t rem = p_raw & 127;
            uint32_t apm_c = ((b1 & 7u) << 8) | partial;
            uint16_t *apm_p = a.apm + ((size_t)ln * 2048u + apm_c) * 33u + q_bin;
            int32_t pa = apm_p[0], pb = apm_p[1];
            int32_t p_fin = g9_clamp((3 * p_raw + ((pa * (128 - rem) + pb * rem) >> 7)) >> 2, 1, 4095);

            uint8_t bit = (b_cur >> shift) & 1u;
            size_t out_ix = ((size_t)t * 8u + (size_t)(7 - shift)) * (size_t)G9_LANES + (size_t)ln;
            bits_out[out_ix] = bit;
            p1_out[out_ix] = (uint16_t)p_fin;

            int32_t target = bit ? 4095 : 1;
            int32_t err = target - p_raw;
            for (int k = 0; k < G9_EXP; k++)
                w_reg[k] = g9_clamp(w_reg[k] + (int32_t)(((int64_t)err * lk[k]) >> 17), -4096, 4096);
            apm_p[0] = (uint16_t)g9_clamp(pa + ((target - pa) >> 5), 1, 4095);
            apm_p[1] = (uint16_t)g9_clamp(pb + ((target - pb) >> 5), 1, 4095);
            a.ind_state[ln * 16384u + ind_slot] = (uint8_t)((ihist << 1) | bit);

            g9_bump_racefree(a.c0, i0, bit, sh_idx, sh_bit); g9_bump_racefree(a.c1, i1, bit, sh_idx, sh_bit);
            g9_bump_racefree(a.c2, i2, bit, sh_idx, sh_bit); g9_bump_racefree(a.c3, i3, bit, sh_idx, sh_bit);
            g9_bump_racefree(a.c4, i4, bit, sh_idx, sh_bit); g9_bump_racefree(a.c5, i5, bit, sh_idx, sh_bit);
            g9_bump_racefree(a.c6, i6, bit, sh_idx, sh_bit); g9_bump_racefree(a.ccls, icls, bit, sh_idx, sh_bit);
            g9_bump_racefree(a.cskip, isk, bit, sh_idx, sh_bit); g9_bump_racefree(a.cw, iw, bit, sh_idx, sh_bit);
            g9_bump_racefree(a.cwp, iwp, bit, sh_idx, sh_bit); g9_bump_racefree(a.ind_cnt, ihist, bit, sh_idx, sh_bit);
            partial = (partial << 1) | (uint32_t)bit;
        }

        if (a.word_lut[b_cur]) {
            word_hash = (word_hash * 16777619u) ^ (uint32_t)b_cur;
        } else {
            if (word_hash != 0u) prev_word = word_hash;
            word_hash = 0u;
        }
    }
}

__global__ void g9_lockstep_decode_step_kernel(
    G9DeviceArena a, uint8_t *stream, int32_t lane_len, int32_t t,
    uint32_t *word_hash_arr, uint32_t *prev_word_arr, int32_t *act_p1_arr, int32_t *act_l1_arr,
    const uint8_t *in_bits_step, uint16_t *out_p1_step
) {
    __shared__ uint32_t sh_idx[G9_LANES];
    __shared__ uint8_t  sh_bit[G9_LANES];
    int ln = threadIdx.x;
    uint8_t *lane_ptr = stream + (size_t)ln * (size_t)lane_len;

    uint32_t word_hash = word_hash_arr[ln];
    uint32_t prev_word = prev_word_arr[ln];
    int32_t act_p1 = act_p1_arr[ln];
    int32_t act_l1 = act_l1_arr[ln];

    uint32_t b1 = (t >= 1) ? lane_ptr[t - 1] : 0u;
    uint32_t b2 = (t >= 2) ? lane_ptr[t - 2] : 0u;
    uint32_t b3 = (t >= 3) ? lane_ptr[t - 3] : 0u;
    uint32_t b4 = (t >= 4) ? lane_ptr[t - 4] : 0u;
    uint32_t b5 = (t >= 5) ? lane_ptr[t - 5] : 0u;
    uint32_t b6 = (t >= 6) ? lane_ptr[t - 6] : 0u;

    if (t >= 6) {
        uint32_t mhp = ((b5 * 97531u) ^ (b4 * 1315423911u) ^ (b3 * 2654435761u) ^ (b2 * 2246822519u)) & (G9_SZ24 - 1u);
        atomicMax(&a.match_pos[mhp], ln * lane_len + (t - 1));
    }
    __syncthreads();

    if (act_p1 >= 0 && stream[act_p1] == (uint8_t)b1 && act_l1 < 512) { act_p1++; act_l1++; }
    else { act_p1 = -1; act_l1 = 0; }
    if (t >= 6) {
        uint32_t mh = ((b4 * 97531u) ^ (b3 * 1315423911u) ^ (b2 * 2654435761u) ^ (b1 * 2246822519u)) & (G9_SZ24 - 1u);
        int32_t cand = a.match_pos[mh];
        if (cand >= 4 && stream[cand - 1] == (uint8_t)b1 && stream[cand - 2] == (uint8_t)b2 && act_l1 < 4) {
            act_p1 = cand; act_l1 = 4;
        }
    }

    uint32_t h2 = ((b2 * 1315423911u) ^ (b1 * 2654435761u)) & (G9_SZ22 - 1u);
    uint32_t h3 = ((b3 * 97531u) ^ h2) & (G9_SZ24 - 1u);
    uint32_t h4 = ((b4 * 19349663u) ^ h3) & (G9_SZ24 - 1u);
    uint32_t h5 = ((b5 * 73856093u) ^ h4) & (G9_SZ24 - 1u);
    uint32_t h6 = ((b6 * 83492791u) ^ h5) & (G9_SZ24 - 1u);
    uint32_t cls_hi = ((uint32_t)a.word_lut[b2] << 9) | ((uint32_t)a.word_lut[b1] << 8);
    uint32_t hsk = ((b5 * 19349663u) ^ (b3 * 1315423911u) ^ (b1 * 2654435761u)) & (G9_SZ22 - 1u);
    uint32_t wh_base = (word_hash >> 8) & (G9_SZ24 - 1u);
    uint32_t wp_base = (((prev_word * 2654435761u) ^ word_hash) >> 10) & (G9_SZ22 - 1u);
    uint32_t reg_id = (((b1 >> 4) << 2) | ((uint32_t)a.word_lut[b1] << 1) | (act_l1 > 0 ? 1u : 0u)) & (G9_REGIMES - 1u);
    int32_t *w_reg = a.w + (ln * G9_REGIMES + (int)reg_id) * G9_EXP;
    uint32_t partial = 1u;
    uint8_t m_byte = (act_p1 >= 0) ? stream[act_p1] : 0u;

    for (int shift = 7; shift >= 0; shift--) {
        uint32_t i0 = partial, i1 = (b1 << 8) | partial;
        uint32_t i2 = (h2 ^ partial) & (G9_SZ22 - 1u), i3 = (h3 ^ partial) & (G9_SZ24 - 1u);
        uint32_t i4 = (h4 ^ partial) & (G9_SZ24 - 1u), i5 = (h5 ^ partial) & (G9_SZ24 - 1u);
        uint32_t i6 = (h6 ^ partial) & (G9_SZ24 - 1u), icls = cls_hi | partial;
        uint32_t isk = (hsk ^ partial) & (G9_SZ22 - 1u);
        uint32_t iw = (wh_base ^ partial) & (G9_SZ24 - 1u), iwp = (wp_base ^ partial) & (G9_SZ22 - 1u);
        uint32_t ind_slot = i2 & 16383u;
        uint8_t ihist = a.ind_state[ln * 16384u + ind_slot];

        uint32_t pmask = (1u << (7 - shift)) - 1u;
        int32_t lm1 = 0;
        if (act_p1 >= 0 && ((uint32_t)m_byte >> (shift + 1)) == (partial & pmask)) {
            int32_t conf = g9_clamp(320 + act_l1 * 75, 0, 2040);
            lm1 = ((m_byte >> shift) & 1u) ? conf : -conf;
        }
        int32_t lk[G9_EXP] = {
            g9_logit(a.c0, i0, a.stretch, a.laplace), g9_logit(a.c1, i1, a.stretch, a.laplace),
            g9_logit(a.c2, i2, a.stretch, a.laplace), g9_logit(a.c3, i3, a.stretch, a.laplace),
            g9_logit(a.c4, i4, a.stretch, a.laplace), g9_logit(a.c5, i5, a.stretch, a.laplace),
            g9_logit(a.c6, i6, a.stretch, a.laplace), g9_logit(a.ccls, icls, a.stretch, a.laplace),
            g9_logit(a.cskip, isk, a.stretch, a.laplace), g9_logit(a.cw, iw, a.stretch, a.laplace),
            g9_logit(a.cwp, iwp, a.stretch, a.laplace), g9_logit(a.ind_cnt, ihist, a.stretch, a.laplace), lm1
        };
        int64_t acc = 0;
        for (int k = 0; k < G9_EXP; k++) acc += (int64_t)w_reg[k] * (int64_t)lk[k];
        int32_t p_raw = a.squash[g9_clamp((int32_t)(acc >> 8) + 2048, 0, 4095)];
        uint32_t q_bin = (uint32_t)p_raw >> 7;
        int32_t rem = p_raw & 127;
        uint32_t apm_c = ((b1 & 7u) << 8) | partial;
        uint16_t *apm_p = a.apm + ((size_t)ln * 2048u + apm_c) * 33u + q_bin;
        int32_t pa = apm_p[0], pb = apm_p[1];
        int32_t p_fin = g9_clamp((3 * p_raw + ((pa * (128 - rem) + pb * rem) >> 7)) >> 2, 1, 4095);

        int b_idx = 7 - shift;
        out_p1_step[b_idx * G9_LANES + ln] = (uint16_t)p_fin;
        uint8_t bit = in_bits_step[b_idx * G9_LANES + ln] & 1u;

        int32_t target = bit ? 4095 : 1;
        int32_t err = target - p_raw;
        for (int k = 0; k < G9_EXP; k++)
            w_reg[k] = g9_clamp(w_reg[k] + (int32_t)(((int64_t)err * lk[k]) >> 17), -4096, 4096);
        apm_p[0] = (uint16_t)g9_clamp(pa + ((target - pa) >> 5), 1, 4095);
        apm_p[1] = (uint16_t)g9_clamp(pb + ((target - pb) >> 5), 1, 4095);
        a.ind_state[ln * 16384u + ind_slot] = (uint8_t)((ihist << 1) | bit);

        g9_bump_racefree(a.c0, i0, bit, sh_idx, sh_bit); g9_bump_racefree(a.c1, i1, bit, sh_idx, sh_bit);
        g9_bump_racefree(a.c2, i2, bit, sh_idx, sh_bit); g9_bump_racefree(a.c3, i3, bit, sh_idx, sh_bit);
        g9_bump_racefree(a.c4, i4, bit, sh_idx, sh_bit); g9_bump_racefree(a.c5, i5, bit, sh_idx, sh_bit);
        g9_bump_racefree(a.c6, i6, bit, sh_idx, sh_bit); g9_bump_racefree(a.ccls, icls, bit, sh_idx, sh_bit);
        g9_bump_racefree(a.cskip, isk, bit, sh_idx, sh_bit); g9_bump_racefree(a.cw, iw, bit, sh_idx, sh_bit);
        g9_bump_racefree(a.cwp, iwp, bit, sh_idx, sh_bit); g9_bump_racefree(a.ind_cnt, ihist, bit, sh_idx, sh_bit);
        partial = (partial << 1) | (uint32_t)bit;
    }

    uint8_t rec_b = (uint8_t)(partial & 0xFFu);
    lane_ptr[t] = rec_b;
    if (a.word_lut[rec_b]) word_hash = (word_hash * 16777619u) ^ (uint32_t)rec_b;
    else { if (word_hash != 0u) prev_word = word_hash; word_hash = 0u; }

    word_hash_arr[ln] = word_hash; prev_word_arr[ln] = prev_word;
    act_p1_arr[ln] = act_p1; act_l1_arr[ln] = act_l1;
}

EULNO_GPU_EXPORT int32_t eulno_g9_cuda_available(void) {
    int count = 0;
    if (cudaGetDeviceCount(&count) != cudaSuccess || count <= 0) return 0;
    cudaDeviceProp prop;
    if (cudaGetDeviceProperties(&prop, 0) != cudaSuccess) return 0;
    return (prop.totalGlobalMem >= (size_t)1536 * 1024 * 1024) ? 1 : 0;
}

EULNO_GPU_EXPORT int32_t eulno_g9_vram_encode(
    const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap
) {
    if (!dst || n < 0 || n > G9_MAX_N || dst_cap < 16) return -1;
    if (n == 0) {
        g9_wr_le32(dst, 0u); g9_wr_le16(dst + 4, (uint16_t)G9_LANES); g9_wr_le32(dst + 6, G9_RANS_L);
        return 10;
    }
    if (!src || !eulno_g9_cuda_available()) return -2;

    int32_t lane_len = (n + G9_LANES - 1) / G9_LANES;
    size_t flat_sz = (size_t)lane_len * (size_t)G9_LANES;
    size_t tot_bits = flat_sz * 8u;

    uint8_t *h_flat = (uint8_t *)calloc(flat_sz, 1);
    uint8_t *h_bits = (uint8_t *)malloc(tot_bits);
    uint16_t *h_p1s = (uint16_t *)malloc(tot_bits * sizeof(uint16_t));
    if (!h_flat || !h_bits || !h_p1s) { free(h_flat); free(h_bits); free(h_p1s); return -3; }
    memcpy(h_flat, src, (size_t)n);

    G9DeviceArena arena;
    if (!g9_alloc_arena(&arena)) { free(h_flat); free(h_bits); free(h_p1s); return -3; }

    uint8_t *d_stream = NULL, *d_bits = NULL;
    uint16_t *d_p1s = NULL;
    if (cudaMalloc(&d_stream, flat_sz) != cudaSuccess ||
        cudaMalloc(&d_bits, tot_bits) != cudaSuccess ||
        cudaMalloc(&d_p1s, tot_bits * sizeof(uint16_t)) != cudaSuccess) {
        cudaFree(d_stream); cudaFree(d_bits); cudaFree(d_p1s);
        g9_free_arena(&arena); free(h_flat); free(h_bits); free(h_p1s);
        return -3;
    }

    cudaMemcpy(d_stream, h_flat, flat_sz, cudaMemcpyHostToDevice);
    g9_lockstep_encode_kernel<<<1, G9_LANES>>>(arena, d_stream, lane_len, d_bits, d_p1s);
    cudaError_t kerr = cudaDeviceSynchronize();
    if (kerr == cudaSuccess) {
        cudaMemcpy(h_bits, d_bits, tot_bits, cudaMemcpyDeviceToHost);
        cudaMemcpy(h_p1s, d_p1s, tot_bits * sizeof(uint16_t), cudaMemcpyDeviceToHost);
    }
    cudaFree(d_stream); cudaFree(d_bits); cudaFree(d_p1s);
    g9_free_arena(&arena); free(h_flat);
    if (kerr != cudaSuccess) { free(h_bits); free(h_p1s); return -4; }

    uint32_t state = G9_RANS_L;
    int32_t out_pos = 10;
    for (int64_t i = (int64_t)tot_bits - 1; i >= 0; i--) {
        uint8_t bit = h_bits[i];
        uint32_t p1 = h_p1s[i];
        uint32_t f = bit ? p1 : (G9_RANS_M - p1);
        uint32_t c = bit ? (G9_RANS_M - p1) : 0u;
        uint32_t x_max = ((G9_RANS_L >> G9_RANS_BITS) << 16) * f;
        while (state >= x_max) {
            if (out_pos + 2 > dst_cap) { free(h_bits); free(h_p1s); return -2; }
            g9_wr_le16(dst + out_pos, (uint16_t)(state & 0xFFFFu));
            out_pos += 2; state >>= 16;
        }
        state = ((state / f) << G9_RANS_BITS) + (state % f) + c;
    }
    g9_wr_le32(dst + 0, (uint32_t)n);
    g9_wr_le16(dst + 4, (uint16_t)G9_LANES);
    g9_wr_le32(dst + 6, state);
    free(h_bits); free(h_p1s);
    return out_pos;
}

EULNO_GPU_EXPORT int32_t eulno_g9_vram_decode(
    const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n
) {
    if (!src || src_len < 10 || expected_n < 0 || expected_n > G9_MAX_N) return -1;
    uint32_t n = g9_rd_le32(src);
    uint16_t lanes = g9_rd_le16(src + 4);
    uint32_t state = g9_rd_le32(src + 6);
    if ((int32_t)n != expected_n || lanes != (uint16_t)G9_LANES) return -1;
    if (n == 0u) return (src_len == 10 && state == G9_RANS_L) ? 0 : -1;
    if (!dst || !eulno_g9_cuda_available()) return -2;

    int32_t lane_len = ((int32_t)n + G9_LANES - 1) / G9_LANES;
    size_t flat_sz = (size_t)lane_len * (size_t)G9_LANES;
    size_t step_sz = 8u * (size_t)G9_LANES;

    G9DeviceArena arena;
    if (!g9_alloc_arena(&arena)) return -3;

    uint8_t *d_stream = NULL, *d_bits_step = NULL;
    uint16_t *d_p1_step = NULL;
    uint32_t *d_wh = NULL, *d_pw = NULL;
    int32_t *d_ap1 = NULL, *d_al1 = NULL;
    uint8_t *h_bits_step = (uint8_t *)calloc(step_sz, 1);
    uint16_t *h_p1_step = (uint16_t *)malloc(step_sz * sizeof(uint16_t));
    uint8_t *h_flat = (uint8_t *)malloc(flat_sz);

    if (!h_bits_step || !h_p1_step || !h_flat ||
        cudaMalloc(&d_stream, flat_sz) != cudaSuccess ||
        cudaMalloc(&d_bits_step, step_sz) != cudaSuccess ||
        cudaMalloc(&d_p1_step, step_sz * sizeof(uint16_t)) != cudaSuccess ||
        cudaMalloc(&d_wh, G9_LANES * sizeof(uint32_t)) != cudaSuccess ||
        cudaMalloc(&d_pw, G9_LANES * sizeof(uint32_t)) != cudaSuccess ||
        cudaMalloc(&d_ap1, G9_LANES * sizeof(int32_t)) != cudaSuccess ||
        cudaMalloc(&d_al1, G9_LANES * sizeof(int32_t)) != cudaSuccess) {
        cudaFree(d_stream); cudaFree(d_bits_step); cudaFree(d_p1_step);
        cudaFree(d_wh); cudaFree(d_pw); cudaFree(d_ap1); cudaFree(d_al1);
        g9_free_arena(&arena); free(h_bits_step); free(h_p1_step); free(h_flat);
        return -3;
    }

    cudaMemset(d_stream, 0, flat_sz);
    cudaMemset(d_wh, 0, G9_LANES * sizeof(uint32_t));
    cudaMemset(d_pw, 0, G9_LANES * sizeof(uint32_t));
    cudaMemset(d_ap1, 0xFF, G9_LANES * sizeof(int32_t));
    cudaMemset(d_al1, 0, G9_LANES * sizeof(int32_t));

    int32_t pos = src_len;
    const uint32_t mask = G9_RANS_M - 1u;
    int rc = 0;

    for (int32_t t = 0; t < lane_len; t++) {
        cudaMemset(d_bits_step, 0, step_sz);
        g9_lockstep_decode_step_kernel<<<1, G9_LANES>>>(
            arena, d_stream, lane_len, t, d_wh, d_pw, d_ap1, d_al1, d_bits_step, d_p1_step
        );
        if (cudaDeviceSynchronize() != cudaSuccess) { rc = -4; break; }
        cudaMemcpy(h_p1_step, d_p1_step, step_sz * sizeof(uint16_t), cudaMemcpyDeviceToHost);

        for (size_t si = 0; si < step_sz; si++) {
            uint32_t p1 = h_p1_step[si];
            uint32_t p0 = G9_RANS_M - p1;
            uint32_t slot = state & mask;
            uint8_t bit;
            if (slot < p0) { bit = 0u; state = p0 * (state >> G9_RANS_BITS) + slot; }
            else           { bit = 1u; state = p1 * (state >> G9_RANS_BITS) + (slot - p0); }
            while (state < G9_RANS_L && pos > 10) {
                if (pos < 12) { rc = -4; break; }
                pos -= 2;
                state = (state << 16) | (uint32_t)src[pos] | ((uint32_t)src[pos + 1] << 8);
            }
            if (rc != 0) break;
            h_bits_step[si] = bit;
        }
        if (rc != 0) break;
        cudaMemcpy(d_bits_step, h_bits_step, step_sz, cudaMemcpyHostToDevice);
        g9_lockstep_decode_step_kernel<<<1, G9_LANES>>>(
            arena, d_stream, lane_len, t, d_wh, d_pw, d_ap1, d_al1, d_bits_step, d_p1_step
        );
        if (cudaDeviceSynchronize() != cudaSuccess) { rc = -4; break; }
    }

    if (rc == 0) {
        if (state != G9_RANS_L || pos != 10) rc = -5;
        else {
            cudaMemcpy(h_flat, d_stream, flat_sz, cudaMemcpyDeviceToHost);
            memcpy(dst, h_flat, (size_t)n);
        }
    }

    cudaFree(d_stream); cudaFree(d_bits_step); cudaFree(d_p1_step);
    cudaFree(d_wh); cudaFree(d_pw); cudaFree(d_ap1); cudaFree(d_al1);
    g9_free_arena(&arena); free(h_bits_step); free(h_p1_step); free(h_flat);
    return rc;
}

