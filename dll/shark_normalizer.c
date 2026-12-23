/* ==============================================================================
 * FILE:         dll/shark_pe_normalizer.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       Native C99 Bijective PE-Section x86/x86-64 E8/E9 Normalizer (Pure Z)
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.4.25-beta
 * DATE:         2026-12-17 20:58
 *
 * DESCRIPTION:  100% pure-integer (Z / 2^32 Z) CALL (0xE8) and JMP (0xE9)
 *               relative-to-absolute address normalizer over verified PE code
 *               sections with synchronous 5-byte state machine (p += 5).
 * ============================================================================== */


#include <stdint.h>
#include <stddef.h>

#ifdef _WIN32
#define SHARK_BCJ_EXPORT __declspec(dllexport)
#else
#define SHARK_BCJ_EXPORT __attribute__((visibility("default")))
#endif

static inline uint32_t bcj_rd_le32(const uint8_t *p) {
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

static inline void bcj_wr_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

SHARK_BCJ_EXPORT int32_t shark_pe_bcj_transform(
    uint8_t *buf, uint64_t buf_len, uint64_t raw_ptr, uint64_t raw_end, uint32_t v_addr, int32_t encode
) {
    if (!buf || raw_end > buf_len || raw_end <= raw_ptr + 5u) {
        return 0;
    }
    uint64_t limit = raw_end - 5u;
    uint64_t p = raw_ptr;
    int32_t hits = 0;

    if (encode) {
        while (p <= limit) {
            uint8_t op = buf[p];
            if (op == 0xE8u || op == 0xE9u) {
                uint32_t rel_val = bcj_rd_le32(buf + p + 1u);
                uint32_t rva_pos = (uint32_t)((uint64_t)v_addr + (p - raw_ptr));
                bcj_wr_le32(buf + p + 1u, rel_val + rva_pos + 5u);
                hits++;
                p += 5u;
            } else {
                p += 1u;
            }
        }
    } else {
        while (p <= limit) {
            uint8_t op = buf[p];
            if (op == 0xE8u || op == 0xE9u) {
                uint32_t abs_val = bcj_rd_le32(buf + p + 1u);
                uint32_t rva_pos = (uint32_t)((uint64_t)v_addr + (p - raw_ptr));
                bcj_wr_le32(buf + p + 1u, abs_val - rva_pos - 5u);
                hits++;
                p += 5u;
            } else {
                p += 1u;
            }
        }
    }
    return hits;
}

