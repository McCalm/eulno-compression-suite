/* ==============================================================================
 * FILE:         dll/eulno_shark_gears.h
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       Public C99 / C++ ABI Declarations for EULNO Shark Gears (G1..G7 & B1)
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.3.2-beta
 * ============================================================================== */

#ifndef EULNO_SHARK_GEARS_H
#define EULNO_SHARK_GEARS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _WIN32
#define EULNO_API __declspec(dllimport)
#else
#define EULNO_API
#endif

/* Gear 1: G1_TURBO_ZIGZAG (eulno_shark_turbo_zigzag.dll / .so) */
EULNO_API int32_t eulno_g1_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap);
EULNO_API int32_t eulno_g1_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n);

/* Gear 2: G2_NIBBLE_TRANSPOSE (eulno_shark_nibble_transpose.dll / .so) */
EULNO_API int32_t eulno_g2_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap);
EULNO_API int32_t eulno_g2_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n);

/* Gear 3: G3_TETRA3D (eulno_shark_tetra3d.dll / .so) */
EULNO_API int32_t eulno_g3_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap);
EULNO_API int32_t eulno_g3_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n);

/* Gear 4: G4_BITPLANE_PASCAL (eulno_shark_bitplane_pascal.dll / .so) */
EULNO_API int32_t eulno_g4_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap);
EULNO_API int32_t eulno_g4_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n);

/* Gear 5: G5_MTF_TETRA (eulno_shark_mtf_tetra.dll / .so) */
EULNO_API int32_t eulno_g5_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap);
EULNO_API int32_t eulno_g5_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n);

/* Gear 6: G6_WHEEL8_SPIRAL (eulno_shark_wheel8_spiral.dll / .so) */
EULNO_API int32_t eulno_g6_encode(const uint8_t *src, int32_t n, int32_t phase_anchor, int32_t modulus, uint8_t *dst, int32_t dst_cap);
EULNO_API int32_t eulno_g6_decode(const uint8_t *src, int32_t src_len, int32_t phase_anchor, int32_t modulus, uint8_t *dst, int32_t expected_n);

/* Gear 7: G7_BWT_CONTEXT (eulno_shark_bwt_context.dll / .so) */
EULNO_API int32_t eulno_g7_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap);
EULNO_API int32_t eulno_g7_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n);

/* Booster B1: B1_SHARK_VORTEX & rANS-256 (eulno_shark_vortex.dll / .so) */
EULNO_API int32_t eulno_vortex_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap);
EULNO_API int32_t eulno_vortex_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n);
EULNO_API int32_t eulno_vortex_rans256_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap);
EULNO_API int32_t eulno_vortex_rans256_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n);

#ifdef __cplusplus
}
#endif

#endif /* EULNO_SHARK_GEARS_H */
