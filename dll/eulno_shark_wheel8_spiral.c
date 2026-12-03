/* ==============================================================================
 * FILE:         dll/eulno_shark_wheel8_spiral.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       Gear 6 (G6_WHEEL8_SPIRAL) - RFC Counter-Rotating Wheel-8 Geometry
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.0.0
 * ============================================================================== */

#include "eulno_rans.h"

EULNO_EXPORT int32_t eulno_g6_encode(
    const uint8_t *src, int32_t n, int32_t phase_anchor, int32_t modulus, uint8_t *dst, int32_t dst_cap
) {
    if (!dst || n < 0 || n > EULNO_MAX_CHUNK) return -1;
    if (n == 0) return 0;
    if (!src) return -1;
    int32_t mod = (modulus > 0) ? modulus : 1;
    int32_t step = 255 / mod;
    if (step < 1) step = 1;
    int32_t mid = n / 2;
    uint8_t *tr = (uint8_t *)malloc((size_t)n);
    if (!tr) return -3;
    for (int32_t i = 0; i < mid; i++) {
        int32_t ph = ((phase_anchor + i) % mod + mod) % mod;
        tr[i] = (uint8_t)(src[i] ^ (uint8_t)(ph * step));
    }
    int32_t rlen_sub = n - mid;
    for (int32_t i = 0; i < rlen_sub; i++) {
        int32_t ph = ((phase_anchor - i) % mod + mod) % mod;
        tr[mid + i] = (uint8_t)(src[n - 1 - i] ^ (uint8_t)(ph * step));
    }
    int32_t rlen = eulno_rans256_enc(tr, n, dst, dst_cap);
    free(tr);
    return rlen;
}

EULNO_EXPORT int32_t eulno_g6_decode(
    const uint8_t *src, int32_t src_len, int32_t phase_anchor, int32_t modulus, uint8_t *dst, int32_t expected_n
) {
    if (expected_n < 0 || expected_n > EULNO_MAX_CHUNK) return -1;
    if (expected_n == 0) return (src_len == 0) ? 0 : -1;
    if (!src || !dst) return -1;
    uint8_t *tr = (uint8_t *)malloc((size_t)expected_n);
    if (!tr) return -3;
    if (eulno_rans256_dec(src, src_len, tr, expected_n) != 0) { free(tr); return -2; }
    int32_t mod = (modulus > 0) ? modulus : 1;
    int32_t step = 255 / mod;
    if (step < 1) step = 1;
    int32_t mid = expected_n / 2;
    for (int32_t i = 0; i < mid; i++) {
        int32_t ph = ((phase_anchor + i) % mod + mod) % mod;
        dst[i] = (uint8_t)(tr[i] ^ (uint8_t)(ph * step));
    }
    int32_t rlen_sub = expected_n - mid;
    for (int32_t i = 0; i < rlen_sub; i++) {
        int32_t ph = ((phase_anchor - i) % mod + mod) % mod;
        dst[expected_n - 1 - i] = (uint8_t)(tr[mid + i] ^ (uint8_t)(ph * step));
    }
    free(tr);
    return 0;
}
