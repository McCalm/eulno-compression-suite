/* ==============================================================================
 * FILE:         dll/eulno_rans.h
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       Shared Pure-Integer Canonical rANS-256 & Ctx2-rANS Header
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.0.0
 * ============================================================================== */

#ifndef EULNO_RANS_H
#define EULNO_RANS_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define EULNO_EXPORT __declspec(dllexport)
#else
#define EULNO_EXPORT __attribute__((visibility("default")))
#endif

enum {
    EULNO_RANS_BITS  = 12u,
    EULNO_RANS_M     = 4096u,
    EULNO_RANS_L     = 65536u,
    EULNO_MAX_CHUNK  = 67108864
};

static inline uint16_t eulno_rd_le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static inline uint32_t eulno_rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline void eulno_wr_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}
static inline void eulno_wr_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static inline void eulno_norm_freqs(const uint64_t counts[256], uint16_t freqs[256]) {
    uint64_t total = 0, max_cnt = 0;
    int nz = 0, max_sym = 0;
    for (int s = 0; s < 256; s++) {
        freqs[s] = 0u;
        if (counts[s] > 0u) {
            total += counts[s]; nz++;
            if (counts[s] > max_cnt) { max_cnt = counts[s]; max_sym = s; }
        }
    }
    if (nz == 0 || total == 0u) {
        for (int s = 0; s < 256; s++) freqs[s] = (uint16_t)(EULNO_RANS_M / 256u);
        return;
    }
    int32_t sum_f = 0;
    for (int s = 0; s < 256; s++) {
        if (counts[s] > 0u) {
            uint64_t sc = (counts[s] * (uint64_t)EULNO_RANS_M) / total;
            freqs[s] = (sc < 1u) ? 1u : (uint16_t)sc;
            sum_f += (int32_t)freqs[s];
        }
    }
    int32_t diff = (int32_t)EULNO_RANS_M - sum_f;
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

static inline int32_t eulno_rans256_enc(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap) {
    if (!dst || n < 0 || n > EULNO_MAX_CHUNK || dst_cap < 4) return -1;
    if (n == 0) { eulno_wr_le32(dst, 0u); return 4; }
    if (!src || dst_cap < 552) return -1;
    uint64_t counts[256] = {0};
    for (int32_t i = 0; i < n; i++) counts[src[i]]++;
    uint16_t freqs[256], cum[257];
    eulno_norm_freqs(counts, freqs);
    cum[0] = 0u;
    for (int s = 0; s < 256; s++) cum[s + 1] = (uint16_t)(cum[s] + freqs[s]);
    memset(dst + 8, 0, 32u);
    int32_t out_pos = 40;
    for (int s = 0; s < 256; s++) {
        if (freqs[s] > 0u) {
            dst[8 + (s >> 3)] |= (uint8_t)(1u << (s & 7));
            eulno_wr_le16(dst + out_pos, freqs[s]); out_pos += 2;
        }
    }
    uint32_t state = EULNO_RANS_L;
    for (int32_t i = n - 1; i >= 0; i--) {
        uint8_t s = src[i]; uint32_t f = freqs[s], c = cum[s];
        uint32_t x_max = ((EULNO_RANS_L >> EULNO_RANS_BITS) << 16) * f;
        while (state >= x_max) {
            if (out_pos + 2 > dst_cap) return -2;
            eulno_wr_le16(dst + out_pos, (uint16_t)(state & 0xFFFFu)); out_pos += 2; state >>= 16;
        }
        state = ((state / f) << EULNO_RANS_BITS) + (state % f) + c;
    }
    eulno_wr_le32(dst + 0, (uint32_t)n); eulno_wr_le32(dst + 4, state);
    return out_pos;
}

static inline int32_t eulno_rans256_dec(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n) {
    if (!src || src_len < 4 || expected_n < 0 || expected_n > EULNO_MAX_CHUNK) return -1;
    uint32_t n = eulno_rd_le32(src);
    if ((int32_t)n != expected_n) return -1;
    if (n == 0u) return (src_len == 4) ? 0 : -1;
    if (!dst || src_len < 40) return -1;
    uint32_t state = eulno_rd_le32(src + 4), sum_f = 0;
    uint16_t freqs[256] = {0}, cum[257]; uint8_t slot2sym[EULNO_RANS_M];
    int32_t pos = 40;
    for (int s = 0; s < 256; s++) {
        if ((src[8 + (s >> 3)] >> (s & 7)) & 1u) {
            if (pos + 2 > src_len) return -2;
            uint16_t f = eulno_rd_le16(src + pos); pos += 2;
            if (f == 0u || sum_f + (uint32_t)f > EULNO_RANS_M) return -2;
            freqs[s] = f;
            for (uint32_t k = 0; k < (uint32_t)f; k++) slot2sym[sum_f + k] = (uint8_t)s;
            sum_f += (uint32_t)f;
        }
    }
    if (sum_f != EULNO_RANS_M) return -2;
    cum[0] = 0u;
    for (int s = 0; s < 256; s++) cum[s + 1] = (uint16_t)(cum[s] + freqs[s]);
    int32_t s_pos = src_len;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t slot = state & (EULNO_RANS_M - 1u); uint8_t s = slot2sym[slot];
        dst[i] = s;
        state = (uint32_t)freqs[s] * (state >> EULNO_RANS_BITS) + (slot - (uint32_t)cum[s]);
        while (state < EULNO_RANS_L && s_pos > pos) {
            if (s_pos < pos + 2) return -3;
            s_pos -= 2; state = (state << 16) | (uint32_t)src[s_pos] | ((uint32_t)src[s_pos + 1] << 8);
        }
    }
    return (state == EULNO_RANS_L && s_pos == pos) ? 0 : -4;
}

#endif
