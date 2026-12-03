/* ==============================================================================
 * FILE:         dll/eulno_shark_turbo_zigzag.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       Gear 1 (G1_TURBO_ZIGZAG) - Stride-Order Delta & Parity Ring-ZigZag
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.0.0
 * ============================================================================== */

#include "eulno_rans.h"

EULNO_EXPORT int32_t eulno_g1_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap) {
    if (!dst || n < 0 || n > EULNO_MAX_CHUNK || dst_cap < 3) return -1;
    if (n == 0) { eulno_wr_le16(dst, 1u); dst[2] = 1u; return 3; }
    if (!src) return -1;

    uint16_t best_s = 1u;
    uint8_t best_k = 1u;
    int32_t best_z = 0;
    for (int32_t i = 0; i < n; i++) if (src[i] == 0u) best_z++;

    const int32_t strides[4] = {1, 32, 512, 1024};
    for (int si = 0; si < 4; si++) {
        int32_t s = strides[si];
        if (n <= s * 2) continue;
        int32_t z1 = 0;
        for (int32_t i = 0; i < s; i++) if (src[i] == 0u) z1++;
        for (int32_t i = s; i < n; i++) {
            int8_t d1 = (int8_t)(src[i] - src[i - s]);
            if ((uint8_t)(((int16_t)d1 << 1) ^ ((int16_t)d1 >> 7)) == 0u) z1++;
        }
        if (z1 > best_z) { best_s = (uint16_t)s; best_k = 1u; best_z = z1; }

        if (n > s * 3) {
            int32_t z2 = 0;
            for (int32_t i = 0; i < s; i++) if (src[i] == 0u) z2++;
            for (int32_t i = s; i < 2 * s; i++) if ((uint8_t)(src[i] - src[i - s]) == 0u) z2++;
            for (int32_t i = 2 * s; i < n; i++) {
                int8_t d2 = (int8_t)((int8_t)(src[i] - src[i - s]) - (int8_t)(src[i - s] - src[i - 2 * s]));
                if ((uint8_t)(((int16_t)d2 << 1) ^ ((int16_t)d2 >> 7)) == 0u) z2++;
            }
            if (z2 > best_z) { best_s = (uint16_t)s; best_k = 2u; best_z = z2; }
        }
    }

    uint8_t *res = (uint8_t *)malloc((size_t)n);
    if (!res) return -3;
    int32_t s = (int32_t)best_s;
    if (best_k == 1u && n <= s * 2) {
        memcpy(res, src, (size_t)n);
    } else if (best_k == 1u) {
        memcpy(res, src, (size_t)s);
        for (int32_t i = s; i < n; i++) {
            int8_t d1 = (int8_t)(src[i] - src[i - s]);
            res[i] = (uint8_t)(((int16_t)d1 << 1) ^ ((int16_t)d1 >> 7));
        }
    } else {
        memcpy(res, src, (size_t)s);
        for (int32_t i = s; i < 2 * s; i++) res[i] = (uint8_t)(src[i] - src[i - s]);
        for (int32_t i = 2 * s; i < n; i++) {
            int8_t d2 = (int8_t)((int8_t)(src[i] - src[i - s]) - (int8_t)(src[i - s] - src[i - 2 * s]));
            res[i] = (uint8_t)(((int16_t)d2 << 1) ^ ((int16_t)d2 >> 7));
        }
    }

    eulno_wr_le16(dst, best_s);
    dst[2] = best_k;
    int32_t rlen = eulno_rans256_enc(res, n, dst + 3, dst_cap - 3);
    free(res);
    return (rlen < 0) ? rlen : (3 + rlen);
}

EULNO_EXPORT int32_t eulno_g1_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n) {
    if (!src || src_len < 3 || expected_n < 0 || expected_n > EULNO_MAX_CHUNK) return -1;
    uint16_t s = eulno_rd_le16(src);
    uint8_t k = src[2];
    if ((s != 1u && s != 32u && s != 512u && s != 1024u) || (k != 1u && k != 2u)) return -1;
    if (expected_n == 0) return (src_len == 3) ? 0 : -1;
    if (!dst) return -1;

    if (eulno_rans256_dec(src + 3, src_len - 3, dst, expected_n) != 0) return -2;
    if (expected_n <= (int32_t)s) return 0;

    if (k == 1u) {
        for (int32_t i = (int32_t)s; i < expected_n; i++) {
            uint8_t zz = dst[i];
            uint8_t d1 = (uint8_t)((zz >> 1) ^ -(zz & 1u));
            dst[i] = (uint8_t)(dst[i - s] + d1);
        }
        return 0;
    }
    if (expected_n <= 2 * (int32_t)s) return -2;
    int8_t *d1 = (int8_t *)malloc((size_t)(expected_n - (int32_t)s));
    if (!d1) return -3;
    for (int32_t i = 0; i < (int32_t)s; i++) d1[i] = (int8_t)dst[s + i];
    for (int32_t i = (int32_t)s; i < expected_n - (int32_t)s; i++) {
        uint8_t zz = dst[s + i];
        int8_t d2 = (int8_t)((zz >> 1) ^ -(zz & 1u));
        d1[i] = (int8_t)(d1[i - s] + d2);
    }
    for (int32_t i = (int32_t)s; i < expected_n; i++) {
        dst[i] = (uint8_t)(dst[i - s] + (uint8_t)d1[i - s]);
    }
    free(d1);
    return 0;
}
