/* ==============================================================================
 * FILE:         dll/shark_math.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * CODENAME:     EULNO
 * PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
 * MODULE:       Pure-Integer (Z/256Z) 23 Bijective Geometry/Algebra Operators & 36 Sensors
 * VERSION:      v2.0.0-beta
 * DATE:         2026-12-21 21:23
 *
 * DESCRIPTION:  100% deterministic, patent-free, pure-integer (0 float) C99 library.
 *               Implements 23 bijective operators (OP_00..OP_22) aligned with REF_INDEX.md
 *               (zero squares, zero cubes: T_22=253, Te_14=560, adaptive cylinder helix)
 *               with 32-KiB L1 cache-blocked fusion, sensors, and Q16 pyramid training.
 * ============================================================================== */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(_WIN32) || defined(__CYGWIN__)
#  define SHARK_MATH_API __declspec(dllexport)
#else
#  define SHARK_MATH_API __attribute__((visibility("default")))
#endif

enum {
    OP_00_RAW_IDENT_0D_RW00_REF_01_01_01           = 0,
    OP_01_STRUCT_CURV1_S1_1D_RW12_REF_02_01_01     = 1,
    OP_02_BINARY_CURV1_S4_1D_RW12_REF_02_01_02     = 2,
    OP_03_BINARY_CURV1_S8_1D_RW12_REF_02_01_03     = 3,
    OP_04_TENSOR_CURV2_S1_1D_RW13_REF_02_02_01     = 4,
    OP_05_TENSOR_CURV2_S4_1D_RW13_REF_02_02_02     = 5,
    OP_06_STRUCT_ZIGZAG_S1_1D_RW12_REF_02_03_01    = 6,
    OP_07_BINARY_XOR_S4_1D_RW11_REF_01_02_01       = 7,
    OP_08_BINARY_XOR_S8_1D_RW11_REF_01_02_02       = 8,
    OP_09_TENSOR_GRAY_ROT3_1D_RW11_REF_04_01_01    = 9,
    OP_10_TENSOR_HAAR_INT8_1D_RW11_REF_02_04_01    = 10,
    OP_11_BINARY_E8E9_RING_1D_RW22_REF_05_01_01    = 11,
    OP_12_TENSOR_IEEE754_FOLD_1D_RW11_REF_04_02_01 = 12,
    OP_13_TENSOR_SIMPLEX_TRI_2D_RW22_REF_03_01_01  = 13,
    OP_14_TENSOR_TETRA_GRAD_3D_RW33_REF_03_02_01   = 14,
    OP_15_STRUCT_HELIX_CYL_3D_RW22_REF_03_03_01    = 15,
    OP_16_TENSOR_BITPLANE_Q8_8D_RW11_REF_04_03_01  = 16,
    OP_17_STRUCT_NIBBLE_Z16_1D_RW11_REF_04_04_01   = 17,
    OP_18_TEXT_AFFINE_Z256_1D_RW11_REF_01_03_01    = 18,
    OP_19_TEXT_MTF_256_1D_RW33_REF_05_02_01        = 19,
    OP_20_STRUCT_COPRIME_PERM_1D_RW22_REF_05_03_01 = 20,
    OP_21_TENSOR_PHASE_S4_1D_RW12_REF_02_05_01     = 21,
    OP_22_STRUCT_HOLOSPLIT_MTF_2D_RW22_REF_05_04_01 = 22
};

/* REF_01_01_01: OP_00 Identity */
static void op_00_raw_ident_0d_rw00_ref_01_01_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    if (len > 0u && dst != src) memcpy(dst, src, len);
}
static void op_00_raw_ident_0d_rw00_ref_01_01_01_inv(const uint8_t *src, uint8_t *dst, size_t len) {
    if (len > 0u && dst != src) memcpy(dst, src, len);
}

/* REF_02_01_01 .. REF_02_01_03: OP_01, OP_02, OP_03 First-Order Curvature */
static void op_curv1_stride_fwd(const uint8_t *src, uint8_t *dst, size_t len, size_t stride) {
    size_t i;
    if (len == 0u) return;
    if (stride == 0u || len <= stride) { if (dst != src) memcpy(dst, src, len); return; }
    for (i = 0u; i < stride; ++i) dst[i] = src[i];
    for (i = stride; i < len; ++i) dst[i] = (uint8_t)(src[i] - src[i - stride]);
}
static void op_curv1_stride_inv(const uint8_t *src, uint8_t *dst, size_t len, size_t stride) {
    size_t i;
    if (len == 0u) return;
    if (stride == 0u || len <= stride) { if (dst != src) memcpy(dst, src, len); return; }
    for (i = 0u; i < stride; ++i) dst[i] = src[i];
    for (i = stride; i < len; ++i) dst[i] = (uint8_t)(src[i] + dst[i - stride]);
}
static void op_01_struct_curv1_s1_1d_rw12_ref_02_01_01_fwd(const uint8_t *s, uint8_t *d, size_t n) { op_curv1_stride_fwd(s, d, n, 1u); }
static void op_01_struct_curv1_s1_1d_rw12_ref_02_01_01_inv(const uint8_t *s, uint8_t *d, size_t n) { op_curv1_stride_inv(s, d, n, 1u); }
static void op_02_binary_curv1_s4_1d_rw12_ref_02_01_02_fwd(const uint8_t *s, uint8_t *d, size_t n) { op_curv1_stride_fwd(s, d, n, 4u); }
static void op_02_binary_curv1_s4_1d_rw12_ref_02_01_02_inv(const uint8_t *s, uint8_t *d, size_t n) { op_curv1_stride_inv(s, d, n, 4u); }
static void op_03_binary_curv1_s8_1d_rw12_ref_02_01_03_fwd(const uint8_t *s, uint8_t *d, size_t n) { op_curv1_stride_fwd(s, d, n, 8u); }
static void op_03_binary_curv1_s8_1d_rw12_ref_02_01_03_inv(const uint8_t *s, uint8_t *d, size_t n) { op_curv1_stride_inv(s, d, n, 8u); }
/* REF_02_02_01 .. REF_02_02_02: OP_04, OP_05 Second-Order Curvature */
static void op_curv2_stride_fwd(const uint8_t *src, uint8_t *dst, size_t len, size_t stride) {
    size_t i, s2 = stride * 2u;
    if (len == 0u) return;
    if (stride == 0u || len <= s2) { if (dst != src) memcpy(dst, src, len); return; }
    for (i = 0u; i < s2; ++i) dst[i] = src[i];
    for (i = s2; i < len; ++i) dst[i] = (uint8_t)(src[i] - (uint8_t)(2u * src[i - stride]) + src[i - s2]);
}
static void op_curv2_stride_inv(const uint8_t *src, uint8_t *dst, size_t len, size_t stride) {
    size_t i, s2 = stride * 2u;
    if (len == 0u) return;
    if (stride == 0u || len <= s2) { if (dst != src) memcpy(dst, src, len); return; }
    for (i = 0u; i < s2; ++i) dst[i] = src[i];
    for (i = s2; i < len; ++i) dst[i] = (uint8_t)(src[i] + (uint8_t)(2u * dst[i - stride]) - dst[i - s2]);
}
static void op_04_tensor_curv2_s1_1d_rw13_ref_02_02_01_fwd(const uint8_t *s, uint8_t *d, size_t n) { op_curv2_stride_fwd(s, d, n, 1u); }
static void op_04_tensor_curv2_s1_1d_rw13_ref_02_02_01_inv(const uint8_t *s, uint8_t *d, size_t n) { op_curv2_stride_inv(s, d, n, 1u); }
static void op_05_tensor_curv2_s4_1d_rw13_ref_02_02_02_fwd(const uint8_t *s, uint8_t *d, size_t n) { op_curv2_stride_fwd(s, d, n, 4u); }
static void op_05_tensor_curv2_s4_1d_rw13_ref_02_02_02_inv(const uint8_t *s, uint8_t *d, size_t n) { op_curv2_stride_inv(s, d, n, 4u); }

/* REF_02_03_01: OP_06 Signed ZigZag Curvature (portable C99 two's-complement) */
static void op_06_struct_zigzag_s1_1d_rw12_ref_02_03_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t i;
    if (len == 0u) return;
    dst[0] = src[0];
    for (i = 1u; i < len; ++i) {
        int8_t d = (int8_t)(src[i] - src[i - 1u]);
        uint8_t ud = (uint8_t)d;
        uint8_t sign_mask = (d < 0) ? 0xFFu : 0x00u;
        dst[i] = (uint8_t)((ud << 1u) ^ sign_mask);
    }
}
static void op_06_struct_zigzag_s1_1d_rw12_ref_02_03_01_inv(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t i;
    if (len == 0u) return;
    dst[0] = src[0];
    for (i = 1u; i < len; ++i) {
        uint8_t z = src[i];
        uint8_t sign_mask = ((z & 1u) != 0u) ? 0xFFu : 0x00u;
        uint8_t ud = (uint8_t)((z >> 1u) ^ sign_mask);
        dst[i] = (uint8_t)(dst[i - 1u] + ud);
    }
}

/* REF_01_02_01 .. REF_01_02_02: OP_07, OP_08 GF(2) XOR Stride */
static void op_xor_stride_fwd(const uint8_t *src, uint8_t *dst, size_t len, size_t stride) {
    size_t i;
    if (len == 0u) return;
    if (stride == 0u || len <= stride) { if (dst != src) memcpy(dst, src, len); return; }
    for (i = 0u; i < stride; ++i) dst[i] = src[i];
    for (i = stride; i < len; ++i) dst[i] = (uint8_t)(src[i] ^ src[i - stride]);
}
static void op_xor_stride_inv(const uint8_t *src, uint8_t *dst, size_t len, size_t stride) {
    size_t i;
    if (len == 0u) return;
    if (stride == 0u || len <= stride) { if (dst != src) memcpy(dst, src, len); return; }
    for (i = 0u; i < stride; ++i) dst[i] = src[i];
    for (i = stride; i < len; ++i) dst[i] = (uint8_t)(src[i] ^ dst[i - stride]);
}
static void op_07_binary_xor_s4_1d_rw11_ref_01_02_01_fwd(const uint8_t *s, uint8_t *d, size_t n) { op_xor_stride_fwd(s, d, n, 4u); }
static void op_07_binary_xor_s4_1d_rw11_ref_01_02_01_inv(const uint8_t *s, uint8_t *d, size_t n) { op_xor_stride_inv(s, d, n, 4u); }
static void op_08_binary_xor_s8_1d_rw11_ref_01_02_02_fwd(const uint8_t *s, uint8_t *d, size_t n) { op_xor_stride_fwd(s, d, n, 8u); }
static void op_08_binary_xor_s8_1d_rw11_ref_01_02_02_inv(const uint8_t *s, uint8_t *d, size_t n) { op_xor_stride_inv(s, d, n, 8u); }

/* REF_04_01_01: OP_09 Gray-Code + Cyclic 3-Bit Left Rotation */
static void op_09_tensor_gray_rot3_1d_rw11_ref_04_01_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t i;
    for (i = 0u; i < len; ++i) {
        uint8_t g = (uint8_t)(src[i] ^ (src[i] >> 1u));
        dst[i] = (uint8_t)((g << 3u) | (g >> 5u));
    }
}
static void op_09_tensor_gray_rot3_1d_rw11_ref_04_01_01_inv(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t i;
    for (i = 0u; i < len; ++i) {
        uint8_t g = (uint8_t)((src[i] >> 3u) | (src[i] << 5u));
        g ^= (uint8_t)(g >> 1u);
        g ^= (uint8_t)(g >> 2u);
        g ^= (uint8_t)(g >> 4u);
        dst[i] = g;
    }
}

/* REF_02_04_01: OP_10 Lossless Integer Haar Wavelet Lifting */
static void op_10_tensor_haar_int8_1d_rw11_ref_02_04_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t pairs = len / 2u, i;
    if (len == 0u) return;
    for (i = 0u; i < pairs; ++i) {
        uint8_t even = src[2u * i], odd = src[2u * i + 1u];
        int8_t d = (int8_t)(odd - even);
        int half_d = (d >= 0) ? ((int)d >> 1) : -((-(int)d + 1) >> 1);
        dst[i] = (uint8_t)(even + (uint8_t)half_d);
        dst[pairs + i] = (uint8_t)d;
    }
    if ((len & 1u) != 0u) dst[len - 1u] = src[len - 1u];
}
static void op_10_tensor_haar_int8_1d_rw11_ref_02_04_01_inv(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t pairs = len / 2u, i;
    if (len == 0u) return;
    for (i = 0u; i < pairs; ++i) {
        uint8_t s = src[i];
        int8_t d = (int8_t)src[pairs + i];
        int half_d = (d >= 0) ? ((int)d >> 1) : -((-(int)d + 1) >> 1);
        uint8_t even = (uint8_t)(s - (uint8_t)half_d);
        dst[2u * i] = even;
        dst[2u * i + 1u] = (uint8_t)(even + (uint8_t)d);
    }
    if ((len & 1u) != 0u) dst[len - 1u] = src[len - 1u];
}
/* REF_05_01_01: OP_11 Bijective x86-64 E8/E9 Ring */
static void op_11_binary_e8e9_ring_1d_rw22_ref_05_01_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t i = 0u;
    if (len == 0u) return;
    while (i < len) {
        uint8_t b = src[i];
        dst[i] = b;
        if ((b == 0xE8u || b == 0xE9u) && (i + 4u < len)) {
            uint32_t v = (uint32_t)src[i + 1u] | ((uint32_t)src[i + 2u] << 8u) |
                         ((uint32_t)src[i + 3u] << 16u) | ((uint32_t)src[i + 4u] << 24u);
            v += (uint32_t)i;
            dst[i + 1u] = (uint8_t)(v & 0xFFu); dst[i + 2u] = (uint8_t)((v >> 8u) & 0xFFu);
            dst[i + 3u] = (uint8_t)((v >> 16u) & 0xFFu); dst[i + 4u] = (uint8_t)((v >> 24u) & 0xFFu);
            i += 5u;
        } else { i += 1u; }
    }
}
static void op_11_binary_e8e9_ring_1d_rw22_ref_05_01_01_inv(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t i = 0u;
    if (len == 0u) return;
    while (i < len) {
        uint8_t b = src[i];
        dst[i] = b;
        if ((b == 0xE8u || b == 0xE9u) && (i + 4u < len)) {
            uint32_t v = (uint32_t)src[i + 1u] | ((uint32_t)src[i + 2u] << 8u) |
                         ((uint32_t)src[i + 3u] << 16u) | ((uint32_t)src[i + 4u] << 24u);
            v -= (uint32_t)i;
            dst[i + 1u] = (uint8_t)(v & 0xFFu); dst[i + 2u] = (uint8_t)((v >> 8u) & 0xFFu);
            dst[i + 3u] = (uint8_t)((v >> 16u) & 0xFFu); dst[i + 4u] = (uint8_t)((v >> 24u) & 0xFFu);
            i += 5u;
        } else { i += 1u; }
    }
}

/* REF_04_02_01: OP_12 Self-Inverse IEEE-754 Sign-Magnitude Folding */
static void op_12_tensor_ieee754_fold_1d_rw11_ref_04_02_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t words = len / 4u, w;
    for (w = 0u; w < words; ++w) {
        size_t o = w * 4u;
        if ((src[o + 3u] & 0x80u) != 0u) {
            dst[o + 0u] = (uint8_t)(src[o + 0u] ^ 0xFFu); dst[o + 1u] = (uint8_t)(src[o + 1u] ^ 0xFFu);
            dst[o + 2u] = (uint8_t)(src[o + 2u] ^ 0xFFu); dst[o + 3u] = (uint8_t)(src[o + 3u] ^ 0x7Fu);
        } else {
            dst[o + 0u] = src[o + 0u]; dst[o + 1u] = src[o + 1u];
            dst[o + 2u] = src[o + 2u]; dst[o + 3u] = src[o + 3u];
        }
    }
    for (w = words * 4u; w < len; ++w) dst[w] = src[w];
}
static void op_12_tensor_ieee754_fold_1d_rw11_ref_04_02_01_inv(const uint8_t *s, uint8_t *d, size_t n) {
    op_12_tensor_ieee754_fold_1d_rw11_ref_04_02_01_fwd(s, d, n);
}

/* REF_03_01_01: OP_13 2D Triangular Simplex Predictor (T_22 = 253 B, zero squares) */
static void op_13_tensor_simplex_tri_2d_rw22_ref_03_01_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t tiles = len / 253u, t;
    for (t = 0u; t < tiles; ++t) {
        const uint8_t *sp = src + t * 253u;
        uint8_t *dp = dst + t * 253u;
        size_t row, col, idx = 0u, prev_start = 0u;
        for (row = 1u; row <= 22u; ++row) {
            for (col = 0u; col < row; ++col) {
                uint32_t pred = 0u, cnt = 0u;
                if (col > 0u) { pred += sp[idx - 1u]; cnt++; }
                if (row > 1u && col > 0u) { pred += sp[prev_start + col - 1u]; cnt++; }
                if (row > 1u && col + 1u < row) { pred += sp[prev_start + col]; cnt++; }
                dp[idx] = (cnt > 0u) ? (uint8_t)(sp[idx] - (uint8_t)(pred / cnt)) : sp[idx];
                idx++;
            }
            prev_start = idx - row;
        }
    }
    for (t = tiles * 253u; t < len; ++t) dst[t] = src[t];
}
static void op_13_tensor_simplex_tri_2d_rw22_ref_03_01_01_inv(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t tiles = len / 253u, t;
    for (t = 0u; t < tiles; ++t) {
        const uint8_t *sp = src + t * 253u;
        uint8_t *dp = dst + t * 253u;
        size_t row, col, idx = 0u, prev_start = 0u;
        for (row = 1u; row <= 22u; ++row) {
            for (col = 0u; col < row; ++col) {
                uint32_t pred = 0u, cnt = 0u;
                if (col > 0u) { pred += dp[idx - 1u]; cnt++; }
                if (row > 1u && col > 0u) { pred += dp[prev_start + col - 1u]; cnt++; }
                if (row > 1u && col + 1u < row) { pred += dp[prev_start + col]; cnt++; }
                dp[idx] = (cnt > 0u) ? (uint8_t)(sp[idx] + (uint8_t)(pred / cnt)) : sp[idx];
                idx++;
            }
            prev_start = idx - row;
        }
    }
    for (t = tiles * 253u; t < len; ++t) dst[t] = src[t];
}
/* REF_03_02_01: OP_14 Edge-Directed 3D-Tetrahedron Predictor (Te_14 = 560 B, zero cubes) + MTF-16 */
static uint8_t mtf16_reg_step_fwd(uint64_t *reg_lut, uint8_t sym) {
    uint64_t lut = *reg_lut;
    uint8_t r;
    for (r = 0u; r < 16u; ++r) {
        if (((lut >> (r * 4u)) & 0x0Fu) == sym) break;
    }
    if (r > 0u) {
        uint64_t low_mask = (1ULL << (r * 4u)) - 1ULL;
        uint64_t high_part = (r == 15u) ? 0ULL : (lut & ~((1ULL << ((r + 1u) * 4u)) - 1ULL));
        *reg_lut = high_part | ((lut & low_mask) << 4u) | (uint64_t)sym;
    }
    return r;
}
static uint8_t mtf16_reg_step_inv(uint64_t *reg_lut, uint8_t rank) {
    uint64_t lut = *reg_lut;
    uint8_t sym = (uint8_t)((lut >> (rank * 4u)) & 0x0Fu);
    if (rank > 0u) {
        uint64_t low_mask = (1ULL << (rank * 4u)) - 1ULL;
        uint64_t high_part = (rank == 15u) ? 0ULL : (lut & ~((1ULL << ((rank + 1u) * 4u)) - 1ULL));
        *reg_lut = high_part | ((lut & low_mask) << 4u) | (uint64_t)sym;
    }
    return sym;
}
static void op_14_tensor_tetra_grad_3d_rw33_ref_03_02_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t tetras = len / 560u, b;
    uint64_t mtf_reg = 0xFEDCBA9876543210ULL;
    for (b = 0u; b < tetras; ++b) {
        const uint8_t *sp = src + b * 560u;
        uint8_t *dp = dst + b * 560u;
        size_t layer, r, c, idx = 0u, prev_layer_off = 0u;
        for (layer = 1u; layer <= 14u; ++layer) {
            size_t layer_sz = (layer * (layer + 1u)) / 2u, row_off = 0u;
            for (r = 1u; r <= layer; ++r) {
                for (c = 0u; c < r; ++c) {
                    int vx = (c > 0u) ? (int)sp[idx - 1u] : -1;
                    int vy = (r > 1u && c > 0u) ? (int)sp[idx - r] : -1;
                    int vz = (layer > 1u && r < layer && c < r) ? (int)sp[prev_layer_off + row_off + c] : -1;
                    uint8_t pred = 0u;
                    if (vx >= 0 && vy >= 0 && vz >= 0) {
                        int dxy = vx - vy; if (dxy < 0) dxy = -dxy;
                        int dxz = vx - vz; if (dxz < 0) dxz = -dxz;
                        int dyz = vy - vz; if (dyz < 0) dyz = -dyz;
                        pred = (uint8_t)((dxy <= dxz && dxy <= dyz) ? vx : ((dxz <= dyz) ? vz : vy));
                    } else if (vx >= 0) pred = (uint8_t)vx;
                    else if (vy >= 0) pred = (uint8_t)vy;
                    else if (vz >= 0) pred = (uint8_t)vz;
                    uint8_t res = (uint8_t)(sp[idx] - pred);
                    uint8_t hi = mtf16_reg_step_fwd(&mtf_reg, (uint8_t)(res >> 4u));
                    uint8_t lo = mtf16_reg_step_fwd(&mtf_reg, (uint8_t)(res & 0x0Fu));
                    dp[idx] = (uint8_t)((hi << 4u) | lo);
                    idx++;
                }
                row_off += r;
            }
            prev_layer_off = idx - layer_sz;
        }
    }
    for (b = tetras * 560u; b < len; ++b) dst[b] = src[b];
}
static void op_14_tensor_tetra_grad_3d_rw33_ref_03_02_01_inv(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t tetras = len / 560u, b;
    uint64_t mtf_reg = 0xFEDCBA9876543210ULL;
    for (b = 0u; b < tetras; ++b) {
        const uint8_t *sp = src + b * 560u;
        uint8_t *dp = dst + b * 560u;
        size_t layer, r, c, idx = 0u, prev_layer_off = 0u;
        for (layer = 1u; layer <= 14u; ++layer) {
            size_t layer_sz = (layer * (layer + 1u)) / 2u, row_off = 0u;
            for (r = 1u; r <= layer; ++r) {
                for (c = 0u; c < r; ++c) {
                    int vx = (c > 0u) ? (int)dp[idx - 1u] : -1;
                    int vy = (r > 1u && c > 0u) ? (int)dp[idx - r] : -1;
                    int vz = (layer > 1u && r < layer && c < r) ? (int)dp[prev_layer_off + row_off + c] : -1;
                    uint8_t pred = 0u;
                    if (vx >= 0 && vy >= 0 && vz >= 0) {
                        int dxy = vx - vy; if (dxy < 0) dxy = -dxy;
                        int dxz = vx - vz; if (dxz < 0) dxz = -dxz;
                        int dyz = vy - vz; if (dyz < 0) dyz = -dyz;
                        pred = (uint8_t)((dxy <= dxz && dxy <= dyz) ? vx : ((dxz <= dyz) ? vz : vy));
                    } else if (vx >= 0) pred = (uint8_t)vx;
                    else if (vy >= 0) pred = (uint8_t)vy;
                    else if (vz >= 0) pred = (uint8_t)vz;
                    uint8_t hi = mtf16_reg_step_inv(&mtf_reg, (uint8_t)(sp[idx] >> 4u));
                    uint8_t lo = mtf16_reg_step_inv(&mtf_reg, (uint8_t)(sp[idx] & 0x0Fu));
                    dp[idx] = (uint8_t)(pred + (uint8_t)((hi << 4u) | lo));
                    idx++;
                }
                row_off += r;
            }
            prev_layer_off = idx - layer_sz;
        }
    }
    for (b = tetras * 560u; b < len; ++b) dst[b] = src[b];
}

/* REF_03_03_01: OP_15 Zero-Overhead Adaptive Cylinder Helix Predictor M in {3,6,8,9,12} */
static size_t detect_helix_anchor_m(const uint8_t *anchor_16) {
    static const size_t cands[5] = {3u, 6u, 8u, 9u, 12u};
    size_t best_m = 8u, best_z = 0u, k, i;
    for (k = 0u; k < 5u; ++k) {
        size_t m = cands[k], z = 0u;
        for (i = m + 1u; i < 16u; ++i) {
            if (anchor_16[i] == (uint8_t)(anchor_16[i - m] + anchor_16[i - 1u] - anchor_16[i - m - 1u])) z++;
        }
        if (z > best_z) { best_z = z; best_m = m; }
    }
    return best_m;
}
static void op_15_struct_helix_cyl_3d_rw22_ref_03_03_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t best_m, i;
    if (len <= 16u) { if (dst != src && len > 0u) memcpy(dst, src, len); return; }
    best_m = detect_helix_anchor_m(src);
    for (i = 0u; i < 16u; ++i) dst[i] = src[i];
    for (i = 16u; i < len; ++i) dst[i] = (uint8_t)(src[i] - (uint8_t)(src[i - best_m] + src[i - 1u] - src[i - best_m - 1u]));
}
static void op_15_struct_helix_cyl_3d_rw22_ref_03_03_01_inv(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t best_m, i;
    if (len <= 16u) { if (dst != src && len > 0u) memcpy(dst, src, len); return; }
    best_m = detect_helix_anchor_m(src);
    for (i = 0u; i < 16u; ++i) dst[i] = src[i];
    for (i = 16u; i < len; ++i) dst[i] = (uint8_t)((uint8_t)(dst[i - best_m] + dst[i - 1u] - dst[i - best_m - 1u]) + src[i]);
}
/* REF_04_03_01: OP_16 Orthogonal 8-Bit-Plane Projection Q8 */
static void op_16_tensor_bitplane_q8_8d_rw11_ref_04_03_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t blocks = len / 8u, b, k, j;
    for (b = 0u; b < blocks; ++b) {
        const uint8_t *sp = src + b * 8u;
        uint8_t *dp = dst + b * 8u;
        for (k = 0u; k < 8u; ++k) {
            uint8_t out_b = 0u;
            for (j = 0u; j < 8u; ++j) out_b |= (uint8_t)(((sp[j] >> k) & 1u) << j);
            dp[k] = out_b;
        }
    }
    for (b = blocks * 8u; b < len; ++b) dst[b] = src[b];
}
static void op_16_tensor_bitplane_q8_8d_rw11_ref_04_03_01_inv(const uint8_t *s, uint8_t *d, size_t n) {
    op_16_tensor_bitplane_q8_8d_rw11_ref_04_03_01_fwd(s, d, n);
}

/* REF_04_04_01: OP_17 Z/16Z High/Low Nibble Separation */
static void op_17_struct_nibble_z16_1d_rw11_ref_04_04_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t pairs = len / 2u, i;
    uint8_t prev_hi = 0u, prev_lo = 0u;
    for (i = 0u; i < pairs; ++i) {
        uint8_t h0 = (uint8_t)(src[2u * i] >> 4u), h1 = (uint8_t)(src[2u * i + 1u] >> 4u);
        uint8_t l0 = (uint8_t)(src[2u * i] & 0x0Fu), l1 = (uint8_t)(src[2u * i + 1u] & 0x0Fu);
        dst[i] = (uint8_t)((((h0 - prev_hi) & 0x0Fu) << 4u) | ((h1 - h0) & 0x0Fu));
        dst[pairs + i] = (uint8_t)((((l0 - prev_lo) & 0x0Fu) << 4u) | ((l1 - l0) & 0x0Fu));
        prev_hi = h1; prev_lo = l1;
    }
    if ((len & 1u) != 0u) dst[len - 1u] = src[len - 1u];
}
static void op_17_struct_nibble_z16_1d_rw11_ref_04_04_01_inv(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t pairs = len / 2u, i;
    uint8_t prev_hi = 0u, prev_lo = 0u;
    for (i = 0u; i < pairs; ++i) {
        uint8_t bh = src[i], bl = src[pairs + i];
        uint8_t h0 = (uint8_t)((prev_hi + (bh >> 4u)) & 0x0Fu), h1 = (uint8_t)((h0 + (bh & 0x0Fu)) & 0x0Fu);
        uint8_t l0 = (uint8_t)((prev_lo + (bl >> 4u)) & 0x0Fu), l1 = (uint8_t)((l0 + (bl & 0x0Fu)) & 0x0Fu);
        dst[2u * i] = (uint8_t)((h0 << 4u) | l0); dst[2u * i + 1u] = (uint8_t)((h1 << 4u) | l1);
        prev_hi = h1; prev_lo = l1;
    }
    if ((len & 1u) != 0u) dst[len - 1u] = src[len - 1u];
}

/* REF_01_03_01: OP_18 Affine Residue Ring Bijection (137*x + 43) mod 256 (inv: 185*(y - 43) mod 256) */
static void op_18_text_affine_z256_1d_rw11_ref_01_03_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t i;
    for (i = 0u; i < len; ++i) dst[i] = (uint8_t)(137u * src[i] + 43u);
}
static void op_18_text_affine_z256_1d_rw11_ref_01_03_01_inv(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t i;
    for (i = 0u; i < len; ++i) dst[i] = (uint8_t)(185u * (uint8_t)(src[i] - 43u));
}

/* REF_05_02_01: OP_19 Sliding 256-Symbol Move-To-Front */
static void op_19_text_mtf_256_1d_rw33_ref_05_02_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    uint8_t tbl[256];
    size_t i, r;
    for (r = 0u; r < 256u; ++r) tbl[r] = (uint8_t)r;
    for (i = 0u; i < len; ++i) {
        uint8_t sym = src[i];
        for (r = 0u; r < 256u; ++r) { if (tbl[r] == sym) break; }
        dst[i] = (uint8_t)r;
        if (r > 0u) { memmove(&tbl[1], &tbl[0], r); tbl[0] = sym; }
    }
}
static void op_19_text_mtf_256_1d_rw33_ref_05_02_01_inv(const uint8_t *src, uint8_t *dst, size_t len) {
    uint8_t tbl[256];
    size_t i, r;
    for (r = 0u; r < 256u; ++r) tbl[r] = (uint8_t)r;
    for (i = 0u; i < len; ++i) {
        r = (size_t)src[i];
        uint8_t sym = tbl[r];
        dst[i] = sym;
        if (r > 0u) { memmove(&tbl[1], &tbl[0], r); tbl[0] = sym; }
    }
}

/* REF_05_03_01: OP_20 Coprime Prime-Stride Permutation on 251-Byte Blocks */
static void op_20_struct_coprime_perm_1d_rw22_ref_05_03_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t blks = len / 251u, b, k;
    for (b = 0u; b < blks; ++b) {
        const uint8_t *sp = src + b * 251u;
        uint8_t *dp = dst + b * 251u;
        for (k = 0u; k < 251u; ++k) dp[k] = sp[(k * 73u) % 251u];
    }
    for (b = blks * 251u; b < len; ++b) dst[b] = src[b];
}
static void op_20_struct_coprime_perm_1d_rw22_ref_05_03_01_inv(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t blks = len / 251u, b, k;
    for (b = 0u; b < blks; ++b) {
        const uint8_t *sp = src + b * 251u;
        uint8_t *dp = dst + b * 251u;
        for (k = 0u; k < 251u; ++k) dp[(k * 73u) % 251u] = sp[k];
    }
    for (b = blks * 251u; b < len; ++b) dst[b] = src[b];
}

/* REF_02_05_01: OP_21 Phase-Aligned 4-Byte Stride Curvature */
static size_t detect_phase_anchor_s4(const uint8_t *anchor_16) {
    size_t ph, best_ph = 0u, best_z = 0u, i;
    for (ph = 0u; ph < 4u; ++ph) {
        size_t z = 0u;
        for (i = ph + 4u; i < 16u; i += 4u) { if (anchor_16[i] == anchor_16[i - 4u]) z++; }
        if (z > best_z) { best_z = z; best_ph = ph; }
    }
    return best_ph;
}
static void op_21_tensor_phase_s4_1d_rw12_ref_02_05_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t best_ph, i;
    if (len <= 16u) { if (dst != src && len > 0u) memcpy(dst, src, len); return; }
    best_ph = detect_phase_anchor_s4(src);
    for (i = 0u; i < 16u; ++i) dst[i] = src[i];
    for (i = 16u + best_ph; i < len; ++i) dst[i] = (i < 20u + best_ph) ? src[i] : (uint8_t)(src[i] - src[i - 4u]);
    for (i = 16u; i < 16u + best_ph && i < len; ++i) dst[i] = src[i];
}
static void op_21_tensor_phase_s4_1d_rw12_ref_02_05_01_inv(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t best_ph, i;
    if (len <= 16u) { if (dst != src && len > 0u) memcpy(dst, src, len); return; }
    best_ph = detect_phase_anchor_s4(src);
    for (i = 0u; i < 16u; ++i) dst[i] = src[i];
    for (i = 16u; i < 16u + best_ph && i < len; ++i) dst[i] = src[i];
    for (i = 16u + best_ph; i < len; ++i) dst[i] = (i < 20u + best_ph) ? src[i] : (uint8_t)(src[i] + dst[i - 4u]);
}

/* REF_05_04_01: OP_22 4-Lane Holospace Transposition + Per-Column MTF-256 */
static void op_22_struct_holosplit_mtf_2d_rw22_ref_05_04_01_fwd(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t quads = len / 4u, q, col;
    if (len < 16u) { if (dst != src && len > 0u) memcpy(dst, src, len); return; }
    for (col = 0u; col < 4u; ++col) {
        uint8_t tbl[256];
        size_t r;
        for (r = 0u; r < 256u; ++r) tbl[r] = (uint8_t)r;
        for (q = 0u; q < quads; ++q) {
            uint8_t sym = src[q * 4u + col];
            for (r = 0u; r < 256u; ++r) { if (tbl[r] == sym) break; }
            dst[col * quads + q] = (uint8_t)r;
            if (r > 0u) { memmove(&tbl[1], &tbl[0], r); tbl[0] = sym; }
        }
    }
    for (q = quads * 4u; q < len; ++q) dst[q] = src[q];
}
static void op_22_struct_holosplit_mtf_2d_rw22_ref_05_04_01_inv(const uint8_t *src, uint8_t *dst, size_t len) {
    size_t quads = len / 4u, q, col;
    if (len < 16u) { if (dst != src && len > 0u) memcpy(dst, src, len); return; }
    for (col = 0u; col < 4u; ++col) {
        uint8_t tbl[256];
        size_t r;
        for (r = 0u; r < 256u; ++r) tbl[r] = (uint8_t)r;
        for (q = 0u; q < quads; ++q) {
            r = (size_t)src[col * quads + q];
            uint8_t sym = tbl[r];
            dst[q * 4u + col] = sym;
            if (r > 0u) { memmove(&tbl[1], &tbl[0], r); tbl[0] = sym; }
        }
    }
    for (q = quads * 4u; q < len; ++q) dst[q] = src[q];
}
SHARK_MATH_API int shark_math_op_single_fwd(int op_id, const uint8_t *src, uint8_t *dst, size_t len) {
    if (len == 0u) return 0;
    if (src == NULL || dst == NULL) return -1;
    switch (op_id) {
        case OP_00_RAW_IDENT_0D_RW00_REF_01_01_01:           op_00_raw_ident_0d_rw00_ref_01_01_01_fwd(src, dst, len); return 0;
        case OP_01_STRUCT_CURV1_S1_1D_RW12_REF_02_01_01:     op_01_struct_curv1_s1_1d_rw12_ref_02_01_01_fwd(src, dst, len); return 0;
        case OP_02_BINARY_CURV1_S4_1D_RW12_REF_02_01_02:     op_02_binary_curv1_s4_1d_rw12_ref_02_01_02_fwd(src, dst, len); return 0;
        case OP_03_BINARY_CURV1_S8_1D_RW12_REF_02_01_03:     op_03_binary_curv1_s8_1d_rw12_ref_02_01_03_fwd(src, dst, len); return 0;
        case OP_04_TENSOR_CURV2_S1_1D_RW13_REF_02_02_01:     op_04_tensor_curv2_s1_1d_rw13_ref_02_02_01_fwd(src, dst, len); return 0;
        case OP_05_TENSOR_CURV2_S4_1D_RW13_REF_02_02_02:     op_05_tensor_curv2_s4_1d_rw13_ref_02_02_02_fwd(src, dst, len); return 0;
        case OP_06_STRUCT_ZIGZAG_S1_1D_RW12_REF_02_03_01:    op_06_struct_zigzag_s1_1d_rw12_ref_02_03_01_fwd(src, dst, len); return 0;
        case OP_07_BINARY_XOR_S4_1D_RW11_REF_01_02_01:       op_07_binary_xor_s4_1d_rw11_ref_01_02_01_fwd(src, dst, len); return 0;
        case OP_08_BINARY_XOR_S8_1D_RW11_REF_01_02_02:       op_08_binary_xor_s8_1d_rw11_ref_01_02_02_fwd(src, dst, len); return 0;
        case OP_09_TENSOR_GRAY_ROT3_1D_RW11_REF_04_01_01:    op_09_tensor_gray_rot3_1d_rw11_ref_04_01_01_fwd(src, dst, len); return 0;
        case OP_10_TENSOR_HAAR_INT8_1D_RW11_REF_02_04_01:    op_10_tensor_haar_int8_1d_rw11_ref_02_04_01_fwd(src, dst, len); return 0;
        case OP_11_BINARY_E8E9_RING_1D_RW22_REF_05_01_01:    op_11_binary_e8e9_ring_1d_rw22_ref_05_01_01_fwd(src, dst, len); return 0;
        case OP_12_TENSOR_IEEE754_FOLD_1D_RW11_REF_04_02_01: op_12_tensor_ieee754_fold_1d_rw11_ref_04_02_01_fwd(src, dst, len); return 0;
        case OP_13_TENSOR_SIMPLEX_TRI_2D_RW22_REF_03_01_01:  op_13_tensor_simplex_tri_2d_rw22_ref_03_01_01_fwd(src, dst, len); return 0;
        case OP_14_TENSOR_TETRA_GRAD_3D_RW33_REF_03_02_01:   op_14_tensor_tetra_grad_3d_rw33_ref_03_02_01_fwd(src, dst, len); return 0;
        case OP_15_STRUCT_HELIX_CYL_3D_RW22_REF_03_03_01:    op_15_struct_helix_cyl_3d_rw22_ref_03_03_01_fwd(src, dst, len); return 0;
        case OP_16_TENSOR_BITPLANE_Q8_8D_RW11_REF_04_03_01:  op_16_tensor_bitplane_q8_8d_rw11_ref_04_03_01_fwd(src, dst, len); return 0;
        case OP_17_STRUCT_NIBBLE_Z16_1D_RW11_REF_04_04_01:   op_17_struct_nibble_z16_1d_rw11_ref_04_04_01_fwd(src, dst, len); return 0;
        case OP_18_TEXT_AFFINE_Z256_1D_RW11_REF_01_03_01:    op_18_text_affine_z256_1d_rw11_ref_01_03_01_fwd(src, dst, len); return 0;
        case OP_19_TEXT_MTF_256_1D_RW33_REF_05_02_01:        op_19_text_mtf_256_1d_rw33_ref_05_02_01_fwd(src, dst, len); return 0;
        case OP_20_STRUCT_COPRIME_PERM_1D_RW22_REF_05_03_01: op_20_struct_coprime_perm_1d_rw22_ref_05_03_01_fwd(src, dst, len); return 0;
        case OP_21_TENSOR_PHASE_S4_1D_RW12_REF_02_05_01:     op_21_tensor_phase_s4_1d_rw12_ref_02_05_01_fwd(src, dst, len); return 0;
        case OP_22_STRUCT_HOLOSPLIT_MTF_2D_RW22_REF_05_04_01: op_22_struct_holosplit_mtf_2d_rw22_ref_05_04_01_fwd(src, dst, len); return 0;
        default: return -2;
    }
}

SHARK_MATH_API int shark_math_op_single_inv(int op_id, const uint8_t *src, uint8_t *dst, size_t len) {
    if (len == 0u) return 0;
    if (src == NULL || dst == NULL) return -1;
    switch (op_id) {
        case OP_00_RAW_IDENT_0D_RW00_REF_01_01_01:           op_00_raw_ident_0d_rw00_ref_01_01_01_inv(src, dst, len); return 0;
        case OP_01_STRUCT_CURV1_S1_1D_RW12_REF_02_01_01:     op_01_struct_curv1_s1_1d_rw12_ref_02_01_01_inv(src, dst, len); return 0;
        case OP_02_BINARY_CURV1_S4_1D_RW12_REF_02_01_02:     op_02_binary_curv1_s4_1d_rw12_ref_02_01_02_inv(src, dst, len); return 0;
        case OP_03_BINARY_CURV1_S8_1D_RW12_REF_02_01_03:     op_03_binary_curv1_s8_1d_rw12_ref_02_01_03_inv(src, dst, len); return 0;
        case OP_04_TENSOR_CURV2_S1_1D_RW13_REF_02_02_01:     op_04_tensor_curv2_s1_1d_rw13_ref_02_02_01_inv(src, dst, len); return 0;
        case OP_05_TENSOR_CURV2_S4_1D_RW13_REF_02_02_02:     op_05_tensor_curv2_s4_1d_rw13_ref_02_02_02_inv(src, dst, len); return 0;
        case OP_06_STRUCT_ZIGZAG_S1_1D_RW12_REF_02_03_01:    op_06_struct_zigzag_s1_1d_rw12_ref_02_03_01_inv(src, dst, len); return 0;
        case OP_07_BINARY_XOR_S4_1D_RW11_REF_01_02_01:       op_07_binary_xor_s4_1d_rw11_ref_01_02_01_inv(src, dst, len); return 0;
        case OP_08_BINARY_XOR_S8_1D_RW11_REF_01_02_02:       op_08_binary_xor_s8_1d_rw11_ref_01_02_02_inv(src, dst, len); return 0;
        case OP_09_TENSOR_GRAY_ROT3_1D_RW11_REF_04_01_01:    op_09_tensor_gray_rot3_1d_rw11_ref_04_01_01_inv(src, dst, len); return 0;
        case OP_10_TENSOR_HAAR_INT8_1D_RW11_REF_02_04_01:    op_10_tensor_haar_int8_1d_rw11_ref_02_04_01_inv(src, dst, len); return 0;
        case OP_11_BINARY_E8E9_RING_1D_RW22_REF_05_01_01:    op_11_binary_e8e9_ring_1d_rw22_ref_05_01_01_inv(src, dst, len); return 0;
        case OP_12_TENSOR_IEEE754_FOLD_1D_RW11_REF_04_02_01: op_12_tensor_ieee754_fold_1d_rw11_ref_04_02_01_inv(src, dst, len); return 0;
        case OP_13_TENSOR_SIMPLEX_TRI_2D_RW22_REF_03_01_01:  op_13_tensor_simplex_tri_2d_rw22_ref_03_01_01_inv(src, dst, len); return 0;
        case OP_14_TENSOR_TETRA_GRAD_3D_RW33_REF_03_02_01:   op_14_tensor_tetra_grad_3d_rw33_ref_03_02_01_inv(src, dst, len); return 0;
        case OP_15_STRUCT_HELIX_CYL_3D_RW22_REF_03_03_01:    op_15_struct_helix_cyl_3d_rw22_ref_03_03_01_inv(src, dst, len); return 0;
        case OP_16_TENSOR_BITPLANE_Q8_8D_RW11_REF_04_03_01:  op_16_tensor_bitplane_q8_8d_rw11_ref_04_03_01_inv(src, dst, len); return 0;
        case OP_17_STRUCT_NIBBLE_Z16_1D_RW11_REF_04_04_01:   op_17_struct_nibble_z16_1d_rw11_ref_04_04_01_inv(src, dst, len); return 0;
        case OP_18_TEXT_AFFINE_Z256_1D_RW11_REF_01_03_01:    op_18_text_affine_z256_1d_rw11_ref_01_03_01_inv(src, dst, len); return 0;
        case OP_19_TEXT_MTF_256_1D_RW33_REF_05_02_01:        op_19_text_mtf_256_1d_rw33_ref_05_02_01_inv(src, dst, len); return 0;
        case OP_20_STRUCT_COPRIME_PERM_1D_RW22_REF_05_03_01: op_20_struct_coprime_perm_1d_rw22_ref_05_03_01_inv(src, dst, len); return 0;
        case OP_21_TENSOR_PHASE_S4_1D_RW12_REF_02_05_01:     op_21_tensor_phase_s4_1d_rw12_ref_02_05_01_inv(src, dst, len); return 0;
        case OP_22_STRUCT_HOLOSPLIT_MTF_2D_RW22_REF_05_04_01: op_22_struct_holosplit_mtf_2d_rw22_ref_05_04_01_inv(src, dst, len); return 0;
        default: return -2;
    }
}

SHARK_MATH_API int shark_math_op_pipeline_32k_fwd(
    const int *op_ids, int num_ops, const uint8_t *src, uint8_t *dst, size_t len
) {
    uint8_t tile_a[32768], tile_b[32768];
    size_t off = 0u;
    if (len == 0u) return 0;
    if (src == NULL || dst == NULL || op_ids == NULL || num_ops < 0 || num_ops > 24) return -1;

    if (num_ops == 0) { if (dst != src) memcpy(dst, src, len); return 0; }
    while (off < len) {
        size_t blk = (len - off > 32768u) ? 32768u : (len - off);
        const uint8_t *cur_in = src + off;
        uint8_t *cur_out = (num_ops == 1 && src != dst) ? (dst + off) : tile_a;
        int s;
        for (s = 0; s < num_ops; ++s) {
            if (s == num_ops - 1 && !(num_ops == 1 && src == dst)) cur_out = dst + off;
            if (shark_math_op_single_fwd(op_ids[s], cur_in, cur_out, blk) != 0) return -2;
            cur_in = cur_out;
            cur_out = (cur_in == tile_a) ? tile_b : tile_a;
        }
        if (num_ops == 1 && src == dst) memcpy(dst + off, tile_a, blk);
        off += blk;
    }
    return 0;
}

SHARK_MATH_API int shark_math_op_pipeline_32k_inv(
    const int *op_ids, int num_ops, const uint8_t *src, uint8_t *dst, size_t len
) {
    uint8_t tile_a[32768], tile_b[32768];
    size_t off = 0u;
    if (len == 0u) return 0;
    if (src == NULL || dst == NULL || op_ids == NULL || num_ops < 0 || num_ops > 24) return -1;

    if (num_ops == 0) { if (dst != src) memcpy(dst, src, len); return 0; }
    while (off < len) {
        size_t blk = (len - off > 32768u) ? 32768u : (len - off);
        const uint8_t *cur_in = src + off;
        uint8_t *cur_out = (num_ops == 1 && src != dst) ? (dst + off) : tile_a;
        int s;
        for (s = num_ops - 1; s >= 0; --s) {
            if (s == 0 && !(num_ops == 1 && src == dst)) cur_out = dst + off;
            if (shark_math_op_single_inv(op_ids[s], cur_in, cur_out, blk) != 0) return -2;
            cur_in = cur_out;
            cur_out = (cur_in == tile_a) ? tile_b : tile_a;
        }
        if (num_ops == 1 && src == dst) memcpy(dst + off, tile_a, blk);
        off += blk;
    }
    return 0;
}

SHARK_MATH_API int shark_math_sensors_curv8_measure(const uint8_t *src, size_t len, int32_t *out_metrics_8) {
    size_t strides[5] = {1u, 2u, 4u, 8u, 64u}, k, i, step;
    if (out_metrics_8 == NULL) return -1;
    for (k = 0u; k < 8u; ++k) out_metrics_8[k] = 0;
    if (src == NULL || len < 16u) return 0;
    step = (len > 262144u) ? (len / 262144u) : 1u;
    for (k = 0u; k < 5u; ++k) {
        size_t s = strides[k];
        uint64_t acc = 0u, cnt = 0u;
        if (len <= s) continue;
        for (i = s; i < len; i += step) {
            int diff = (int)src[i] - (int)src[i - s];
            acc += (uint64_t)(diff < 0 ? -diff : diff);
            cnt += 1u;
        }
        if (cnt > 0u) {
            uint64_t pm = (acc * 1000u) / (255u * cnt);
            out_metrics_8[k] = (int32_t)(pm > 1000u ? 1000u : pm);
        }
    }
    {
        uint64_t msb_o = 0u, lsb_o = 0u, cnt = 0u, low_e = 0u, high_e = 0u;
        for (i = 0u; i < len; i += step) {
            msb_o += (uint64_t)((src[i] >> 7u) & 1u) + (uint64_t)((src[i] >> 6u) & 1u);
            lsb_o += (uint64_t)(src[i] & 1u) + (uint64_t)((src[i] >> 1u) & 1u);
            cnt += 2u;
            if (i + 1u < len) {
                int8_t d = (int8_t)(src[i + 1u] - src[i]);
                high_e += (uint64_t)(d < 0 ? -d : d);
                low_e += (uint64_t)src[i];
            }
        }
        if (cnt > 0u) {
            int64_t pol = ((int64_t)msb_o - (int64_t)lsb_o) * 1000 / (int64_t)cnt;
            if (pol < 0) pol = -pol;
            out_metrics_8[5] = (int32_t)(pol > 1000 ? 1000 : pol);
        }
        if (low_e + high_e > 0u) {
            out_metrics_8[6] = (int32_t)((low_e * 1000u) / (low_e + high_e));
        }
    }
    {
        unsigned int bit_len = (unsigned int)(64 - __builtin_clzll((uint64_t)len));
        int32_t log_pm = (int32_t)((bit_len * 1000u) / 32u);
        out_metrics_8[7] = (log_pm > 1000) ? 1000 : log_pm;
    }
    return 0;
}

SHARK_MATH_API int shark_math_pyramid_q16_train_step(
    int32_t *w1, int32_t *w2, int32_t *b2,
    const int32_t *sensors_36, const int32_t *target_vec,
    int num_actions, int weight_int, int shift
) {
    int32_t hid[64];
    int32_t d_hid[64];
    int h, j, o, out_dim = num_actions * 3;
    if (w1 == NULL || w2 == NULL || b2 == NULL || sensors_36 == NULL || target_vec == NULL) return -1;
    if (num_actions <= 0 || num_actions > 256) return -1;
    for (h = 0; h < 64; ++h) {
        int64_t acc = 0;
        const int32_t *row1 = w1 + h * 36;
        for (j = 0; j < 36; ++j) acc += (int64_t)row1[j] * (int64_t)(sensors_36[j] - 500);
        int32_t pre = (int32_t)(acc >> 13);
        hid[h] = (pre > 0) ? pre : -((-pre) >> 4);
        d_hid[h] = 0;
    }
    for (o = 0; o < out_dim; ++o) {
        int64_t acc2 = (int64_t)b2[o] << 6;
        int32_t *row2 = w2 + o * 64;
        for (h = 0; h < 64; ++h) acc2 += (int64_t)row2[h] * (int64_t)hid[h];
        int32_t pred = (int32_t)(acc2 >> 22);
        int32_t err, scale_h, h_shift;
        if ((o % 3) == 0) {
            err = pred - target_vec[o];
            scale_h = 1000;
            h_shift = 9;
        } else {
            int32_t diff = pred - target_vec[o];
            err = (diff >= 0) ? (diff / 2000) : -((-diff + 1999) / 2000);
            scale_h = 16000;
            h_shift = 11;
        }
        if (err > 1000) err = 1000;
        if (err < -1000) err = -1000;
        if (err == 0) continue;
        int64_t grad = ((int64_t)err * (int64_t)weight_int * (int64_t)scale_h) >> shift;
        int64_t nb = (int64_t)b2[o] - (grad >> 3);
        if (nb > 131072000) nb = 131072000;
        if (nb < -131072000) nb = -131072000;
        b2[o] = (int32_t)nb;
        for (h = 0; h < 64; ++h) {
            int32_t hh = hid[h];
            if (hh != 0) {
                int32_t w_scaled = (row2[h] >= 0) ? (row2[h] / scale_h) : -((-row2[h] + scale_h - 1) / scale_h);
                d_hid[h] += (int32_t)(((int64_t)err * (int64_t)w_scaled) >> h_shift);
                int64_t nw = (int64_t)row2[h] - ((grad * (int64_t)hh) >> 7);
                if (nw > 131072000) nw = 131072000;
                if (nw < -131072000) nw = -131072000;
                row2[h] = (int32_t)nw;
            }
        }
    }
    for (h = 0; h < 64; ++h) {
        int slope_shift = (hid[h] > 0) ? 0 : 4;
        int32_t dh = d_hid[h];
        if (dh > 4096) dh = 4096;
        if (dh < -4096) dh = -4096;
        int32_t gh = (dh >= 0) ? (dh >> slope_shift) : -((-dh) >> slope_shift);
        if (gh != 0) {
            int64_t g1 = ((int64_t)gh * (int64_t)weight_int) >> (shift + 1);
            if (g1 != 0) {
                int32_t *row1 = w1 + h * 36;
                for (j = 0; j < 36; ++j) {
                    int32_t xj = sensors_36[j] - 500;
                    if (xj != 0) {
                        int64_t nw1 = (int64_t)row1[j] - ((g1 * (int64_t)xj) >> 10);
                        if (nw1 > 32767) nw1 = 32767;
                        if (nw1 < -32767) nw1 = -32767;
                        row1[j] = (int32_t)nw1;
                    }
                }
            }
        }
    }
    return 0;
}

SHARK_MATH_API int shark_math_pyramid_q16_train_epoch_full(
    int32_t *w1_neg, int32_t *w2_neg, int32_t *b2_neg,
    int32_t *w1_pos, int32_t *w2_pos, int32_t *b2_pos,
    int32_t *w1_neu, int32_t *w2_neu, int32_t *b2_neu,
    const int32_t *sensors_all, const int32_t *targets_all,
    const int32_t *true_actions, const int32_t *true_saves,
    const int32_t *sample_weights, const int32_t *order,
    int num_samples, int num_actions, int shift, int full_replay
) {
    int32_t hid_neg[64], hid_pos[64], hid_neu[64];
    int k, h, j, a, o, hard_cnt = 0, out_dim = num_actions * 3;
    if (!w1_neg || !w2_neg || !b2_neg || !w1_pos || !w2_pos || !b2_pos || !w1_neu || !w2_neu || !b2_neu) return -1;
    if (!sensors_all || !targets_all || !true_actions || !true_saves || !sample_weights || !order) return -1;
    if (num_samples <= 0 || num_actions <= 0 || num_actions > 256) return -1;

    for (k = 0; k < num_samples; ++k) {
        int idx = order[k];
        if (idx < 0 || idx >= num_samples) return -3;
        const int32_t *s36 = sensors_all + (size_t)idx * 36u;
        const int32_t *tvec = targets_all + (size_t)idx * (size_t)out_dim;
        int true_a = true_actions[idx], true_sv = true_saves[idx], sw = sample_weights[idx];

        shark_math_pyramid_q16_train_step(w1_neu, w2_neu, b2_neu, s36, tvec, num_actions, sw, shift);
        if (true_sv >= 350 && true_a > 0) {
            shark_math_pyramid_q16_train_step(w1_pos, w2_pos, b2_pos, s36, tvec, num_actions, sw + 1, shift);
        }
        if (full_replay || (k & 3) == 0) {
            for (h = 0; h < 64; ++h) {
                int64_t an = 0, ap = 0, am = 0;
                const int32_t *rn = w1_neg + h * 36, *rp = w1_pos + h * 36, *rm = w1_neu + h * 36;
                for (j = 0; j < 36; ++j) {
                    int64_t x = (int64_t)(s36[j] - 500);
                    an += (int64_t)rn[j] * x;
                    ap += (int64_t)rp[j] * x;
                    am += (int64_t)rm[j] * x;
                }
                int32_t pn = (int32_t)(an >> 13), pp = (int32_t)(ap >> 13), pm = (int32_t)(am >> 13);
                hid_neg[h] = (pn > 0) ? pn : -((-pn) >> 4);
                hid_pos[h] = (pp > 0) ? pp : -((-pp) >> 4);
                hid_neu[h] = (pm > 0) ? pm : -((-pm) >> 4);
            }
            int best_a = 0, best_u = 0;
            for (a = 1; a < num_actions; ++a) {
                o = a * 3;
                int64_t un = (int64_t)b2_neg[o] << 6, up = (int64_t)b2_pos[o] << 6, um = (int64_t)b2_neu[o] << 6;
                const int32_t *r2n = w2_neg + o * 64, *r2p = w2_pos + o * 64, *r2m = w2_neu + o * 64;
                for (h = 0; h < 64; ++h) {
                    un += (int64_t)r2n[h] * (int64_t)hid_neg[h];
                    up += (int64_t)r2p[h] * (int64_t)hid_pos[h];
                    um += (int64_t)r2m[h] * (int64_t)hid_neu[h];
                }
                int32_t svn = (int32_t)(un >> 22), svp = (int32_t)(up >> 22), svm = (int32_t)(um >> 22);
                if (svn < 0) svn = 0; else if (svn > 1000) svn = 1000;
                if (svp < 0) svp = 0; else if (svp > 1000) svp = 1000;
                if (svm < 0) svm = 0; else if (svm > 1000) svm = 1000;
                int32_t diff = (svm > svn) ? (svm - svn) : 0;
                int32_t fused = (324 * svm + 350 * svp - 350 * diff) >> 10;
                if (fused > best_u) { best_u = fused; best_a = a; }
            }
            int pred_sv = tvec[best_a * 3];
            int regret = (true_sv > pred_sv) ? (true_sv - pred_sv) : 0;
            if (best_a != true_a || regret >= 40 || true_sv == 0) {
                shark_math_pyramid_q16_train_step(w1_neg, w2_neg, b2_neg, s36, tvec, num_actions, sw + 2, shift);
                hard_cnt++;
                if ((hard_cnt & 1) == 1) {
                    shark_math_pyramid_q16_train_step(w1_neg, w2_neg, b2_neg, s36, tvec, num_actions, 3, shift);
                    shark_math_pyramid_q16_train_step(w1_neu, w2_neu, b2_neu, s36, tvec, num_actions, 1, shift);
                }
            }
        }
    }
    return hard_cnt;
}

SHARK_MATH_API int shark_math_pyramid_q16_eval_val(
    const int32_t *w1, const int32_t *w2, const int32_t *b2,
    const int32_t *sensors_all, const int32_t *targets_all,
    const int32_t *val_indices, int num_val, int num_samples, int num_actions
) {
    int32_t hid[64];
    int k, h, j, o, a, hits = 0, out_dim = num_actions * 3;
    if (!w1 || !w2 || !b2 || !sensors_all || !targets_all || !val_indices || num_val <= 0 || num_samples <= 0) return 0;
    if (num_actions <= 0 || num_actions > 256) return 0;
    for (k = 0; k < num_val; ++k) {
        int idx = val_indices[k];
        if (idx < 0 || idx >= num_samples) return 0;
        const int32_t *s36 = sensors_all + (size_t)idx * 36u;
        const int32_t *tvec = targets_all + (size_t)idx * (size_t)out_dim;
        for (h = 0; h < 64; ++h) {
            int64_t acc = 0;
            const int32_t *row1 = w1 + h * 36;
            for (j = 0; j < 36; ++j) acc += (int64_t)row1[j] * (int64_t)(s36[j] - 500);
            int32_t pre = (int32_t)(acc >> 13);
            hid[h] = (pre > 0) ? pre : -((-pre) >> 4);
        }
        int best_a = 0, best_pred = -1;
        for (a = 1; a < num_actions; ++a) {
            o = a * 3;
            int64_t acc2 = (int64_t)b2[o] << 6;
            const int32_t *row2 = w2 + o * 64;
            for (h = 0; h < 64; ++h) acc2 += (int64_t)row2[h] * (int64_t)hid[h];
            int32_t pred = (int32_t)(acc2 >> 22);
            if (pred > best_pred) { best_pred = pred; best_a = a; }
        }
        int oracle_a = 0, oracle_sv = 0;
        for (a = 1; a < num_actions; ++a) {
            int sv = tvec[a * 3];
            if (sv > oracle_sv) { oracle_sv = sv; oracle_a = a; }
        }
        if (best_a == oracle_a || (oracle_sv - tvec[best_a * 3]) <= 35) hits++;
    }
    return (hits * 1000) / num_val;
}

SHARK_MATH_API int shark_math_pyramid_q16_predict(
    const int32_t *w1_neg, const int32_t *w2_neg, const int32_t *b2_neg,
    const int32_t *w1_pos, const int32_t *w2_pos, const int32_t *b2_pos,
    const int32_t *w1_neu, const int32_t *w2_neu, const int32_t *b2_neu,
    const int32_t *sensors_36, int num_actions,
    int32_t *out_neg, int32_t *out_pos, int32_t *out_neu
) {
    int32_t hid_neg[64], hid_pos[64], hid_neu[64];
    int h, j, o, out_dim = num_actions * 3;
    if (!w1_neg || !w2_neg || !b2_neg || !w1_pos || !w2_pos || !b2_pos || !w1_neu || !w2_neu || !b2_neu) return -1;
    if (!sensors_36 || !out_neg || !out_pos || !out_neu) return -1;
    if (num_actions <= 0 || num_actions > 256) return -1;
    for (h = 0; h < 64; ++h) {
        int64_t an = 0, ap = 0, am = 0;
        const int32_t *rn = w1_neg + h * 36, *rp = w1_pos + h * 36, *rm = w1_neu + h * 36;
        for (j = 0; j < 36; ++j) {
            int64_t x = (int64_t)(sensors_36[j] - 500);
            an += (int64_t)rn[j] * x;
            ap += (int64_t)rp[j] * x;
            am += (int64_t)rm[j] * x;
        }
        int32_t pn = (int32_t)(an >> 13), pp = (int32_t)(ap >> 13), pm = (int32_t)(am >> 13);
        hid_neg[h] = (pn > 0) ? pn : -((-pn) >> 4);
        hid_pos[h] = (pp > 0) ? pp : -((-pp) >> 4);
        hid_neu[h] = (pm > 0) ? pm : -((-pm) >> 4);
    }
    for (o = 0; o < out_dim; ++o) {
        int64_t un = (int64_t)b2_neg[o] << 6, up = (int64_t)b2_pos[o] << 6, um = (int64_t)b2_neu[o] << 6;
        const int32_t *r2n = w2_neg + o * 64, *r2p = w2_pos + o * 64, *r2m = w2_neu + o * 64;
        for (h = 0; h < 64; ++h) {
            un += (int64_t)r2n[h] * (int64_t)hid_neg[h];
            up += (int64_t)r2p[h] * (int64_t)hid_pos[h];
            um += (int64_t)r2m[h] * (int64_t)hid_neu[h];
        }
        out_neg[o] = (int32_t)(un >> 22);
        out_pos[o] = (int32_t)(up >> 22);
        out_neu[o] = (int32_t)(um >> 22);
    }
    return 0;
}

