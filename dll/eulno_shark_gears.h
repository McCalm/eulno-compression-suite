/* ==============================================================================
 * FILE:         dll/eulno_shark_gears.h
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       Public C99 / C++ ABI Declarations for EULNO Shark Gears (G1..G12 & B1)
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.4.2-beta
 * DATE:         2026-12-10 05:30
 * DESCRIPTION:  Canonical C99 / C++ DLL import/export header declaring the ABI
 *               signatures for all deterministic integer compression gears
 *               (G1..G8, G11, G12 Pyramid Mixer, and Booster B1 Vortex).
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

/* Gear 8: G8_POCKET_AI_V63 (eulno_shark_fast_core.dll / .so) */
EULNO_API int32_t eulno_g8_v51_encode(const uint8_t *src, int32_t n, int32_t table_scale, uint8_t *dst, int32_t dst_cap);
EULNO_API int32_t eulno_g8_v51_decode(const uint8_t *src, int32_t src_len, int32_t table_scale, uint8_t *dst, int32_t expected_n);

/* Gear 11: G11_SHARK_RESONATOR (eulno_shark_resonator.dll / .so) */
EULNO_API int32_t eulno_shark_encode(const uint8_t *src, int32_t n, int32_t table_scale, int32_t stride, uint8_t *dst, int32_t dst_cap);
EULNO_API int32_t eulno_shark_decode(const uint8_t *src, int32_t src_len, int32_t table_scale, uint8_t *dst, int32_t expected_n);

/* Gear 12: G12_EZF2_RESONATOR / Pyramid Mixer (eulno_shark_pyramid_mixer.dll / .so) */
EULNO_API int32_t eulno_g12_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap);
EULNO_API int32_t eulno_g12_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n);

/* Booster B1: B1_SHARK_VORTEX & rANS-256 (eulno_shark_vortex.dll / .so) */
EULNO_API int32_t eulno_vortex_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap);
EULNO_API int32_t eulno_vortex_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n);
EULNO_API int32_t eulno_vortex_rans256_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap);
EULNO_API int32_t eulno_vortex_rans256_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n);

#ifdef __cplusplus

}
#endif

#endif /* EULNO_SHARK_GEARS_H */
