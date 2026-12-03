/* ==============================================================================
 * FILE:         dll/eulno_shark_nibble_transpose.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       Gear 2 (G2_NIBBLE_TRANSPOSE) - 16x64 Hex-Nibble Column Transposition
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.0.0
 * ============================================================================== */

#include "eulno_rans.h"

EULNO_EXPORT int32_t eulno_g2_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap) {
    if (!dst || n < 0 || n > EULNO_MAX_CHUNK) return -1;
    if (n == 0) return 0;
    if (!src) return -1;

    uint8_t *buf = (uint8_t *)malloc((size_t)n);
    if (!buf) return -3;
    int32_t blocks = n / 1024;
    int32_t half = blocks * 512;
    uint8_t *hi_p = buf;
    uint8_t *lo_p = buf + half;

    for (int32_t b = 0; b < blocks; b++) {
        const uint8_t *blk = src + b * 1024;
        uint8_t *hb = hi_p + b * 512;
        uint8_t *lb = lo_p + b * 512;
        for (int c = 0; c < 16; c++) {
            for (int r = 0; r < 32; r++) {
                uint8_t b0 = blk[(r * 2) * 16 + c];
                uint8_t b1 = blk[(r * 2 + 1) * 16 + c];
                hb[c * 32 + r] = (uint8_t)((b0 & 0xF0u) | (b1 >> 4));
                lb[c * 32 + r] = (uint8_t)(((b0 & 0x0Fu) << 4) | (b1 & 0x0Fu));
            }
        }
    }
    int32_t rem = n - blocks * 1024;
    if (rem > 0) memcpy(buf + 2 * half, src + blocks * 1024, (size_t)rem);

    int32_t rlen = eulno_rans256_enc(buf, n, dst, dst_cap);
    free(buf);
    return rlen;
}

EULNO_EXPORT int32_t eulno_g2_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n) {
    if (expected_n < 0 || expected_n > EULNO_MAX_CHUNK) return -1;
    if (expected_n == 0) return (src_len == 0) ? 0 : -1;
    if (!src || !dst) return -1;

    uint8_t *buf = (uint8_t *)malloc((size_t)expected_n);
    if (!buf) return -3;
    if (eulno_rans256_dec(src, src_len, buf, expected_n) != 0) { free(buf); return -2; }

    int32_t blocks = expected_n / 1024;
    int32_t half = blocks * 512;
    const uint8_t *hi_p = buf;
    const uint8_t *lo_p = buf + half;

    for (int32_t b = 0; b < blocks; b++) {
        uint8_t *blk = dst + b * 1024;
        const uint8_t *hb = hi_p + b * 512;
        const uint8_t *lb = lo_p + b * 512;
        for (int c = 0; c < 16; c++) {
            for (int r = 0; r < 32; r++) {
                uint8_t h = hb[c * 32 + r];
                uint8_t l = lb[c * 32 + r];
                blk[(r * 2) * 16 + c]     = (uint8_t)((h & 0xF0u) | (l >> 4));
                blk[(r * 2 + 1) * 16 + c] = (uint8_t)(((h & 0x0Fu) << 4) | (l & 0x0Fu));
            }
        }
    }
    int32_t rem = expected_n - blocks * 1024;
    if (rem > 0) memcpy(dst + blocks * 1024, buf + 2 * half, (size_t)rem);
    free(buf);
    return 0;
}
