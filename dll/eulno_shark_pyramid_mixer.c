/* ==============================================================================
 * FILE:         dll/eulno_shark_pyramid_mixer.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       Gear 12 C99 Core: Triple-Pyramid VIP-Shadow, G8-BitMixer & 2D-Sonar
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.4.1-beta
 * DATE:         2026-12-10 02:02
 * DESCRIPTION:  100% integer (Z, Z/256Z) Triple-Pyramid LZ77 resonator with LFU-VIP
 *               shadow cache, 21-bit 16B-aligned LTM index, State-12 bit-coder,
 *               14-bit L3-cached 2-context bit-mixer, and 2D/PCM stride sonar.
 * ============================================================================== */



#include "eulno_rans.h"

#define G12_ANCHOR_BITS  17u
#define G12_ANCHOR_SIZE  (1u << G12_ANCHOR_BITS)
#define G12_ANCHOR_WAYS  8u
#define G12_ANCHOR_MULT  2654435761u
#define G12_LTM_BITS     21u
#define G12_LTM_SIZE     (1u << G12_LTM_BITS)
#define G12_MAX_DIST     536870912
#define G12_MIN_MATCH    3
#define G12_MAX_MATCH    65538
#define G12_VIP_SLOTS    64u
#define G12_RC_TOP       (1u << 24)
#define G12_RC_CTX_MASK  0xFFFFu
#define G12_LIT_CTX_BITS 16u
#define G12_LIT_CTX_SIZE (1u << G12_LIT_CTX_BITS)
#define G12_NEAR_WIN     65536
#define G12_NEAR_MASK    (G12_NEAR_WIN - 1)
#define G12_NEAR_BITS    15u
#define G12_NEAR_SIZE    (1u << G12_NEAR_BITS)
#define G12_NEAR_STEPS   32u
#define G12_WDICT_COUNT  156u

/* Read-Only Parallel World Code, Asset & GPU Constant Library (156 x 8B) */
static const uint8_t G12_WORLD_DICT[G12_WDICT_COUNT][8] = {
    {0x55,0x48,0x89,0xE5,0x48,0x83,0xEC,0x20}, {0x48,0x83,0xEC,0x28,0x48,0x89,0x5C,0x24},
    {0x48,0x83,0xEC,0x38,0x48,0x89,0x5C,0x24}, {0x48,0x83,0xC4,0x20,0x5D,0xC3,0xCC,0xCC},
    {0x48,0x83,0xC4,0x28,0xC3,0xCC,0xCC,0xCC}, {0x48,0x83,0xC4,0x38,0xC3,0xCC,0xCC,0xCC},
    {0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54}, {0x41,0x5C,0x41,0x5D,0x41,0x5E,0x41,0x5F},
    {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x6C}, {0x48,0x89,0x74,0x24,0x10,0x48,0x89,0x7C},
    {0x48,0x8B,0x5C,0x24,0x30,0x48,0x8B,0x74}, {0x48,0x8B,0x7C,0x24,0x40,0x48,0x83,0xC4},
    {0x48,0x31,0xC0,0xC3,0x90,0x90,0x90,0x90}, {0x31,0xC0,0xC3,0x90,0x90,0x90,0x90,0x90},
    {0x33,0xC0,0xC3,0x90,0x90,0x90,0x90,0x90}, {0xB8,0x01,0x00,0x00,0x00,0xC3,0xCC,0xCC},
    {0x48,0x85,0xC0,0x74,0x00,0x00,0x00,0x00}, {0x48,0x85,0xC0,0x75,0x00,0x00,0x00,0x00},
    {0x48,0x85,0xC9,0x74,0x00,0x00,0x00,0x00}, {0x48,0x85,0xD2,0x74,0x00,0x00,0x00,0x00},
    {0x48,0x83,0xF8,0x00,0x74,0x00,0x00,0x00}, {0x48,0x39,0xD0,0x74,0x00,0x00,0x00,0x00},
    {0x0F,0x1F,0x44,0x00,0x00,0x00,0x00,0x00}, {0x0F,0x1F,0x80,0x00,0x00,0x00,0x00,0x00},
    {0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC}, {0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90},
    {0xFD,0x7B,0xBF,0xA9,0xFD,0x03,0x00,0x91}, {0xFD,0x7B,0xC1,0xA8,0xC0,0x03,0x5F,0xD6},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF},
    {0x00,0x00,0x80,0x3F,0x00,0x00,0x80,0x3F}, {0x00,0x00,0x00,0x40,0x00,0x00,0x80,0xBF},
    {0x00,0x00,0x00,0x00,0x00,0x00,0xF0,0x3F}, {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x40},
    {0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, {0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x04,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, {0x08,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x10,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, {0x20,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x40,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, {0x80,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x01,0x00,0x00,0x00,0x02,0x00,0x00}, {0x00,0x04,0x00,0x00,0x00,0x10,0x00,0x00},
    {0xFF,0xFF,0xFF,0xFF,0x00,0x00,0x00,0x00}, {0x00,0x00,0x00,0x00,0xFF,0xFF,0xFF,0xFF},
    {0x00,0x00,0x00,0xFF,0x00,0x00,0x00,0xFF}, {0xFF,0xFF,0xFF,0x00,0xFF,0xFF,0xFF,0x00},
    {'M','Z',0x90,0x00,0x03,0x00,0x00,0x00}, {0x7F,'E','L','F',0x02,0x01,0x01,0x00},
    {'P','E',0x00,0x00,0x64,0x86,0x00,0x00}, {'.','t','e','x','t',0x00,0x00,0x00},
    {'.','r','d','a','t','a',0x00,0x00}, {'.','d','a','t','a',0x00,0x00,0x00},
    {'.','r','e','l','o','c',0x00,0x00}, {'i','m','p','o','r','t',' ',' '},
    {'r','e','t','u','r','n',' ',' '}, {'_','_','i','n','i','t','_','_'},
    {'h','t','t','p','s',':','/','/'}, {'v','e','r','s','i','o','n','='},
    {0x0D,0x0A,0x20,0x20,0x20,0x20,0x20,0x20}, {0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20},
    {0x00,0x00,0x80,0x7F,0x00,0x00,0x80,0xFF}, {0x00,0x00,0xC0,0x7F,0x00,0x00,0xC0,0xFF},
    {'D','D','S',' ',0x7C,0x00,0x00,0x00}, {'D','X','T','1',0x00,0x00,0x00,0x00},
    {'D','X','T','3',0x00,0x00,0x00,0x00}, {'D','X','T','5',0x00,0x00,0x00,0x00},
    {'D','X','1','0',0x00,0x00,0x00,0x00}, {'A','T','I','1',0x00,0x00,0x00,0x00},
    {'A','T','I','2',0x00,0x00,0x00,0x00}, {0x20,0x00,0x00,0x00,0x04,0x00,0x00,0x00},
    {0x07,0x10,0x00,0x00,0x00,0x00,0x00,0x00}, {0x08,0x10,0x40,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0xAA,0xAA,0xAA,0xAA,0xAA,0xAA}, {0xFF,0xFF,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0xFF,0xFF,0x00,0x00,0x00,0x00}, {0x00,0x05,0x00,0x00,0x00,0x00,0x00,0x00},
    {'R','I','F','F',0x00,0x00,0x00,0x00}, {'W','A','V','E','f','m','t',' '},
    {0x10,0x00,0x00,0x00,0x01,0x00,0x02,0x00}, {0x10,0x00,0x00,0x00,0x01,0x00,0x01,0x00},
    {0x44,0xAC,0x00,0x00,0x10,0xB1,0x02,0x00}, {0x80,0xBB,0x00,0x00,0x00,0xEE,0x02,0x00},
    {'d','a','t','a',0x00,0x00,0x00,0x00}, {'L','I','S','T',0x00,0x00,0x00,0x00},
    {'I','N','F','O',0x00,0x00,0x00,0x00}, {'f','a','c','t',0x04,0x00,0x00,0x00},
    {'x','o','f',' ','0','3','0','3'}, {'t','x','t',' ','0','0','3','2'},
    {'b','i','n',' ','0','0','3','2'}, {'M','e','s','h',' ','{',0x0D,0x0A},
    {'M','e','s','h','N','o','r','m'}, {'M','e','s','h','T','e','x','t'},
    {'M','e','s','h','M','a','t','e'}, {'M','a','t','e','r','i','a','l'},
    {'F','r','a','m','e',' ','{',0x0D}, {'F','r','a','m','e','T','r','a'},
    {'A','n','i','m','a','t','i','o'}, {'t','e','m','p','l','a','t','e'},
    {'T','e','x','t','u','r','e','F'}, {0x0D,0x0A,' ',' ',' ',' ',' ',' '},
    {0x0A,' ',' ',' ',' ',' ',' ',' '}, {';',0x0D,0x0A,' ',' ',' ',' ',' '},
    {';',',',0x0D,0x0A,' ',' ',' ',' '}, {'0','.','0','0','0','0','0','0'},
    {'1','.','0','0','0','0','0','0'}, {'-','1','.','0','0','0','0','0'},
    {0x89,'P','N','G',0x0D,0x0A,0x1A,0x0A}, {'I','H','D','R',0x00,0x00,0x00,0x00},
    {'I','D','A','T',0x00,0x00,0x00,0x00}, {'I','E','N','D',0xAE,0x42,0x60,0x82},
    {'O','g','g','S',0x00,0x02,0x00,0x00}, {'P','K',0x03,0x04,0x14,0x00,0x00,0x00},
    {'G','I','F','8','9','a',0x00,0x00}, {0xFF,0xD8,0xFF,0xE0,0x00,0x10,'J','F'},
    {'<','?','x','m','l',' ','v','e'}, {'e','n','c','o','d','i','n','g'},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x3F}, {0x00,0x00,0x80,0x3F,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80}, {0xFF,0xFF,0x7F,0x7F,0xFF,0xFF,0x7F,0x7F},
    {0x01,0x00,0x01,0x00,0x01,0x00,0x01,0x00}, {0xFF,0xFF,0xFF,0xFF,0x01,0x00,0x00,0x00},
    {0x02,0x00,0x02,0x00,0x02,0x00,0x02,0x00}, {0x04,0x00,0x04,0x00,0x04,0x00,0x04,0x00},
    {0x08,0x00,0x08,0x00,0x08,0x00,0x08,0x00}, {0x10,0x00,0x10,0x00,0x10,0x00,0x10,0x00},
    /* 128..155: Universal DirectX BC1/BC3/BC5 GPU Block Constants */
    {0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00}, {0xFF,0xFF,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x01,0x00,0x00,0x00,0x55,0x55,0x55,0x55}, {0xFF,0x83,0x1F,0x7C,0xAA,0xAA,0xAA,0xAA},
    {0xE0,0x83,0x00,0x7C,0xFF,0xFF,0xFF,0xFF}, {0x1F,0x84,0xFF,0x7B,0xAA,0xAA,0xAA,0xAA},
    {0xC7,0x39,0x00,0x00,0xFF,0xFF,0xFF,0xFF}, {0x1F,0x84,0xFF,0x7B,0xFF,0xFF,0xFF,0xFF},
    {0xB3,0x7F,0x80,0x00,0xB3,0x7F,0x80,0x00}, {0xB4,0x7F,0x80,0x00,0xB4,0x7F,0x80,0x00},
    {0xB4,0x7F,0x80,0x00,0xB3,0x7F,0x80,0x00}, {0xB3,0x7F,0x80,0x00,0xB4,0x7F,0x80,0x00},
    {0x33,0x34,0x00,0x00,0x00,0x00,0x00,0x00}, {0x24,0x29,0x44,0x21,0xAA,0xAA,0xAA,0xAA},
    {0xE0,0x83,0x00,0x7C,0xAA,0xAA,0xAA,0xAA}, {0xFF,0x83,0x1F,0x7C,0xFF,0xFF,0xFF,0xFF},
    {0x06,0x84,0xE6,0x7B,0xAA,0xAA,0xAA,0xAA}, {0xE4,0x30,0x05,0x19,0xFF,0xFF,0xFF,0xFF},
    {0xFD,0x04,0x51,0x42,0x90,0x04,0x19,0x25}, {0x62,0x10,0x41,0x08,0xAA,0xAA,0xAA,0xAA},
    {0xE8,0x83,0x08,0x7C,0xAA,0xAA,0xAA,0xAA}, {0x41,0x10,0x62,0x08,0xFF,0xFF,0xFF,0xFF},
    {0x03,0x84,0xE2,0x7B,0xFF,0xFF,0xFF,0xFF}, {0xFC,0x83,0x1C,0x7C,0xFF,0xFF,0xFF,0xFF},
    {0x04,0x84,0xE4,0x7B,0xAA,0xAA,0xAA,0xAA}, {0x62,0x10,0x42,0x08,0xAA,0xAA,0xAA,0xAA},
    {0xE5,0x83,0x05,0x7C,0xFF,0xFF,0xFF,0xFF}, {0x07,0x84,0xE7,0x7B,0xAA,0xAA,0xAA,0xAA}
};

static volatile uint64_t g12_stat_wdict_hits = 0u;
static volatile uint64_t g12_stat_wdict_bytes = 0u;

EULNO_EXPORT uint64_t eulno_g12_get_wdict_hits(void) { return g12_stat_wdict_hits; }
EULNO_EXPORT uint64_t eulno_g12_get_wdict_bytes(void) { return g12_stat_wdict_bytes; }

static inline void g12_dist_to_slot(uint32_t dist_m1, uint8_t *slot, uint32_t *extra, uint8_t *ebits) {
    if (dist_m1 < 4u) { *slot = (uint8_t)(8u + dist_m1); *extra = 0u; *ebits = 0u; return; }
    uint32_t msb = 31u - (uint32_t)__builtin_clz(dist_m1);
    uint32_t sub = (dist_m1 >> (msb - 1u)) & 1u;
    uint8_t nb = (uint8_t)(msb - 1u);
    *slot = (uint8_t)(8u + (msb << 1) + sub); *ebits = nb; *extra = dist_m1 & ((1u << nb) - 1u);
}

static inline uint32_t g12_slot_to_dist(uint8_t slot, uint32_t extra, uint8_t *ebits) {
    if (slot < 12u) { *ebits = 0u; return (uint32_t)(slot - 8u); }
    uint32_t s = (uint32_t)(slot - 8u), msb = s >> 1, sub = s & 1u;
    uint8_t nb = (uint8_t)(msb - 1u); *ebits = nb;
    return ((2u | sub) << nb) | extra;
}

static inline uint8_t g12_slot_ebits(uint8_t slot) {
    return (slot < 12u) ? 0u : (uint8_t)(((uint32_t)(slot - 8u) >> 1) - 1u);
}
static int32_t g12_rc_ctx2_enc(
    const uint8_t *src, const uint16_t *ext_ctx, int32_t n, int use_ctx2, uint8_t *dst, int32_t dst_cap
) {
    if (!dst || n < 0 || dst_cap < 8) return -1;
    eulno_wr_le32(dst, (uint32_t)n);
    if (n == 0) return 4;
    if (!src) return -1;
    size_t n_ctx = ext_ctx ? (size_t)G12_LIT_CTX_SIZE : (use_ctx2 ? (G12_RC_CTX_MASK + 1u) : 256u);
    uint16_t *probs = (uint16_t *)malloc(n_ctx * 256u * sizeof(uint16_t));
    if (!probs) return -1;
    for (size_t i = 0; i < n_ctx * 256u; i++) *(probs + i) = 2048u;
    uint64_t low = 0u;
    uint32_t range = 0xFFFFFFFFu, cache = 0u, ff_cnt = 0u, c_state = 0u;
    int32_t out_pos = 4;
    int started = 0;
    for (int32_t i = 0; i < n; i++) {
        uint8_t sym = *(src + i);
        uint32_t ctx_base = ext_ctx ? *(ext_ctx + i) : (use_ctx2 ? (c_state & G12_RC_CTX_MASK) : (c_state & 0xFFu));
        uint16_t *tree = probs + ((size_t)ctx_base << 8);
        uint32_t node = 1u;
        for (int b = 7; b >= 0; b--) {
            uint32_t bit = (sym >> b) & 1u;
            uint32_t p = *(tree + node);
            uint32_t bound = (range >> 12) * p;
            if (bit == 0u) {
                range = bound;
                *(tree + node) = (uint16_t)(p + ((4096u - p) >> 4));
                node = node << 1;
            } else {
                low += bound;
                range -= bound;
                *(tree + node) = (uint16_t)(p - (p >> 4));
                node = (node << 1) | 1u;
            }
            while (range < G12_RC_TOP) {
                if ((low >> 32) != 0u || (uint32_t)low < 0xFF000000u) {
                    if (out_pos + (int32_t)ff_cnt + 2 > dst_cap) { free(probs); return -2; }
                    uint8_t carry = (uint8_t)(low >> 32);
                    if (started) { *(dst + out_pos) = (uint8_t)(cache + carry); out_pos++; } else { started = 1; }
                    while (ff_cnt > 0u) { *(dst + out_pos) = (uint8_t)(0xFFu + carry); out_pos++; ff_cnt--; }
                    cache = (uint8_t)((uint32_t)low >> 24);
                } else {
                    ff_cnt++;
                }
                low = ((uint32_t)low) << 8;
                range <<= 8;
            }
        }
        c_state = (c_state << 8) | sym;
    }
    for (int k = 0; k < 5; k++) {
        if ((low >> 32) != 0u || (uint32_t)low < 0xFF000000u) {
            if (out_pos + (int32_t)ff_cnt + 2 > dst_cap) { free(probs); return -2; }
            uint8_t carry = (uint8_t)(low >> 32);
            *(dst + out_pos) = (uint8_t)(cache + carry); out_pos++;
            while (ff_cnt > 0u) { *(dst + out_pos) = (uint8_t)(0xFFu + carry); out_pos++; ff_cnt--; }
            cache = (uint8_t)((uint32_t)low >> 24);
        } else {
            ff_cnt++;
        }
        low = ((uint32_t)low) << 8;
    }
    free(probs);
    return out_pos;
}

typedef struct {
    const uint8_t *src;
    int32_t src_len;
    int32_t in_pos;
    uint32_t range;
    uint32_t code;
    uint16_t *probs;
} g12_rc_stream_t;

static int g12_rc_stream_init(g12_rc_stream_t *st, const uint8_t *src, int32_t src_len, size_t n_ctx) {
    if (!src || src_len < 4) return -1;
    st->probs = (uint16_t *)malloc(n_ctx * 256u * sizeof(uint16_t));
    if (!st->probs) return -1;
    for (size_t i = 0; i < n_ctx * 256u; i++) *(st->probs + i) = 2048u;
    st->src = src; st->src_len = src_len; st->in_pos = 4;
    st->range = 0xFFFFFFFFu; st->code = 0u;
    for (int k = 0; k < 4; k++) {
        uint8_t b = (st->in_pos < src_len) ? *(src + st->in_pos++) : 0u;
        st->code = (st->code << 8) | b;
    }
    return 0;
}

static inline uint8_t g12_rc_stream_sym(g12_rc_stream_t *st, uint32_t ctx_base) {
    uint16_t *tree = st->probs + ((size_t)ctx_base << 8);
    uint32_t node = 1u;
    for (int b = 7; b >= 0; b--) {
        uint32_t p = *(tree + node);
        uint32_t bound = (st->range >> 12) * p;
        if (st->code < bound) {
            st->range = bound;
            *(tree + node) = (uint16_t)(p + ((4096u - p) >> 4));
            node = node << 1;
        } else {
            st->code -= bound;
            st->range -= bound;
            *(tree + node) = (uint16_t)(p - (p >> 4));
            node = (node << 1) | 1u;
        }
        while (st->range < G12_RC_TOP) {
            st->range <<= 8;
            uint8_t nb = (st->in_pos < st->src_len) ? *(st->src + st->in_pos++) : 0u;
            st->code = (st->code << 8) | nb;
        }
    }
    return (uint8_t)(node & 0xFFu);
}

static int32_t g12_rc_ctx2_dec(const uint8_t *src, int32_t src_len, int use_ctx2, uint8_t *dst, int32_t expected_n) {
    if (!src || src_len < 4 || expected_n < 0) return -1;
    uint32_t n = eulno_rd_le32(src);
    if ((int32_t)n != expected_n) return -1;
    if (n == 0u) return (src_len == 4) ? 0 : -1;
    if (!dst || src_len < 8) return -1;
    g12_rc_stream_t st;
    if (g12_rc_stream_init(&st, src, src_len, use_ctx2 ? (G12_RC_CTX_MASK + 1u) : 256u) != 0) return -1;
    uint32_t c_state = 0u;
    for (int32_t i = 0; i < expected_n; i++) {
        uint32_t ctx_base = use_ctx2 ? (c_state & G12_RC_CTX_MASK) : (c_state & 0xFFu);
        uint8_t sym = g12_rc_stream_sym(&st, ctx_base);
        *(dst + i) = sym;
        c_state = (c_state << 8) | sym;
    }
    int ok = (st.in_pos <= src_len + 4);
    free(st.probs);
    return ok ? 0 : -2;
}
typedef struct {
    uint8_t *dst;
    int32_t dst_cap;
    int32_t out_pos;
    uint64_t low;
    uint32_t range;
    uint32_t cache;
    uint32_t ff_cnt;
    int started;
    uint16_t probs[48];
} g12_flag_enc_t;

static void g12_flag_enc_init(g12_flag_enc_t *fe, uint8_t *dst, int32_t dst_cap) {
    fe->dst = dst; fe->dst_cap = dst_cap; fe->out_pos = 4;
    fe->low = 0u; fe->range = 0xFFFFFFFFu; fe->cache = 0u; fe->ff_cnt = 0u; fe->started = 0;
    for (int i = 0; i < 48; i++) *(fe->probs + i) = 2048u;
}

static inline int g12_flag_enc_bit(g12_flag_enc_t *fe, uint32_t ctx, uint32_t bit) {
    uint32_t p = *(fe->probs + ctx);
    uint32_t bound = (fe->range >> 12) * p;
    if (bit == 0u) {
        fe->range = bound;
        *(fe->probs + ctx) = (uint16_t)(p + ((4096u - p) >> 4));
    } else {
        fe->low += bound;
        fe->range -= bound;
        *(fe->probs + ctx) = (uint16_t)(p - (p >> 4));
    }
    while (fe->range < G12_RC_TOP) {
        if ((fe->low >> 32) != 0u || (uint32_t)fe->low < 0xFF000000u) {
            if (fe->out_pos + (int32_t)fe->ff_cnt + 2 > fe->dst_cap) return -1;
            uint8_t carry = (uint8_t)(fe->low >> 32);
            if (fe->started) { *(fe->dst + fe->out_pos) = (uint8_t)(fe->cache + carry); fe->out_pos++; } else { fe->started = 1; }
            while (fe->ff_cnt > 0u) { *(fe->dst + fe->out_pos) = (uint8_t)(0xFFu + carry); fe->out_pos++; fe->ff_cnt--; }
            fe->cache = (uint8_t)((uint32_t)fe->low >> 24);
        } else {
            fe->ff_cnt++;
        }
        fe->low = ((uint32_t)fe->low) << 8;
        fe->range <<= 8;
    }
    return 0;
}

static int32_t g12_flag_enc_finish(g12_flag_enc_t *fe, uint32_t total_tokens) {
    eulno_wr_le32(fe->dst, total_tokens);
    for (int k = 0; k < 5; k++) {
        if ((fe->low >> 32) != 0u || (uint32_t)fe->low < 0xFF000000u) {
            if (fe->out_pos + (int32_t)fe->ff_cnt + 2 > fe->dst_cap) return -1;
            uint8_t carry = (uint8_t)(fe->low >> 32);
            *(fe->dst + fe->out_pos) = (uint8_t)(fe->cache + carry); fe->out_pos++;
            while (fe->ff_cnt > 0u) { *(fe->dst + fe->out_pos) = (uint8_t)(0xFFu + carry); fe->out_pos++; fe->ff_cnt--; }
            fe->cache = (uint8_t)((uint32_t)fe->low >> 24);
        } else {
            fe->ff_cnt++;
        }
        fe->low = ((uint32_t)fe->low) << 8;
    }
    return fe->out_pos;
}

typedef struct {
    const uint8_t *src;
    int32_t src_len;
    int32_t in_pos;
    uint32_t range;
    uint32_t code;
    uint16_t probs[48];
} g12_flag_dec_t;

static void g12_flag_dec_init(g12_flag_dec_t *fd, const uint8_t *src, int32_t src_len) {
    fd->src = src; fd->src_len = src_len; fd->in_pos = 4;
    fd->range = 0xFFFFFFFFu; fd->code = 0u;
    for (int i = 0; i < 48; i++) *(fd->probs + i) = 2048u;
    for (int k = 0; k < 4; k++) {
        uint8_t b = (fd->in_pos < src_len) ? *(src + fd->in_pos++) : 0u;
        fd->code = (fd->code << 8) | b;
    }
}

static inline uint32_t g12_flag_dec_bit(g12_flag_dec_t *fd, uint32_t ctx) {
    uint32_t p = *(fd->probs + ctx);
    uint32_t bound = (fd->range >> 12) * p;
    uint32_t bit;
    if (fd->code < bound) {
        fd->range = bound;
        *(fd->probs + ctx) = (uint16_t)(p + ((4096u - p) >> 4));
        bit = 0u;
    } else {
        fd->code -= bound;
        fd->range -= bound;
        *(fd->probs + ctx) = (uint16_t)(p - (p >> 4));
        bit = 1u;
    }
    while (fd->range < G12_RC_TOP) {
        fd->range <<= 8;
        uint8_t nb = (fd->in_pos < fd->src_len) ? *(fd->src + fd->in_pos++) : 0u;
        fd->code = (fd->code << 8) | nb;
    }
    return bit;
}

static inline uint32_t g12_next_state(uint32_t st, int kind) {
    if (kind == 0) return (st < 4u) ? 0u : ((st < 7u) ? (st - 3u) : (st - 6u));
    if (kind == 1) return (st < 4u) ? 4u : ((st < 7u) ? 5u : 6u);
    if (kind == 2) return (st < 4u) ? 7u : ((st < 7u) ? 8u : 9u);
    return (st < 7u) ? 10u : 11u;
}

static uint64_t g12_coincidence(const uint8_t *buf, int32_t n) {
    uint64_t cnt[256] = {0};
    for (int32_t i = 0; i < n; i++) (*(cnt + *(buf + i)))++;
    uint64_t sum = 0;
    for (int s = 0; s < 256; s++) sum += (*(cnt + s)) * (*(cnt + s));
    return sum;
}

static void g12_select_stride(const uint8_t *src, int32_t n, uint8_t *out_mode, uint16_t *out_stride) {
    static const uint16_t strides[] = {1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 4096};
    int32_t plen = (n < 65536) ? n : 65536;
    const uint8_t *p = src + ((n - plen) / 2);
    uint8_t *tmp = (uint8_t *)malloc((size_t)plen);
    *out_mode = 0u; *out_stride = 0u;
    if (!tmp) return;
    uint64_t best = g12_coincidence(p, plen);
    for (size_t k = 0; k < sizeof(strides) / sizeof(*(strides + 0)); k++) {
        int32_t st = (int32_t)(*(strides + k));
        if (st >= plen / 2) break;
        int32_t m = plen - st;
        for (int32_t i = 0; i < m; i++) *(tmp + i) = (uint8_t)(*(p + i + st) ^ *(p + i));
        uint64_t sc_x = g12_coincidence(tmp, m);
        if (sc_x > best) { best = sc_x; *out_mode = 1u; *out_stride = (uint16_t)st; }
        for (int32_t i = 0; i < m; i++) *(tmp + i) = (uint8_t)(*(p + i + st) - *(p + i));
        uint64_t sc_s = g12_coincidence(tmp, m);
        if (sc_s > best) { best = sc_s; *out_mode = 2u; *out_stride = (uint16_t)st; }
    }
    free(tmp);
}

typedef struct {
    int32_t pos;
    uint16_t score;
    uint16_t state_tag;
} g12_anchor_t;

static inline uint32_t g12_hash64_block(const uint8_t *p) {
    uint64_t a = 0u, b = 0u;
    memcpy(&a, p, 8u);
    memcpy(&b, p + 8, 8u);
    uint64_t mix = (a ^ (b * 11400714819323198485ULL)) * 14029467366897019727ULL;
    return (uint32_t)(mix >> (64u - G12_LTM_BITS));
}

static inline void g12_vip_insert_lfu(g12_anchor_t *slots, uint32_t count, int32_t pos, uint32_t init_score, uint16_t st_tag) {
    uint32_t min_idx = 0u;
    uint32_t min_sc = (slots + 0)->score;
    uint16_t sc16 = (init_score > 65535u) ? 65535u : (uint16_t)init_score;
    for (uint32_t w = 0u; w < count; w++) {
        if ((slots + w)->pos < 0) { (slots + w)->pos = pos; (slots + w)->score = sc16; (slots + w)->state_tag = st_tag; return; }
        if ((slots + w)->score < min_sc) { min_sc = (slots + w)->score; min_idx = w; }
    }
    if (sc16 >= min_sc) {
        (slots + min_idx)->pos = pos;
        (slots + min_idx)->score = sc16;
        (slots + min_idx)->state_tag = st_tag;
    } else {
        (slots + min_idx)->score = (uint16_t)(min_sc >> 1);
    }
}

static inline int32_t g12_dist_bit_cost(int32_t dist) {
    uint32_t dm1 = (uint32_t)(dist - 1);
    if (dm1 < 4u) return 12;
    uint32_t msb = 31u - (uint32_t)__builtin_clz(dm1);
    return 12 + (int32_t)(msb - 1u);
}

static inline void g12_pyramid_vip_search(
    const uint8_t *src, int32_t n, int32_t pos, g12_anchor_t *anchors,
    int32_t *ltm_table, int32_t *near_head, int32_t *near_prev, const int32_t *rep,
    const int32_t *vip_pos, int32_t lit_cost_q3, uint32_t cur_state,
    int32_t *out_len, int32_t *out_dist, int32_t *out_vip_id, int32_t *out_gain
) {
    uint32_t v4 = eulno_rd_le32(src + pos);
    uint32_t v3 = v4 & 0x00FFFFFFu;
    int32_t max_l = n - pos;
    if (max_l > G12_MAX_MATCH) max_l = G12_MAX_MATCH;
    int32_t best_len = 0, best_dist = 0, best_vip = -1, best_gain = 0;
    int32_t avg_b = (lit_cost_q3 + 4) >> 3;
    if (avg_b < 4) avg_b = 4;

    if (max_l >= 4) {
        int32_t wlim = (max_l < 8) ? max_l : 8;
        for (uint32_t wi = 0u; wi < G12_WDICT_COUNT; wi++) {
            const uint8_t *wp = *(G12_WORLD_DICT + wi);
            if (eulno_rd_le32(wp) == v4) {
                int32_t ml = 4;
                while (ml < wlim && *(wp + ml) == *(src + pos + ml)) ml++;
                int32_t gain = ((ml * lit_cost_q3) >> 3) - 10;
                if (gain > best_gain) { best_gain = gain; best_len = ml; best_dist = 0; best_vip = 512 + (int32_t)wi; if (ml == wlim) break; }
            }
        }
    }

    for (int v = 0; v < (int)G12_VIP_SLOTS; v++) {
        int32_t vp = *(vip_pos + v);
        if (vp >= 0 && vp < pos && eulno_rd_le32(src + vp) == v4) {
            if (best_len >= 4 && best_len < max_l && *(src + vp + best_len) != *(src + pos + best_len)) continue;
            int32_t ml = 4;
            while (ml + 8 <= max_l && memcmp(src + vp + ml, src + pos + ml, 8u) == 0) ml += 8;
            while (ml < max_l && *(src + vp + ml) == *(src + pos + ml)) ml++;
            int32_t gain = ((ml * lit_cost_q3) >> 3) - 10;
            if (gain > best_gain) { best_gain = gain; best_len = ml; best_dist = pos - vp; best_vip = v; if (ml == max_l) break; }
        }
    }

    for (int r = 0; r < 8 && best_len < max_l; r++) {
        int32_t d = *(rep + r);
        if (d >= 1 && d <= pos && (eulno_rd_le32(src + pos - d) & 0x00FFFFFFu) == v3) {
            int32_t ml = 3;
            while (ml + 8 <= max_l && memcmp(src + pos - d + ml, src + pos + ml, 8u) == 0) ml += 8;
            while (ml < max_l && *(src + pos - d + ml) == *(src + pos + ml)) ml++;
            int32_t gain = ((ml * lit_cost_q3) >> 3) - (11 + r);
            if (gain > best_gain) { best_gain = gain; best_len = ml; best_dist = d; best_vip = (int)G12_VIP_SLOTS + r; }
        }
    }

    uint32_t h = (v4 * G12_ANCHOR_MULT) >> (32u - G12_ANCHOR_BITS);
    g12_anchor_t *slot = anchors + ((size_t)h * G12_ANCHOR_WAYS);
    int hit_w = -1;
    uint32_t hit_st = cur_state;
    if (best_len < max_l && best_len < 64) {
        for (uint32_t w = 0u; w < G12_ANCHOR_WAYS; w++) {
            int32_t cand = (slot + w)->pos, dist = pos - cand;
            if (cand >= 0 && dist >= 1 && dist <= G12_MAX_DIST && eulno_rd_le32(src + cand) == v4) {
                int32_t dcost = g12_dist_bit_cost(dist);
                int32_t min_worth = (dcost / avg_b) + 1;
                if (min_worth < 4) min_worth = 4;
                if (min_worth > max_l) continue;
                if (best_len >= min_worth && best_len < max_l && *(src + cand + best_len) != *(src + pos + best_len)) continue;
                int32_t ml = 4;
                while (ml + 8 <= max_l && memcmp(src + cand + ml, src + pos + ml, 8u) == 0) ml += 8;
                while (ml < max_l && *(src + cand + ml) == *(src + pos + ml)) ml++;
                int32_t gain = ((ml * lit_cost_q3) >> 3) - dcost;
                if (ml >= min_worth && gain > best_gain) {
                    best_gain = gain; best_len = ml; best_dist = dist; best_vip = -1; hit_w = (int)w;
                    hit_st = (uint32_t)((slot + w)->state_tag & 15u);
                    if (ml == max_l) break;
                }
            }
        }
    }

    uint32_t nh = (v4 * G12_ANCHOR_MULT) >> (32u - G12_NEAR_BITS);
    int32_t ncand = *(near_head + nh);
    *(near_prev + (pos & G12_NEAR_MASK)) = ncand;
    *(near_head + nh) = pos;
    uint32_t nsteps = 0u;
    while (ncand >= 0 && nsteps < G12_NEAR_STEPS && best_len < max_l && best_len < 64) {
        int32_t dist = pos - ncand;
        if (dist <= 0 || dist >= G12_NEAR_WIN) break;
        int32_t dcost = g12_dist_bit_cost(dist);
        int32_t min_near = (dcost / avg_b) + 1;
        if (min_near < 4) min_near = 4;
        if (min_near <= max_l && eulno_rd_le32(src + ncand) == v4) {
            if (best_len < min_near || best_len >= max_l || *(src + ncand + best_len) == *(src + pos + best_len)) {
                int32_t ml = 4;
                while (ml + 8 <= max_l && memcmp(src + ncand + ml, src + pos + ml, 8u) == 0) ml += 8;
                while (ml < max_l && *(src + ncand + ml) == *(src + pos + ml)) ml++;
                int32_t gain = ((ml * lit_cost_q3) >> 3) - dcost;
                if (ml >= min_near && gain > best_gain) {
                    best_gain = gain; best_len = ml; best_dist = dist; best_vip = -1; hit_w = -1;
                    if (ml >= 64) break;
                }
            }
        }
        ncand = *(near_prev + (ncand & G12_NEAR_MASK));
        nsteps++;
    }
    if (max_l >= 16 && best_len < 64) {
        uint32_t lh = g12_hash64_block(src + pos);
        int32_t lcand = *(ltm_table + lh);
        if ((pos & 15) == 0) *(ltm_table + lh) = pos;
        if (lcand >= 0 && (pos - lcand) >= 65536 && (pos - lcand) <= G12_MAX_DIST && eulno_rd_le32(src + lcand) == v4) {
            int32_t ml = 4;
            while (ml + 8 <= max_l && memcmp(src + lcand + ml, src + pos + ml, 8u) == 0) ml += 8;
            while (ml < max_l && *(src + lcand + ml) == *(src + pos + ml)) ml++;
            int32_t dcost = g12_dist_bit_cost(pos - lcand);
            int32_t g = ((ml * lit_cost_q3) >> 3) - dcost;
            if (ml >= 8 && g > best_gain) { best_gain = g; best_len = ml; best_dist = pos - lcand; best_vip = -2; hit_w = -1; }
        }
    }

    if (hit_w >= 0) {
        uint32_t ns = (uint32_t)(slot + hit_w)->score + (uint32_t)best_len;
        (slot + hit_w)->score = (ns > 65535u) ? 65535u : (uint16_t)ns;
    }
    uint16_t tag16 = (uint16_t)((cur_state & 15u) | ((best_len > 255 ? 255 : best_len) << 8));
    *(slot + 3) = *(slot + 2); *(slot + 2) = *(slot + 1); *(slot + 1) = *(slot + 0);
    (slot + 0)->pos = pos; (slot + 0)->score = 4u; (slot + 0)->state_tag = tag16;
    if (best_len >= 5 || ((slot + 4)->pos >= 0 && (pos - (slot + 4)->pos) >= 2048)) {
        g12_vip_insert_lfu(slot + 4, 4u, pos, (uint32_t)(best_len >= 5 ? best_len : 5), tag16);
    }
    if (best_len >= 6 || (slot + 4)->pos < 0 || (pos - (slot + 4)->pos) >= 16384) {
        g12_vip_insert_lfu(slot + 4, 4u, pos, (uint32_t)(best_len >= 6 ? best_len * 2 : 6), tag16);
    }
    (void)hit_st;
    *out_len = best_len; *out_dist = best_dist; *out_vip_id = best_vip; *out_gain = best_gain;
}

static inline uint32_t g12_spatial_ctx16(const uint8_t *buf, int32_t pos, uint32_t after_match, uint8_t mismatch_b) {
    uint32_t p1 = (pos >= 1) ? (uint32_t)(*(buf + pos - 1)) : 0u;
    uint32_t hi = after_match ? (uint32_t)mismatch_b : ((pos >= 2) ? (uint32_t)(*(buf + pos - 2)) : 0u);
    uint32_t col = (uint32_t)(pos & 3);
    return (col << 14) | ((hi >> 2) << 8) | p1;
}

static inline uint32_t g12_stride_ctx16(const uint8_t *buf, int32_t pos, int32_t stride) {
    int32_t st = (stride >= 2) ? stride : 4;
    uint32_t up1 = (pos >= st) ? (uint32_t)(*(buf + pos - st)) : 0u;
    uint32_t up2 = (pos >= st * 2) ? (uint32_t)(*(buf + pos - st * 2)) : 0u;
    uint32_t col = (uint32_t)(pos & 3);
    return (col << 12) | ((up2 >> 4) << 8) | up1;
}


static inline uint8_t g12_emit_lit(const uint8_t *src, int32_t pos, int xor4_lits) {
    uint8_t b = *(src + pos);
    return (xor4_lits && pos >= 4) ? (uint8_t)(b ^ *(src + pos - 4)) : b;
}

static int32_t g12_encode_lz_split(const uint8_t *src, int32_t n, int xor4_lits, uint8_t *dst, int32_t dst_cap) {
    if (n < 32 || n > G12_MAX_DIST || dst_cap < 4096) return -1;
    int32_t tot_w = n, ret_val = -1;
    const uint8_t *work = src;
    size_t anc_elems = (size_t)G12_ANCHOR_SIZE * G12_ANCHOR_WAYS;
    g12_anchor_t *anchors = (g12_anchor_t *)malloc(anc_elems * sizeof(g12_anchor_t));
    int32_t *ltm_table = (int32_t *)malloc((size_t)G12_LTM_SIZE * sizeof(int32_t));
    int32_t *near_head = (int32_t *)malloc((size_t)G12_NEAR_SIZE * sizeof(int32_t));
    int32_t *near_prev = (int32_t *)malloc((size_t)G12_NEAR_WIN * sizeof(int32_t));
    int32_t max_m = (n / 3) + 16;
    size_t byte_part = ((size_t)n + (size_t)max_m * 10u + 64u + 7u) & ~7u;
    size_t ctx_part = ((size_t)n + (size_t)max_m * 2u + 16u) * sizeof(uint16_t);
    uint8_t *arena = (uint8_t *)malloc(byte_part + ctx_part);
    if (!anchors || !ltm_table || !near_head || !near_prev || !arena) goto cleanup;

    for (size_t i = 0; i < anc_elems; i++) { (anchors + i)->pos = -1; (anchors + i)->score = 0u; (anchors + i)->state_tag = 0u; }
    memset(ltm_table, 0xFF, (size_t)G12_LTM_SIZE * sizeof(int32_t));
    memset(near_head, 0xFF, (size_t)G12_NEAR_SIZE * sizeof(int32_t));
    memset(near_prev, 0xFF, (size_t)G12_NEAR_WIN * sizeof(int32_t));

    uint8_t *lits = arena, *ml_lo = lits + n;
    uint8_t *ml_hi = ml_lo + max_m, *dslot = ml_hi + max_m * 2u, *vip_toks = dslot + max_m, *ebits_buf = vip_toks + max_m;
    uint16_t *lit_ctx = (uint16_t *)(arena + byte_part);
    uint16_t *ml_ctx = lit_ctx + n;
    uint16_t *dslot_ctx = ml_ctx + max_m;
    int32_t l_cnt = 0, m_cnt = 0, v_cnt = 0, pos = 0, limit = tot_w - 4;
    int32_t rep[8] = {1, 2, 4, 8, 12, 16, 32, 64}, vip_pos[G12_VIP_SLOTS];
    uint32_t vip_score[G12_VIP_SLOTS];
    for (uint32_t v = 0u; v < G12_VIP_SLOTS; v++) { *(vip_pos + v) = -1; *(vip_score + v) = 0u; }
    uint64_t bit_acc = 0u; int bit_cnt = 0; int32_t eb_bytes = 0;

    g12_flag_enc_t fenc;
    g12_flag_enc_init(&fenc, dst + 32, dst_cap - 32);
    uint32_t f_state = 0u, tok_cnt = 0u, after_match = 0u;
    uint8_t mismatch_b = 0u;
    int32_t lit_cost_q3 = 56;
    uint8_t ctx_last_sym[G12_LIT_CTX_SIZE];
    memset(ctx_last_sym, 0, sizeof(ctx_last_sym));

    int32_t next_check = 262144, last_m_cnt = 0, fast_noise = 0;
    while (pos < tot_w) {
        if (pos >= next_check) {
            fast_noise = ((m_cnt - last_m_cnt) < 64) ? 1 : 0;
            last_m_cnt = m_cnt;
            next_check = pos + 262144;
        }
        int32_t best_len = 0, best_dist = 0, best_vip = -1, best_gain = 0;
        if (pos <= limit && (!fast_noise || (pos & 63) == 0)) {
            g12_pyramid_vip_search(work, tot_w, pos, anchors, ltm_table, near_head, near_prev, rep, vip_pos, lit_cost_q3, f_state, &best_len, &best_dist, &best_vip, &best_gain);
            if (best_len >= G12_MIN_MATCH && best_len < 32 && (pos + 1) <= limit) {
                int32_t l1 = 0, d1 = 0, v1 = -1, g1 = 0;
                g12_pyramid_vip_search(work, tot_w, pos + 1, anchors, ltm_table, near_head, near_prev, rep, vip_pos, lit_cost_q3, f_state, &l1, &d1, &v1, &g1);
                if (g1 > best_gain + ((lit_cost_q3 + 4) >> 3)) {
                    if (g12_flag_enc_bit(&fenc, (f_state << 2) | ((uint32_t)pos & 3u), 0u) != 0) goto cleanup;
                    f_state = g12_next_state(f_state, 0); tok_cnt++;
                    uint32_t lc = g12_spatial_ctx16(work, pos, after_match, mismatch_b); after_match = 0u;
                    uint8_t lb = g12_emit_lit(work, pos, xor4_lits);
                    int32_t est_q3 = (*(ctx_last_sym + lc) == lb) ? 24 : 56;
                    lit_cost_q3 += (est_q3 - lit_cost_q3) >> 5;
                    *(ctx_last_sym + lc) = lb;
                    *(lit_ctx + l_cnt) = (uint16_t)lc; *(lits + l_cnt) = lb; l_cnt++; pos++;
                    best_len = l1; best_dist = d1; best_vip = v1; best_gain = g1;
                }
            }
        }
        if (best_len >= G12_MIN_MATCH) {
            if (g12_flag_enc_bit(&fenc, (f_state << 2) | ((uint32_t)pos & 3u), 1u) != 0) goto cleanup;
            tok_cnt++;
            int32_t match_src = pos - best_dist;
            after_match = 1u;
            if (best_vip >= 512) {
                uint32_t wi = (uint32_t)(best_vip - 512);
                mismatch_b = (best_len < 8) ? *(*(G12_WORLD_DICT + wi) + best_len) : 0u;
            } else {
                mismatch_b = (match_src + best_len < tot_w) ? *(work + match_src + best_len) : 0u;
            }
            uint32_t l_enc = (uint32_t)(best_len - G12_MIN_MATCH);
            if (l_enc < 255u) {
                *(ml_lo + m_cnt) = (uint8_t)l_enc;
            } else {
                *(ml_lo + m_cnt) = 255u;
                uint32_t rem_l = l_enc - 255u;
                *(ml_hi + m_cnt * 2 + 0) = (uint8_t)(rem_l & 0xFFu);
                *(ml_hi + m_cnt * 2 + 1) = (uint8_t)((rem_l >> 8) & 0xFFu);
            }
            if (best_vip >= 512) {
                f_state = g12_next_state(f_state, 3);
                *(dslot + m_cnt) = 242u;
                *(vip_toks + v_cnt) = (uint8_t)((best_vip - 512) & 0xFFu);
                v_cnt++;
                __atomic_fetch_add(&g12_stat_wdict_hits, 1ULL, __ATOMIC_RELAXED);
                __atomic_fetch_add(&g12_stat_wdict_bytes, (uint64_t)best_len, __ATOMIC_RELAXED);
            } else if (best_vip >= 0 && best_vip < (int)G12_VIP_SLOTS) {
                f_state = g12_next_state(f_state, 3);
                *(dslot + m_cnt) = (uint8_t)(240u + ((uint32_t)best_vip >> 8));
                *(vip_toks + v_cnt) = (uint8_t)(best_vip & 0xFFu);
                v_cnt++;
                *(vip_score + best_vip) += (uint32_t)best_len;
                int32_t shadow = match_src + best_len;
                if (shadow < pos) *(vip_pos + best_vip) = shadow;
            } else if (best_vip >= (int)G12_VIP_SLOTS) {
                f_state = g12_next_state(f_state, 2);
                int r_idx = best_vip - (int)G12_VIP_SLOTS;
                *(dslot + m_cnt) = (uint8_t)r_idx;
                int32_t d_keep = *(rep + r_idx);
                for (int r = r_idx; r > 0; r--) *(rep + r) = *(rep + r - 1);
                *(rep + 0) = d_keep;
            } else {
                f_state = g12_next_state(f_state, 1);
                uint8_t sl = 0u, nb = 0u; uint32_t ex = 0u;
                g12_dist_to_slot((uint32_t)(best_dist - 1), &sl, &ex, &nb);
                if (sl >= 14u) {
                    *(dslot + m_cnt) = (uint8_t)((sl << 2) | (ex & 3u));
                    ex >>= 2; nb = (uint8_t)(nb - 2u);
                } else { *(dslot + m_cnt) = sl; }
                if (nb > 0u) {
                    bit_acc |= ((uint64_t)ex << bit_cnt); bit_cnt += (int)nb;
                    while (bit_cnt >= 8) { *(ebits_buf + eb_bytes) = (uint8_t)(bit_acc & 0xFFu); eb_bytes++; bit_acc >>= 8; bit_cnt -= 8; }
                }
                for (int r = 7; r > 0; r--) *(rep + r) = *(rep + r - 1);
                *(rep + 0) = best_dist;
                if (best_len >= 5) {
                    uint32_t min_v = 0u;
                    for (uint32_t v = 1u; v < G12_VIP_SLOTS; v++) if (*(vip_score + v) < *(vip_score + min_v)) min_v = v;
                    uint32_t sc_new = (best_len > 32) ? 32u : (uint32_t)best_len;
                    if (sc_new >= *(vip_score + min_v)) {
                        int32_t shadow = match_src + best_len;
                        *(vip_pos + min_v) = (shadow < pos) ? shadow : match_src;
                        *(vip_score + min_v) = sc_new;
                    } else { *(vip_score + min_v) >>= 1; }
                }
            }
            m_cnt++;
            int32_t ins_end = pos + ((best_len < 16) ? best_len : 16);
            for (int32_t p2 = pos + 1; p2 < ins_end && p2 <= limit; p2++) {
                uint32_t v2 = eulno_rd_le32(work + p2);
                uint32_t nh2 = (v2 * G12_ANCHOR_MULT) >> (32u - G12_NEAR_BITS);
                *(near_prev + (p2 & G12_NEAR_MASK)) = *(near_head + nh2);
                *(near_head + nh2) = p2;
                uint32_t h2 = (v2 * G12_ANCHOR_MULT) >> (32u - G12_ANCHOR_BITS);
                g12_anchor_t *sl2 = anchors + ((size_t)h2 * G12_ANCHOR_WAYS);
                *(sl2 + 3) = *(sl2 + 2); *(sl2 + 2) = *(sl2 + 1); *(sl2 + 1) = *(sl2 + 0);
                (sl2 + 0)->pos = p2; (sl2 + 0)->score = 4u;
                if (((p2 - pos) & 3) == 0 && best_len >= 8) g12_vip_insert_lfu(sl2 + 4, 4u, p2, (uint32_t)best_len, 0u);
            }
            pos += best_len;
        } else {
            if (g12_flag_enc_bit(&fenc, (f_state << 2) | ((uint32_t)pos & 3u), 0u) != 0) goto cleanup;
            f_state = g12_next_state(f_state, 0); tok_cnt++;
            uint32_t lc = g12_spatial_ctx16(work, pos, after_match, mismatch_b); after_match = 0u;
            uint8_t lb = g12_emit_lit(work, pos, xor4_lits);
            int32_t est_q3 = (*(ctx_last_sym + lc) == lb) ? 24 : 56;
            lit_cost_q3 += (est_q3 - lit_cost_q3) >> 5;
            *(ctx_last_sym + lc) = lb;
            *(lit_ctx + l_cnt) = (uint16_t)lc; *(lits + l_cnt) = lb; l_cnt++; pos++;
        }
    }
    if (bit_cnt > 0) { *(ebits_buf + eb_bytes) = (uint8_t)(bit_acc & 0xFFu); eb_bytes++; }
    int32_t f_rc = g12_flag_enc_finish(&fenc, tok_cnt);
    if (f_rc < 4) goto cleanup;
    eulno_wr_le32(dst, (uint32_t)f_rc);
    int32_t out_pos = 32 + f_rc;
    int32_t hi_cnt = 0;
    for (int32_t j = 0; j < m_cnt; j++) {
        uint32_t l_val = (uint32_t)(*(ml_lo + j));
        uint32_t l_bkt = (l_val < 16u) ? l_val : ((l_val < 64u) ? (16u + (l_val >> 2)) : (32u + (l_val >> 4)));
        if (l_bkt > 255u) l_bkt = 255u;
        *(dslot_ctx + j) = (uint16_t)((l_bkt << 8) | ((j > 0) ? (uint32_t)(*(dslot + j - 1)) : 0u));
        *(ml_ctx + j) = (j > 0) ? (uint16_t)(((uint32_t)(*(dslot + j - 1)) << 8) | (uint32_t)(*(ml_lo + j - 1))) : 0u;
        if (*(ml_lo + j) == 255u) {
            *(ml_hi + hi_cnt) = *(ml_hi + j * 2 + 0); hi_cnt++;
            *(ml_hi + hi_cnt) = *(ml_hi + j * 2 + 1); hi_cnt++;
        }
    }
    if (dst_cap < out_pos + eb_bytes + 4096) goto cleanup;
    const uint8_t *parts[6] = {NULL, lits, ml_lo, ml_hi, dslot, vip_toks};
    int32_t plens[6] = {0, l_cnt, m_cnt, hi_cnt, m_cnt, v_cnt};
    int ctx2_flags[6] = {1, 1, 1, 0, 1, 1};
    for (int k = 1; k < 6; k++) {
        const uint16_t *ectx = (k == 1) ? lit_ctx : ((k == 4) ? dslot_ctx : NULL);
        int32_t rc = g12_rc_ctx2_enc(*(parts + k), ectx, *(plens + k), *(ctx2_flags + k), dst + out_pos, dst_cap - out_pos);
        if (rc < 4) goto cleanup;
        eulno_wr_le32(dst + (k * 4), (uint32_t)rc);
        out_pos += rc;
    }
    eulno_wr_le32(dst + 24, (uint32_t)eb_bytes);
    int32_t eb_comp = (eb_bytes > 0) ? g12_rc_ctx2_enc(ebits_buf, NULL, eb_bytes, 1, dst + out_pos, dst_cap - out_pos) : 0;
    if (eb_comp > 0 && eb_comp < eb_bytes) {
        eulno_wr_le32(dst + 28, (uint32_t)eb_comp); out_pos += eb_comp;
    } else {
        if (out_pos + eb_bytes > dst_cap) goto cleanup;
        eulno_wr_le32(dst + 28, 0u);
        if (eb_bytes > 0) memcpy(dst + out_pos, ebits_buf, (size_t)eb_bytes);
        out_pos += eb_bytes;
    }
    ret_val = out_pos;
cleanup:
    free(anchors); free(ltm_table); free(near_head); free(near_prev); free(arena);
    return ret_val;
}
static void g12_bit_transpose_8x8(const uint8_t *src, uint8_t *dst, int32_t n) {
    int32_t blocks = n / 8;
    for (int32_t b = 0; b < blocks; b++) {
        uint64_t x = 0u, out = 0u; memcpy(&x, src + (b * 8), 8u);
        for (int row = 0; row < 8; row++) {
            uint8_t byte_val = (uint8_t)(x >> (row * 8));
            for (int col = 0; col < 8; col++) {
                uint64_t bit = (uint64_t)((byte_val >> col) & 1u);
                out |= (bit << (col * 8 + row));
            }
        }
        memcpy(dst + (b * 8), &out, 8u);
    }
    int32_t rem = n - (blocks * 8);
    if (rem > 0) memcpy(dst + (blocks * 8), src + (blocks * 8), (size_t)rem);
}

static void g12_bc1_sep_inv(const uint8_t *src, uint8_t *dst, int32_t n) {
    int32_t nb = n / 8;
    const uint8_t *pal = src, *idx = src + (nb * 4);
    for (int32_t b = 0; b < nb; b++) {
        const uint8_t *pb = pal + (b * 4);
        uint8_t *db = dst + (b * 8);
        if (b == 0) {
            *(db + 0) = *(pb + 0); *(db + 1) = *(pb + 1);
            *(db + 2) = *(pb + 2); *(db + 3) = *(pb + 3);
        } else {
            const uint8_t *pr = dst + ((b - 1) * 8);
            *(db + 0) = (uint8_t)(*(pb + 0) + *(pr + 0));
            *(db + 1) = (uint8_t)(*(pb + 1) + *(pr + 1));
            *(db + 2) = (uint8_t)(*(pb + 2) + *(pr + 2));
            *(db + 3) = (uint8_t)(*(pb + 3) + *(pr + 3));
        }
        memcpy(db + 4, idx + (b * 4), 4u);
    }
    int32_t rem = n - (nb * 8);
    if (rem > 0) memcpy(dst + (nb * 8), src + (nb * 8), (size_t)rem);
}

static void g12_bc3_sep_inv(const uint8_t *src, uint8_t *dst, int32_t n) {
    int32_t nb = n / 16;
    const uint8_t *ep = src, *ix = src + (nb * 6);
    for (int32_t b = 0; b < nb; b++) {
        const uint8_t *eb = ep + (b * 6), *ib = ix + (b * 10);
        uint8_t *db = dst + (b * 16);
        if (b == 0) {
            *(db + 0) = *(eb + 0); *(db + 1) = *(eb + 1); *(db + 8) = *(eb + 2);
            *(db + 9) = *(eb + 3); *(db + 10) = *(eb + 4); *(db + 11) = *(eb + 5);
        } else {
            const uint8_t *pr = dst + ((b - 1) * 16);
            *(db + 0) = (uint8_t)(*(eb + 0) + *(pr + 0));
            *(db + 1) = (uint8_t)(*(eb + 1) + *(pr + 1));
            *(db + 8) = (uint8_t)(*(eb + 2) + *(pr + 8));
            *(db + 9) = (uint8_t)(*(eb + 3) + *(pr + 9));
            *(db + 10) = (uint8_t)(*(eb + 4) + *(pr + 10));
            *(db + 11) = (uint8_t)(*(eb + 5) + *(pr + 11));
        }
        memcpy(db + 2, ib, 6u);
        memcpy(db + 12, ib + 6, 4u);
    }
    int32_t rem = n - (nb * 16);
    if (rem > 0) memcpy(dst + (nb * 16), src + (nb * 16), (size_t)rem);
}

static void g12_scan_fingerprint(const uint8_t *src, int32_t n, int32_t *out_pitch, int *out_wav_stride, int *out_is_dds) {
    *out_pitch = 0; *out_wav_stride = 0; *out_is_dds = 0;
    if (n < 256) return;
    int32_t wlen = (n < 65536) ? (n - 128) : 65408;
    int zones = (n <= 65536) ? 1 : 16;
    for (int z = 0; z < zones; z++) {
        int64_t base = (zones == 1) ? 0 : (((int64_t)(n - wlen - 128) * z) / (zones - 1));
        for (int32_t i = 0; i < wlen; i++) {
            const uint8_t *p = src + base + i;
            uint32_t sig = eulno_rd_le32(p);
            if (sig == 0x20534444u && eulno_rd_le32(p + 4) == 124u) {
                *out_is_dds = 1;
                if (*out_pitch == 0) {
                    uint32_t width = eulno_rd_le32(p + 16), fourcc = eulno_rd_le32(p + 84);
                    int32_t blk_sz = 0;
                    if (fourcc == 0x31545844u || fourcc == 0x31495441u || fourcc == 0x55344342u || fourcc == 0x53344342u) blk_sz = 8;
                    else if (fourcc == 0x32545844u || fourcc == 0x33545844u || fourcc == 0x34545844u || fourcc == 0x35545844u ||
                             fourcc == 0x32495441u || fourcc == 0x55354342u || fourcc == 0x53354342u || fourcc == 0x30315844u) blk_sz = 16;
                    if (blk_sz > 0 && width >= 4u && width <= 16384u) *out_pitch = (int32_t)(((width + 3u) / 4u) * (uint32_t)blk_sz);
                }
            } else if (sig == 0x46464952u && eulno_rd_le32(p + 8) == 0x45564157u && *out_wav_stride == 0) {
                *out_wav_stride = 4;
                if (eulno_rd_le32(p + 12) == 0x20746D66u) {
                    uint16_t ch = (uint16_t)(*(p + 22)) | ((uint16_t)(*(p + 23)) << 8);
                    uint16_t bps = (uint16_t)(*(p + 34)) | ((uint16_t)(*(p + 35)) << 8);
                    if (ch == 1u && bps == 16u) *out_wav_stride = 2;
                }
            }
        }
    }
}

typedef struct {
    uint16_t flag_probs[48];
    uint16_t kind_probs[12][4];
    uint16_t rep_probs[12][8];
    uint16_t wdict_probs[256];
    uint16_t vip_probs[G12_VIP_SLOTS];
    uint16_t len_choice[2];
    uint16_t len_choice2[2];
    uint16_t len_low[16][8];
    uint16_t len_mid[16][8];
    uint16_t len_high[256];
    uint16_t dslot_probs[16][64];
    uint16_t align_probs[16];
    uint16_t lit_probs[G12_LIT_CTX_SIZE][256];
    uint16_t lit_stride_probs[16384][256];
} g12_bitmodel_t;


static void g12_bitmodel_init(g12_bitmodel_t *bm) {
    uint16_t *p = (uint16_t *)bm;
    size_t cnt = sizeof(g12_bitmodel_t) / sizeof(uint16_t);
    for (size_t i = 0; i < cnt; i++) *(p + i) = 2048u;
}

typedef struct {
    uint8_t *dst;
    int32_t cap;
    int32_t out_pos;
    uint64_t low;
    uint32_t range;
    uint32_t cache;
    uint32_t ff_cnt;
    int started;
} g12_brc_enc_t;

static void g12_brc_enc_init(g12_brc_enc_t *rc, uint8_t *dst, int32_t cap) {
    rc->dst = dst; rc->cap = cap; rc->out_pos = 0;
    rc->low = 0u; rc->range = 0xFFFFFFFFu; rc->cache = 0u; rc->ff_cnt = 0u; rc->started = 0;
}

static inline int g12_brc_bit(g12_brc_enc_t *rc, uint16_t *prob, uint32_t bit, uint32_t shift) {
    uint32_t p = *prob;
    uint32_t bound = (rc->range >> 12) * p;
    if (bit == 0u) {
        rc->range = bound;
        if (shift > 0u) *prob = (uint16_t)(p + ((4096u - p) >> shift));
    } else {
        rc->low += bound;
        rc->range -= bound;
        if (shift > 0u) *prob = (uint16_t)(p - (p >> shift));
    }
    while (rc->range < G12_RC_TOP) {
        if ((rc->low >> 32) != 0u || (uint32_t)rc->low < 0xFF000000u) {
            if (rc->out_pos + (int32_t)rc->ff_cnt + 2 > rc->cap) return -1;
            uint8_t carry = (uint8_t)(rc->low >> 32);
            if (rc->started) { *(rc->dst + rc->out_pos++) = (uint8_t)(rc->cache + carry); } else { rc->started = 1; }
            while (rc->ff_cnt > 0u) { *(rc->dst + rc->out_pos++) = (uint8_t)(0xFFu + carry); rc->ff_cnt--; }
            rc->cache = (uint8_t)((uint32_t)rc->low >> 24);
        } else {
            rc->ff_cnt++;
        }
        rc->low = ((uint32_t)rc->low) << 8;
        rc->range <<= 8;
    }
    return 0;
}

static inline int g12_brc_tree(g12_brc_enc_t *rc, uint16_t *tree, int bits, uint32_t sym, uint32_t shift) {
    uint32_t node = 1u;
    for (int b = bits - 1; b >= 0; b--) {
        uint32_t bit = (sym >> b) & 1u;
        if (g12_brc_bit(rc, tree + node, bit, shift) != 0) return -1;
        node = (node << 1) | bit;
    }
    return 0;
}

static inline int g12_brc_mix_tree_enc(g12_brc_enc_t *rc, uint16_t *t1, uint16_t *t2, uint8_t sym) {
    uint32_t node = 1u;
    for (int b = 7; b >= 0; b--) {
        uint32_t bit = ((uint32_t)sym >> b) & 1u;
        uint32_t p1 = *(t1 + node);
        uint32_t p2 = *(t2 + node);
        uint32_t pmix = (p1 * 5u + p2 * 3u + 4u) >> 3;
        if (pmix < 1u) pmix = 1u;
        if (pmix > 4095u) pmix = 4095u;
        uint16_t tmp_p = (uint16_t)pmix;
        if (g12_brc_bit(rc, &tmp_p, bit, 0u) != 0) return -1;
        if (bit == 0u) {
            *(t1 + node) = (uint16_t)(p1 + ((4096u - p1) >> 4));
            *(t2 + node) = (uint16_t)(p2 + ((4096u - p2) >> 4));
        } else {
            *(t1 + node) = (uint16_t)(p1 - (p1 >> 4));
            *(t2 + node) = (uint16_t)(p2 - (p2 >> 4));
        }
        node = (node << 1) | bit;
    }
    return 0;
}

static int32_t g12_brc_finish(g12_brc_enc_t *rc) {
    for (int k = 0; k < 5; k++) {
        if ((rc->low >> 32) != 0u || (uint32_t)rc->low < 0xFF000000u) {
            if (rc->out_pos + (int32_t)rc->ff_cnt + 2 > rc->cap) return -1;
            uint8_t carry = (uint8_t)(rc->low >> 32);
            *(rc->dst + rc->out_pos++) = (uint8_t)(rc->cache + carry);
            while (rc->ff_cnt > 0u) { *(rc->dst + rc->out_pos++) = (uint8_t)(0xFFu + carry); rc->ff_cnt--; }
            rc->cache = (uint8_t)((uint32_t)rc->low >> 24);
        } else {
            rc->ff_cnt++;
        }
        rc->low = ((uint32_t)rc->low) << 8;
    }
    return rc->out_pos;
}

static int g12_brc_encode_len(g12_brc_enc_t *rc, g12_bitmodel_t *bm, uint32_t l_ctx, int32_t mlen) {
    uint32_t l = (uint32_t)(mlen - G12_MIN_MATCH);
    if (l < 8u) {
        if (g12_brc_bit(rc, bm->len_choice + (l_ctx >> 3), 0u, 4u) != 0) return -1;
        return g12_brc_tree(rc, *(bm->len_low + l_ctx), 3, l, 4u);
    }
    if (g12_brc_bit(rc, bm->len_choice + (l_ctx >> 3), 1u, 4u) != 0) return -1;
    if (l < 16u) {
        if (g12_brc_bit(rc, bm->len_choice2 + (l_ctx >> 3), 0u, 4u) != 0) return -1;
        return g12_brc_tree(rc, *(bm->len_mid + l_ctx), 3, l - 8u, 4u);
    }
    if (g12_brc_bit(rc, bm->len_choice2 + (l_ctx >> 3), 1u, 4u) != 0) return -1;
    uint32_t rem = l - 16u;
    if (rem < 255u) return g12_brc_tree(rc, bm->len_high, 8, rem, 4u);
    if (g12_brc_tree(rc, bm->len_high, 8, 255u, 4u) != 0) return -1;
    uint32_t big = rem - 255u;
    for (int b = 15; b >= 0; b--) {
        uint16_t fixed = 2048u;
        if (g12_brc_bit(rc, &fixed, (big >> b) & 1u, 0u) != 0) return -1;
    }
    return 0;
}

static int32_t g12_encode_state12_bit(const uint8_t *src, int32_t n, int32_t dds_pitch, uint8_t *dst, int32_t dst_cap) {
    if (n < 32 || n > G12_MAX_DIST || dst_cap < 4096) return -1;
    int32_t ret = -1;
    size_t anc_elems = (size_t)G12_ANCHOR_SIZE * G12_ANCHOR_WAYS;
    g12_bitmodel_t *bm = (g12_bitmodel_t *)malloc(sizeof(g12_bitmodel_t));
    g12_anchor_t *anchors = (g12_anchor_t *)malloc(anc_elems * sizeof(g12_anchor_t));
    int32_t *ltm_table = (int32_t *)malloc((size_t)G12_LTM_SIZE * sizeof(int32_t));
    int32_t *near_head = (int32_t *)malloc((size_t)G12_NEAR_SIZE * sizeof(int32_t));
    int32_t *near_prev = (int32_t *)malloc((size_t)G12_NEAR_WIN * sizeof(int32_t));
    if (!bm || !anchors || !ltm_table || !near_head || !near_prev) goto clean20;

    g12_bitmodel_init(bm);
    for (size_t i = 0; i < anc_elems; i++) { (anchors + i)->pos = -1; (anchors + i)->score = 0u; (anchors + i)->state_tag = 0u; }
    memset(ltm_table, 0xFF, (size_t)G12_LTM_SIZE * sizeof(int32_t));
    memset(near_head, 0xFF, (size_t)G12_NEAR_SIZE * sizeof(int32_t));
    memset(near_prev, 0xFF, (size_t)G12_NEAR_WIN * sizeof(int32_t));

    g12_brc_enc_t rc;
    g12_brc_enc_init(&rc, dst, dst_cap);
    uint32_t f_state = 0u, after_match = 0u, prev_ml = 0u, prev_ds = 0u;
    uint8_t mismatch_b = 0u;
    int32_t pos = 0, limit = n - 4, lit_cost_q3 = 56;
    int32_t rep[8] = {1, 2, 4, 8, 12, 16, 32, 64};
    if (dds_pitch >= 16 && dds_pitch < n) {
        *(rep + 4) = dds_pitch; *(rep + 5) = dds_pitch * 2; *(rep + 6) = 8; *(rep + 7) = 16;
    }
    int32_t vip_pos[G12_VIP_SLOTS];
    uint32_t vip_score[G12_VIP_SLOTS];
    for (uint32_t v = 0u; v < G12_VIP_SLOTS; v++) { *(vip_pos + v) = -1; *(vip_score + v) = 0u; }

    int32_t next_chk = 262144, m_cnt = 0, last_mc = 0, fast_noise = 0;
    while (pos < n) {
        if (pos >= next_chk) {
            fast_noise = ((m_cnt - last_mc) < 64) ? 1 : 0;
            last_mc = m_cnt;
            next_chk = pos + 262144;
        }
        int32_t bl = 0, bd = 0, bvip = -1, bg = 0;
        if (pos <= limit && (!fast_noise || (pos & 63) == 0)) {
            g12_pyramid_vip_search(src, n, pos, anchors, ltm_table, near_head, near_prev, rep, vip_pos, lit_cost_q3, f_state, &bl, &bd, &bvip, &bg);
            if (bl >= G12_MIN_MATCH && bl < 32 && (pos + 1) <= limit) {
                int32_t l1 = 0, d1 = 0, v1 = -1, g1 = 0;
                g12_pyramid_vip_search(src, n, pos + 1, anchors, ltm_table, near_head, near_prev, rep, vip_pos, lit_cost_q3, f_state, &l1, &d1, &v1, &g1);
                if (g1 > bg + ((lit_cost_q3 + 4) >> 3)) {
                    if (g12_brc_bit(&rc, bm->flag_probs + ((f_state << 2) | ((uint32_t)pos & 3u)), 0u, 4u) != 0) goto clean20;
                    f_state = g12_next_state(f_state, 0);
                    uint32_t lc = g12_spatial_ctx16(src, pos, after_match, mismatch_b); after_match = 0u;
                    uint32_t ptop = *(*(bm->lit_probs + lc) + 1);
                    int32_t est = (ptop > 3072u || ptop < 1024u) ? 32 : 56;
                    lit_cost_q3 += (est - lit_cost_q3) >> 5;
                    uint32_t sc = g12_stride_ctx16(src, pos, dds_pitch);
                    if (g12_brc_mix_tree_enc(&rc, *(bm->lit_probs + lc), *(bm->lit_stride_probs + sc), *(src + pos)) != 0) goto clean20;
                    pos++;
                    bl = l1; bd = d1; bvip = v1;
                }
            }
        }
        if (bl >= G12_MIN_MATCH) {
            if (g12_brc_bit(&rc, bm->flag_probs + ((f_state << 2) | ((uint32_t)pos & 3u)), 1u, 4u) != 0) goto clean20;
            uint32_t kind = (bvip >= 512) ? 3u : ((bvip >= (int)G12_VIP_SLOTS) ? 0u : ((bvip >= 0) ? 2u : 1u));
            if (g12_brc_tree(&rc, *(bm->kind_probs + f_state), 2, kind, 4u) != 0) goto clean20;
            uint32_t l_ctx = ((kind == 0u) ? 8u : 0u) | (prev_ml & 7u);
            if (g12_brc_encode_len(&rc, bm, l_ctx, bl) != 0) goto clean20;
            prev_ml = (uint32_t)(bl - G12_MIN_MATCH);
            after_match = 1u;
            int32_t ms = pos - bd;
            if (bvip >= 512) {
                uint32_t wi = (uint32_t)(bvip - 512);
                mismatch_b = (bl < 8) ? *(*(G12_WORLD_DICT + wi) + bl) : 0u;
                f_state = g12_next_state(f_state, 3);
                if (g12_brc_tree(&rc, bm->wdict_probs, 8, wi, 4u) != 0) goto clean20;
            } else if (bvip >= (int)G12_VIP_SLOTS) {
                mismatch_b = (ms + bl < n) ? *(src + ms + bl) : 0u;
                f_state = g12_next_state(f_state, 2);
                int r_idx = bvip - (int)G12_VIP_SLOTS;
                if (g12_brc_tree(&rc, *(bm->rep_probs + f_state), 3, (uint32_t)r_idx, 4u) != 0) goto clean20;
                int32_t dk = *(rep + r_idx);
                for (int r = r_idx; r > 0; r--) *(rep + r) = *(rep + r - 1);
                *(rep + 0) = dk;
            } else if (bvip >= 0) {
                mismatch_b = (ms + bl < n) ? *(src + ms + bl) : 0u;
                f_state = g12_next_state(f_state, 3);
                if (g12_brc_tree(&rc, bm->vip_probs, 6, (uint32_t)bvip, 4u) != 0) goto clean20;
                *(vip_score + bvip) += (uint32_t)bl;
                int32_t sh = ms + bl;
                if (sh < pos) *(vip_pos + bvip) = sh;
            } else {
                mismatch_b = (ms + bl < n) ? *(src + ms + bl) : 0u;
                f_state = g12_next_state(f_state, 1);
                uint8_t sl = 0u, nb = 0u; uint32_t ex = 0u;
                g12_dist_to_slot((uint32_t)(bd - 1), &sl, &ex, &nb);
                uint32_t lbkt = (bl == 3) ? 0u : ((bl == 4) ? 1u : ((bl < 12) ? 2u : 3u));
                uint32_t dctx = ((prev_ds & 3u) << 2) | lbkt;
                prev_ds = (uint32_t)sl;
                if (g12_brc_tree(&rc, *(bm->dslot_probs + dctx), 6, sl, 4u) != 0) goto clean20;
                if (nb >= 4u) {
                    for (int b = (int)nb - 1; b >= 4; b--) {
                        uint16_t fixed = 2048u;
                        if (g12_brc_bit(&rc, &fixed, (ex >> b) & 1u, 0u) != 0) goto clean20;
                    }
                    if (g12_brc_tree(&rc, bm->align_probs, 4, ex & 15u, 4u) != 0) goto clean20;
                } else if (nb > 0u) {
                    for (int b = (int)nb - 1; b >= 0; b--) {
                        uint16_t fixed = 2048u;
                        if (g12_brc_bit(&rc, &fixed, (ex >> b) & 1u, 0u) != 0) goto clean20;
                    }
                }
                for (int r = 7; r > 0; r--) *(rep + r) = *(rep + r - 1);
                *(rep + 0) = bd;
                if (bl >= 5) {
                    uint32_t mv = 0u;
                    for (uint32_t v = 1u; v < G12_VIP_SLOTS; v++) if (*(vip_score + v) < *(vip_score + mv)) mv = v;
                    uint32_t scn = (bl > 32) ? 32u : (uint32_t)bl;
                    if (scn >= *(vip_score + mv)) {
                        int32_t sh = ms + bl;
                        *(vip_pos + mv) = (sh < pos) ? sh : ms;
                        *(vip_score + mv) = scn;
                    } else { *(vip_score + mv) >>= 1; }
                }
            }
            m_cnt++;
            int32_t ins_end = pos + ((bl < 16) ? bl : 16);
            for (int32_t p2 = pos + 1; p2 < ins_end && p2 <= limit; p2++) {
                uint32_t v2 = eulno_rd_le32(src + p2);
                uint32_t nh2 = (v2 * G12_ANCHOR_MULT) >> (32u - G12_NEAR_BITS);
                *(near_prev + (p2 & G12_NEAR_MASK)) = *(near_head + nh2);
                *(near_head + nh2) = p2;
                uint32_t h2 = (v2 * G12_ANCHOR_MULT) >> (32u - G12_ANCHOR_BITS);
                g12_anchor_t *sl2 = anchors + ((size_t)h2 * G12_ANCHOR_WAYS);
                *(sl2 + 3) = *(sl2 + 2); *(sl2 + 2) = *(sl2 + 1); *(sl2 + 1) = *(sl2 + 0);
                (sl2 + 0)->pos = p2; (sl2 + 0)->score = 4u;
                if (((p2 - pos) & 3) == 0 && bl >= 8) g12_vip_insert_lfu(sl2 + 4, 4u, p2, (uint32_t)bl, 0u);
            }
            pos += bl;
        } else {
            if (g12_brc_bit(&rc, bm->flag_probs + ((f_state << 2) | ((uint32_t)pos & 3u)), 0u, 4u) != 0) goto clean20;
            f_state = g12_next_state(f_state, 0);
            uint32_t lc = g12_spatial_ctx16(src, pos, after_match, mismatch_b); after_match = 0u;
            uint32_t ptop = *(*(bm->lit_probs + lc) + 1);
            int32_t est = (ptop > 3072u || ptop < 1024u) ? 32 : 56;
            lit_cost_q3 += (est - lit_cost_q3) >> 5;
            uint32_t sc = g12_stride_ctx16(src, pos, dds_pitch);
            if (g12_brc_mix_tree_enc(&rc, *(bm->lit_probs + lc), *(bm->lit_stride_probs + sc), *(src + pos)) != 0) goto clean20;
            pos++;
        }
    }
    ret = g12_brc_finish(&rc);
clean20:
    free(bm); free(anchors); free(ltm_table); free(near_head); free(near_prev);
    return ret;
}

typedef struct {
    const uint8_t *src;
    int32_t slen;
    int32_t in_pos;
    uint32_t range;
    uint32_t code;
} g12_brc_dec_t;

static void g12_brc_dec_init(g12_brc_dec_t *rc, const uint8_t *src, int32_t slen) {
    rc->src = src; rc->slen = slen; rc->in_pos = 0; rc->range = 0xFFFFFFFFu; rc->code = 0u;
    for (int k = 0; k < 4; k++) {
        uint8_t b = (rc->in_pos < slen) ? *(src + rc->in_pos++) : 0u;
        rc->code = (rc->code << 8) | b;
    }
}

static inline uint32_t g12_brc_dec_bit(g12_brc_dec_t *rc, uint16_t *prob, uint32_t shift) {
    uint32_t p = *prob;
    uint32_t bound = (rc->range >> 12) * p;
    uint32_t bit;
    if (rc->code < bound) {
        rc->range = bound;
        if (shift > 0u) *prob = (uint16_t)(p + ((4096u - p) >> shift));
        bit = 0u;
    } else {
        rc->code -= bound;
        rc->range -= bound;
        if (shift > 0u) *prob = (uint16_t)(p - (p >> shift));
        bit = 1u;
    }
    while (rc->range < G12_RC_TOP) {
        rc->range <<= 8;
        uint8_t nb = (rc->in_pos < rc->slen) ? *(rc->src + rc->in_pos++) : 0u;
        rc->code = (rc->code << 8) | nb;
    }
    return bit;
}

static inline uint32_t g12_brc_dec_tree(g12_brc_dec_t *rc, uint16_t *tree, int bits, uint32_t shift) {
    uint32_t node = 1u;
    for (int b = 0; b < bits; b++) {
        uint32_t bit = g12_brc_dec_bit(rc, tree + node, shift);
        node = (node << 1) | bit;
    }
    return node - (1u << bits);
}

static inline uint8_t g12_brc_mix_tree_dec(g12_brc_dec_t *rc, uint16_t *t1, uint16_t *t2) {
    uint32_t node = 1u;
    for (int b = 0; b < 8; b++) {
        uint32_t p1 = *(t1 + node);
        uint32_t p2 = *(t2 + node);
        uint32_t pmix = (p1 * 5u + p2 * 3u + 4u) >> 3;
        if (pmix < 1u) pmix = 1u;
        if (pmix > 4095u) pmix = 4095u;
        uint16_t tmp_p = (uint16_t)pmix;
        uint32_t bit = g12_brc_dec_bit(rc, &tmp_p, 0u);
        if (bit == 0u) {
            *(t1 + node) = (uint16_t)(p1 + ((4096u - p1) >> 4));
            *(t2 + node) = (uint16_t)(p2 + ((4096u - p2) >> 4));
        } else {
            *(t1 + node) = (uint16_t)(p1 - (p1 >> 4));
            *(t2 + node) = (uint16_t)(p2 - (p2 >> 4));
        }
        node = (node << 1) | bit;
    }
    return (uint8_t)(node & 0xFFu);
}

static int32_t g12_brc_decode_len(g12_brc_dec_t *rc, g12_bitmodel_t *bm, uint32_t l_ctx) {
    if (g12_brc_dec_bit(rc, bm->len_choice + (l_ctx >> 3), 4u) == 0u) {
        return (int32_t)g12_brc_dec_tree(rc, *(bm->len_low + l_ctx), 3, 4u) + G12_MIN_MATCH;
    }
    if (g12_brc_dec_bit(rc, bm->len_choice2 + (l_ctx >> 3), 4u) == 0u) {
        return (int32_t)g12_brc_dec_tree(rc, *(bm->len_mid + l_ctx), 3, 4u) + 8 + G12_MIN_MATCH;
    }
    uint32_t hi = g12_brc_dec_tree(rc, bm->len_high, 8, 4u);
    if (hi < 255u) return (int32_t)hi + 16 + G12_MIN_MATCH;
    uint32_t big = 0u;
    for (int b = 15; b >= 0; b--) {
        uint16_t fixed = 2048u;
        big = (big << 1) | g12_brc_dec_bit(rc, &fixed, 0u);
    }
    return (int32_t)(big + 255u + 16u) + G12_MIN_MATCH;
}

static int32_t g12_decode_state12_bit(const uint8_t *src, int32_t slen, int32_t dds_pitch, uint8_t *dst, int32_t exp_n) {
    if (!src || !dst || slen < 5 || exp_n < 0) return -1;
    g12_bitmodel_t *bm = (g12_bitmodel_t *)malloc(sizeof(g12_bitmodel_t));
    if (!bm) return -1;
    g12_bitmodel_init(bm);
    g12_brc_dec_t rc;
    g12_brc_dec_init(&rc, src, slen);
    uint32_t f_state = 0u, after_match = 0u, prev_ml = 0u, prev_ds = 0u;
    uint8_t mismatch_b = 0u;
    int32_t pos = 0, ret = -2;
    int32_t rep[8] = {1, 2, 4, 8, 12, 16, 32, 64};
    if (dds_pitch >= 16 && dds_pitch < exp_n) {
        *(rep + 4) = dds_pitch; *(rep + 5) = dds_pitch * 2; *(rep + 6) = 8; *(rep + 7) = 16;
    }
    int32_t vip_pos[G12_VIP_SLOTS];
    uint32_t vip_score[G12_VIP_SLOTS];
    for (uint32_t v = 0u; v < G12_VIP_SLOTS; v++) { *(vip_pos + v) = -1; *(vip_score + v) = 0u; }

    while (pos < exp_n) {
        uint32_t is_m = g12_brc_dec_bit(&rc, bm->flag_probs + ((f_state << 2) | ((uint32_t)pos & 3u)), 4u);
        if (is_m) {
            uint32_t kind = g12_brc_dec_tree(&rc, *(bm->kind_probs + f_state), 2, 4u);
            uint32_t l_ctx = ((kind == 0u) ? 8u : 0u) | (prev_ml & 7u);
            int32_t bl = g12_brc_decode_len(&rc, bm, l_ctx);
            prev_ml = (uint32_t)(bl - G12_MIN_MATCH);
            after_match = 1u;
            if (kind == 3u) {
                f_state = g12_next_state(f_state, 3);
                uint32_t wi = g12_brc_dec_tree(&rc, bm->wdict_probs, 8, 4u);
                if (wi >= G12_WDICT_COUNT || bl > 8 || pos + bl > exp_n) goto dclean20;
                for (int32_t k = 0; k < bl; k++) *(dst + pos + k) = *(*(G12_WORLD_DICT + wi) + k);
                mismatch_b = (bl < 8) ? *(*(G12_WORLD_DICT + wi) + bl) : 0u;
            } else if (kind == 0u) {
                f_state = g12_next_state(f_state, 2);
                uint32_t rid = g12_brc_dec_tree(&rc, *(bm->rep_probs + f_state), 3, 4u);
                int32_t dist = *(rep + rid);
                for (int r = (int)rid; r > 0; r--) *(rep + r) = *(rep + r - 1);
                *(rep + 0) = dist;
                int32_t so = pos - dist;
                if (so < 0 || pos + bl > exp_n) goto dclean20;
                for (int32_t k = 0; k < bl; k++) *(dst + pos + k) = *(dst + so + k);
                mismatch_b = (so + bl < exp_n) ? *(dst + so + bl) : 0u;
            } else if (kind == 2u) {
                f_state = g12_next_state(f_state, 3);
                uint32_t vid = g12_brc_dec_tree(&rc, bm->vip_probs, 6, 4u);
                int32_t so = *(vip_pos + vid);
                *(vip_score + vid) += (uint32_t)bl;
                int32_t sh = so + bl;
                if (sh < pos) *(vip_pos + vid) = sh;
                if (so < 0 || pos + bl > exp_n) goto dclean20;
                for (int32_t k = 0; k < bl; k++) *(dst + pos + k) = *(dst + so + k);
                mismatch_b = (so + bl < exp_n) ? *(dst + so + bl) : 0u;
            } else {
                f_state = g12_next_state(f_state, 1);
                uint32_t lbkt = (bl == 3) ? 0u : ((bl == 4) ? 1u : ((bl < 12) ? 2u : 3u));
                uint32_t dctx = ((prev_ds & 3u) << 2) | lbkt;
                uint8_t sl = (uint8_t)g12_brc_dec_tree(&rc, *(bm->dslot_probs + dctx), 6, 4u);
                prev_ds = (uint32_t)sl;
                uint8_t nb = g12_slot_ebits(sl);
                uint32_t ex = 0u;
                if (nb >= 4u) {
                    uint32_t hi = 0u;
                    for (int b = (int)nb - 1; b >= 4; b--) {
                        uint16_t fixed = 2048u;
                        hi = (hi << 1) | g12_brc_dec_bit(&rc, &fixed, 0u);
                    }
                    uint32_t lo4 = g12_brc_dec_tree(&rc, bm->align_probs, 4, 4u);
                    ex = (hi << 4) | lo4;
                } else if (nb > 0u) {
                    for (int b = (int)nb - 1; b >= 0; b--) {
                        uint16_t fixed = 2048u;
                        ex = (ex << 1) | g12_brc_dec_bit(&rc, &fixed, 0u);
                    }
                }
                uint8_t dummy = 0u;
                int32_t dist = (int32_t)(g12_slot_to_dist(sl, ex, &dummy) + 1u);
                for (int r = 7; r > 0; r--) *(rep + r) = *(rep + r - 1);
                *(rep + 0) = dist;
                int32_t so = pos - dist;
                if (so < 0 || pos + bl > exp_n) goto dclean20;
                for (int32_t k = 0; k < bl; k++) *(dst + pos + k) = *(dst + so + k);
                mismatch_b = (so + bl < exp_n) ? *(dst + so + bl) : 0u;
                if (bl >= 5) {
                    uint32_t mv = 0u;
                    for (uint32_t v = 1u; v < G12_VIP_SLOTS; v++) if (*(vip_score + v) < *(vip_score + mv)) mv = v;
                    uint32_t scn = (bl > 32) ? 32u : (uint32_t)bl;
                    if (scn >= *(vip_score + mv)) {
                        int32_t sh = so + bl;
                        *(vip_pos + mv) = (sh < pos) ? sh : so;
                        *(vip_score + mv) = scn;
                    } else { *(vip_score + mv) >>= 1; }
                }
            }
            pos += bl;
        } else {
            f_state = g12_next_state(f_state, 0);
            uint32_t lc = g12_spatial_ctx16(dst, pos, after_match, mismatch_b); after_match = 0u;
            uint32_t sc = g12_stride_ctx16(dst, pos, dds_pitch);
            *(dst + pos) = g12_brc_mix_tree_dec(&rc, *(bm->lit_probs + lc), *(bm->lit_stride_probs + sc));
            pos++;
        }
    }
    if (pos == exp_n) ret = 0;
dclean20:
    free(bm);
    return ret;
}


EULNO_EXPORT int32_t eulno_g12_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap) {
    if (!dst || n < 0 || n > G12_MAX_DIST || dst_cap < 11) return -1;
    memcpy(dst, "EZF2", 4u);
    if (n == 0) { *(dst + 4) = 0u; eulno_wr_le16(dst + 5, 0u); eulno_wr_le32(dst + 7, 0u); return 11; }
    if (!src) return -1;
    int skip_full_lz = 0;
    if (n >= 2097152) {
        int32_t qlen = 32768;
        uint8_t *qout = (uint8_t *)malloc((size_t)qlen + 4096u);
        if (qout) {
            int hit_sectors = 0;
            for (int s = 0; s < 16; s++) {
                int64_t off = ((int64_t)(n - qlen) * s) / 15;
                int32_t rq = g12_encode_lz_split(src + off, qlen, 0, qout, qlen + 4096);
                if (rq > 0 && rq < qlen - 256) {
                    hit_sectors++;
                    if (hit_sectors >= 3) break;
                }
            }
            if (hit_sectors < 3) skip_full_lz = 1;
            free(qout);
        }
    }
    int32_t best_len = -1; uint8_t best_mode = 255u; uint16_t best_stride = 0u;
    int32_t fp_pitch = 0; int fp_wav_st = 0, fp_dds = 0;
    if (!skip_full_lz && n >= 256) g12_scan_fingerprint(src, n, &fp_pitch, &fp_wav_st, &fp_dds);
    (void)fp_dds;
    if (!skip_full_lz && dst_cap > 11) {
        if (fp_wav_st == 0) {
            int32_t s12_len = g12_encode_state12_bit(src, n, fp_pitch, dst + 11, dst_cap - 11);
            if (s12_len > 0 && (11 + s12_len) < n) {
                best_len = 11 + s12_len; best_mode = 20u;
                best_stride = (fp_pitch > 0 && fp_pitch <= 65535) ? (uint16_t)fp_pitch : 0u;
            }
        }
        if (fp_wav_st == 0 && (best_len < 0 || ((int64_t)best_len * 100) > ((int64_t)n * 94))) {
            uint8_t *m4_out = (uint8_t *)malloc((size_t)n + 65536u);
            if (m4_out) {
                int32_t lz_len = g12_encode_lz_split(src, n, 0, m4_out, n + 65536);
                if (lz_len > 0 && (11 + lz_len) < n && (best_len < 0 || (11 + lz_len) < best_len) && (11 + lz_len) <= dst_cap) {
                    memcpy(dst + 11, m4_out, (size_t)lz_len); best_len = 11 + lz_len; best_mode = 4u; best_stride = 0u;
                }
                free(m4_out);
            }
        }
        if (fp_wav_st > 0 && n >= 4096) {
            uint8_t *w_in = (uint8_t *)malloc((size_t)n), *w_out = (uint8_t *)malloc((size_t)n + 65536u);
            if (w_in && w_out) {
                int32_t st = (int32_t)fp_wav_st;
                memcpy(w_in, src, (size_t)st);
                for (int32_t i = st; i + 1 < n; i += 2) {
                    int16_t cur_s = (int16_t)((uint16_t)(*(src + i)) | ((uint16_t)(*(src + i + 1)) << 8));
                    int16_t prv_s = (int16_t)((uint16_t)(*(src + i - st)) | ((uint16_t)(*(src + i - st + 1)) << 8));
                    uint16_t diff_u = (uint16_t)(cur_s - prv_s);
                    *(w_in + i) = (uint8_t)(diff_u & 0xFFu);
                    *(w_in + i + 1) = (uint8_t)(diff_u >> 8);
                }
                if (((n - st) & 1) != 0) *(w_in + n - 1) = *(src + n - 1);
                int32_t w_len = g12_encode_state12_bit(w_in, n, st, w_out, n + 65536);
                if (w_len > 0 && (11 + w_len) < n && (best_len < 0 || (11 + w_len) < best_len) && (11 + w_len) <= dst_cap) {
                    memcpy(dst + 11, w_out, (size_t)w_len); best_len = 11 + w_len; best_mode = 10u; best_stride = (uint16_t)st;
                }
            }
            free(w_in); free(w_out);
        }
    }
    if (!skip_full_lz && fp_wav_st == 0 && n >= 64 && dst_cap > 11) {
        int32_t plen = (n < 65536) ? n : 65536;
        const uint8_t *probe_src = src + ((n - plen) / 2);
        uint8_t *probe_tmp = (uint8_t *)malloc((size_t)plen);
        int run_mode6 = 0, run_mode5 = 0;
        if (probe_tmp) {
            uint64_t base_c = g12_coincidence(probe_src, plen);
            for (int32_t i = 4; i < plen; i++) *(probe_tmp + i) = (uint8_t)(*(probe_src + i) ^ *(probe_src + i - 4));
            run_mode6 = (g12_coincidence(probe_tmp + 4, plen - 4) > (base_c + (base_c >> 2)));
            g12_bit_transpose_8x8(probe_src, probe_tmp, plen);
            run_mode5 = (g12_coincidence(probe_tmp, plen) > (base_c + (base_c >> 2)));
            free(probe_tmp);
        }
        if (run_mode6) {
            uint8_t *x4_out = (uint8_t *)malloc((size_t)n + 65536u);
            if (x4_out) {
                int32_t x4_len = g12_encode_lz_split(src, n, 1, x4_out, n + 65536);
                if (x4_len > 0 && (11 + x4_len) < n && (best_len < 0 || (11 + x4_len) < best_len) && (11 + x4_len) <= dst_cap) {
                    memcpy(dst + 11, x4_out, (size_t)x4_len); best_len = 11 + x4_len; best_mode = 6u; best_stride = 4u;
                }
                free(x4_out);
            }
        }
        if (run_mode5) {
            uint8_t *bt_in = (uint8_t *)malloc((size_t)n), *bt_out = (uint8_t *)malloc((size_t)n + 65536u);
            if (bt_in && bt_out) {
                g12_bit_transpose_8x8(src, bt_in, n);
                int32_t bt_len = g12_encode_lz_split(bt_in, n, 0, bt_out, n + 65536);
                if (bt_len > 0 && (11 + bt_len) < n && (best_len < 0 || (11 + bt_len) < best_len) && (11 + bt_len) <= dst_cap) {
                    memcpy(dst + 11, bt_out, (size_t)bt_len); best_len = 11 + bt_len; best_mode = 5u; best_stride = 8u;
                }
            }
            free(bt_in); free(bt_out);
        }
        if (best_len < 0 || ((int64_t)best_len * 100) > ((int64_t)n * 72)) {
            uint8_t dm = 0u; uint16_t dst_st = 0u;
            g12_select_stride(src, n, &dm, &dst_st);
            int32_t st = (int32_t)dst_st;
            uint8_t *dl_in = (uint8_t *)malloc((size_t)n);
            if (dl_in && (dm == 1u || dm == 2u) && st >= 1 && st < n) {
                uint64_t base_c = g12_coincidence(probe_src, plen);
                memcpy(dl_in, src, (size_t)st);
                if (dm == 1u) { for (int32_t i = st; i < n; i++) *(dl_in + i) = (uint8_t)(*(src + i) ^ *(src + i - st)); }
                else { for (int32_t i = st; i < n; i++) *(dl_in + i) = (uint8_t)(*(src + i) - *(src + i - st)); }
                uint64_t new_c = g12_coincidence(dl_in + ((n - plen) / 2), plen);
                if (new_c > (base_c * 2u)) {
                    uint8_t *dl_out = (uint8_t *)malloc((size_t)n + 65536u);
                    if (dl_out) {
                        int32_t dl_len = g12_encode_lz_split(dl_in, n, 0, dl_out, n + 65536);
                        if (dl_len > 0 && (11 + dl_len) < n && (best_len < 0 || (11 + dl_len) < best_len) && (11 + dl_len) <= dst_cap) {
                            memcpy(dst + 11, dl_out, (size_t)dl_len); best_len = 11 + dl_len;
                            best_mode = (dm == 1u) ? 9u : 8u; best_stride = dst_st;
                        }
                        free(dl_out);
                    }
                }
            }
            free(dl_in);
        }
    }
    if (best_len < 0 || ((int64_t)best_len * 100) > ((int64_t)n * 80)) {
        uint8_t s_mode = 0u; uint16_t stride = 0u;
        g12_select_stride(src, n, &s_mode, &stride);
        uint8_t *folded = (uint8_t *)malloc((size_t)n), *tmp_r = (uint8_t *)malloc((size_t)n + 1024u);
        if (folded && tmp_r) {
            int32_t st = (int32_t)stride;
            if (s_mode == 1u && st > 0 && st < n) {
                memcpy(folded, src, (size_t)st);
                for (int32_t i = st; i < n; i++) *(folded + i) = (uint8_t)(*(src + i) ^ *(src + i - st));
            } else if (s_mode == 2u && st > 0 && st < n) {
                memcpy(folded, src, (size_t)st);
                for (int32_t i = st; i < n; i++) *(folded + i) = (uint8_t)(*(src + i) - *(src + i - st));
            } else { s_mode = 0u; stride = 0u; memcpy(folded, src, (size_t)n); }
            int32_t r_len = eulno_rans256_enc(folded, n, tmp_r, n + 1024);
            if (r_len >= 4 && (11 + r_len) < n && (best_len < 0 || (11 + r_len) < best_len) && 11 + r_len <= dst_cap) {
                memcpy(dst + 11, tmp_r, (size_t)r_len); best_len = 11 + r_len; best_mode = s_mode; best_stride = stride;
            }
        }
        free(folded); free(tmp_r);
    }
    if (best_len > 0 && best_len < n) {
        *(dst + 4) = best_mode; eulno_wr_le16(dst + 5, best_stride); eulno_wr_le32(dst + 7, (uint32_t)n);
        return best_len;
    }
    if (dst_cap < 11 + n) return -2;
    *(dst + 4) = 255u; eulno_wr_le16(dst + 5, 0u); eulno_wr_le32(dst + 7, (uint32_t)n);
    memcpy(dst + 11, src, (size_t)n);
    return 11 + n;
}

static int32_t g12_decode_lz_split(const uint8_t *src, int32_t src_len, int xor4_lits, uint8_t *dst, int32_t expected_n) {
    if (src_len < 32) return -1;
    uint32_t clens[6], eb_bytes = eulno_rd_le32(src + 24), eb_comp = eulno_rd_le32(src + 28);
    uint32_t eb_stored = (eb_comp > 0u) ? eb_comp : eb_bytes;
    uint64_t total_c = 32u + (uint64_t)eb_stored;
    for (int k = 0; k < 6; k++) { *(clens + k) = eulno_rd_le32(src + k * 4); if (*(clens + k) < 4u) return -2; total_c += *(clens + k); }
    if (total_c != (uint64_t)src_len) return -2;
    const uint8_t *cptr[6]; int32_t ulens[6]; uint64_t tot_u = 0u; int32_t off = 32;
    for (int k = 0; k < 6; k++) {
        *(cptr + k) = src + off; uint32_t u = eulno_rd_le32(*(cptr + k));
        if (k != 0 && u > (uint32_t)expected_n) return -3;
        *(ulens + k) = (int32_t)u;
        if (k >= 2) tot_u += u;
        off += (int32_t)(*(clens + k));
    }
    if (*(ulens + 2) != *(ulens + 4)) return -3;
    const uint8_t *eb_raw = src + off;

    uint8_t *work = dst;
    uint8_t *ubuf = (uint8_t *)malloc((size_t)((tot_u + eb_bytes) > 0u ? (tot_u + eb_bytes) : 1u));
    if (!ubuf) return -4;

    uint8_t *uptr[6] = {NULL, NULL, NULL, NULL, NULL, NULL}; size_t uoff = 0u;
    int ctx2_flags[6] = {1, 1, 1, 0, 1, 1};
    g12_rc_stream_t lit_rc = {0};
    int dec_order[4] = {2, 3, 4, 5};
    if (*(ulens + 1) > 0 && g12_rc_stream_init(&lit_rc, *(cptr + 1), (int32_t)(*(clens + 1)), (size_t)G12_LIT_CTX_SIZE) != 0) {
        free(ubuf); return -5;
    }
    for (int idx = 0; idx < 4; idx++) {
        int k = *(dec_order + idx);
        *(uptr + k) = ubuf + uoff;
        if (k == 4 && *(ulens + 4) > 0) {
            g12_rc_stream_t ds_rc = {0};
            if (g12_rc_stream_init(&ds_rc, *(cptr + 4), (int32_t)(*(clens + 4)), (size_t)G12_LIT_CTX_SIZE) != 0) {
                free(lit_rc.probs); free(ubuf); return -5;
            }
            uint8_t prev_ds = 0u;
            for (int32_t j = 0; j < *(ulens + 4); j++) {
                uint32_t l_val = (uint32_t)(*(*(uptr + 2) + j));
                uint32_t l_bkt = (l_val < 16u) ? l_val : ((l_val < 64u) ? (16u + (l_val >> 2)) : (32u + (l_val >> 4)));
                if (l_bkt > 255u) l_bkt = 255u;
                uint32_t c_ds = (l_bkt << 8) | (uint32_t)prev_ds;
                prev_ds = g12_rc_stream_sym(&ds_rc, c_ds);
                *(*(uptr + 4) + j) = prev_ds;
            }
            free(ds_rc.probs);
        } else {
            if (g12_rc_ctx2_dec(*(cptr + k), (int32_t)(*(clens + k)), *(ctx2_flags + k), *(uptr + k), *(ulens + k)) != 0) {
                free(lit_rc.probs); free(ubuf); return -5;
            }
        }
        uoff += (size_t)(*(ulens + k));
    }
    const uint8_t *ebits_buf = eb_raw;
    if (eb_comp > 0u) {
        uint8_t *eb_dec = ubuf + uoff;
        if (g12_rc_ctx2_dec(eb_raw, (int32_t)eb_comp, 1, eb_dec, (int32_t)eb_bytes) != 0) {
            free(lit_rc.probs); free(ubuf); return -5;
        }
        ebits_buf = eb_dec;
    }

    g12_flag_dec_t fdec;
    g12_flag_dec_init(&fdec, *(cptr + 0), (int32_t)(*(clens + 0)));
    uint32_t f_state = 0u, tok_i = 0u, tot_toks = (uint32_t)(*(ulens + 0)), after_match = 0u;
    uint8_t mismatch_b = 0u;
    int32_t l_i = 0, m_i = 0, hi_i = 0, v_i = 0, out_pos = 0, tot_w = expected_n;
    int32_t rep[8] = {1, 2, 4, 8, 12, 16, 32, 64}, vip_pos[G12_VIP_SLOTS];
    uint32_t vip_score[G12_VIP_SLOTS];
    for (uint32_t v = 0u; v < G12_VIP_SLOTS; v++) { *(vip_pos + v) = -1; *(vip_score + v) = 0u; }
    uint64_t bit_acc = 0u; int bit_cnt = 0; uint32_t eb_pos = 0u;

    while (out_pos < tot_w) {
        if (tok_i >= tot_toks) { free(lit_rc.probs); free(ubuf); return -6; }
        uint32_t is_match = g12_flag_dec_bit(&fdec, (f_state << 2) | ((uint32_t)out_pos & 3u));
        tok_i++;
        if (is_match) {
            if (m_i >= *(ulens + 2)) { free(lit_rc.probs); free(ubuf); return -6; }
            uint32_t l_enc = (uint32_t)(*(*(uptr + 2) + m_i));
            if (l_enc == 255u) {
                if (hi_i + 2 > *(ulens + 3)) { free(lit_rc.probs); free(ubuf); return -6; }
                l_enc = 255u + (uint32_t)(*(*(uptr + 3) + hi_i)) + ((uint32_t)(*(*(uptr + 3) + hi_i + 1)) << 8);
                hi_i += 2;
            }
            int32_t mlen = (int32_t)l_enc + G12_MIN_MATCH;
            uint8_t ds = *(*(uptr + 4) + m_i);
            m_i++;
            int32_t src_off = -1;
            if (ds == 242u) {
                f_state = g12_next_state(f_state, 3);
                if (v_i >= *(ulens + 5)) { free(lit_rc.probs); free(ubuf); return -6; }
                uint32_t wi = (uint32_t)(*(*(uptr + 5) + v_i));
                v_i++;
                if (wi >= G12_WDICT_COUNT || mlen > 8 || out_pos + mlen > tot_w) { free(lit_rc.probs); free(ubuf); return -7; }
                for (int32_t k = 0; k < mlen; k++) *(work + out_pos + k) = *(*(G12_WORLD_DICT + wi) + k);
                after_match = 1u;
                mismatch_b = (mlen < 8) ? *(*(G12_WORLD_DICT + wi) + mlen) : 0u;
                out_pos += mlen;
                continue;
            } else if (ds == 240u || ds == 241u) {
                f_state = g12_next_state(f_state, 3);
                if (v_i >= *(ulens + 5)) { free(lit_rc.probs); free(ubuf); return -6; }
                uint32_t vid = (((uint32_t)(ds - 240u)) << 8) | (uint32_t)(*(*(uptr + 5) + v_i));
                v_i++;
                if (vid >= G12_VIP_SLOTS) { free(lit_rc.probs); free(ubuf); return -7; }
                src_off = *(vip_pos + vid);
                *(vip_score + vid) += (uint32_t)mlen;
                int32_t shadow = src_off + mlen;
                if (shadow < out_pos) *(vip_pos + vid) = shadow;
            } else if (ds < 8u) {
                f_state = g12_next_state(f_state, 2);
                int32_t dist = *(rep + ds);
                for (int r = (int)ds; r > 0; r--) *(rep + r) = *(rep + r - 1);
                *(rep + 0) = dist;
                src_off = out_pos - dist;
            } else {
                f_state = g12_next_state(f_state, 1);
                if (ds > 239u) { free(lit_rc.probs); free(ubuf); return -7; }
                uint8_t sl = ds; uint32_t low2 = 0u; int has_align = 0;
                if (ds >= 56u) { sl = (uint8_t)(ds >> 2); low2 = (uint32_t)(ds & 3u); has_align = 1; }
                uint8_t nb = g12_slot_ebits(sl);
                uint8_t read_nb = has_align ? (uint8_t)(nb - 2u) : nb;
                while (bit_cnt < (int)read_nb) {
                    if (eb_pos >= eb_bytes) { free(lit_rc.probs); free(ubuf); return -7; }
                    bit_acc |= ((uint64_t)(*(ebits_buf + eb_pos)) << bit_cnt); eb_pos++; bit_cnt += 8;
                }
                uint32_t ex = (read_nb > 0u) ? (uint32_t)(bit_acc & ((1ULL << read_nb) - 1ULL)) : 0u;
                bit_acc >>= read_nb; bit_cnt -= (int)read_nb;
                if (has_align) ex = (ex << 2) | low2;
                uint8_t dummy = 0u;
                int32_t dist = (int32_t)(g12_slot_to_dist(sl, ex, &dummy) + 1u);
                for (int r = 7; r > 0; r--) *(rep + r) = *(rep + r - 1);
                *(rep + 0) = dist;
                src_off = out_pos - dist;
                if (mlen >= 5) {
                    uint32_t min_v = 0u;
                    for (uint32_t v = 1u; v < G12_VIP_SLOTS; v++) if (*(vip_score + v) < *(vip_score + min_v)) min_v = v;
                    uint32_t sc_new = (mlen > 32) ? 32u : (uint32_t)mlen;
                    if (sc_new >= *(vip_score + min_v)) {
                        int32_t shadow = src_off + mlen;
                        *(vip_pos + min_v) = (shadow < out_pos) ? shadow : src_off;
                        *(vip_score + min_v) = sc_new;
                    } else { *(vip_score + min_v) >>= 1; }
                }
            }
            if (src_off < 0 || src_off >= out_pos || out_pos + mlen > tot_w) { free(lit_rc.probs); free(ubuf); return -7; }
            for (int32_t k = 0; k < mlen; k++) *(work + out_pos + k) = *(work + src_off + k);
            after_match = 1u;
            mismatch_b = (src_off + mlen < tot_w) ? *(work + src_off + mlen) : 0u;
            out_pos += mlen;
        } else {
            f_state = g12_next_state(f_state, 0);
            if (l_i >= *(ulens + 1)) { free(lit_rc.probs); free(ubuf); return -6; }
            uint8_t sym = g12_rc_stream_sym(&lit_rc, g12_spatial_ctx16(work, out_pos, after_match, mismatch_b));
            after_match = 0u;
            *(work + out_pos) = (xor4_lits && out_pos >= 4) ? (uint8_t)(sym ^ *(work + out_pos - 4)) : sym;
            out_pos++; l_i++;
        }
    }
    int ok = (tok_i == tot_toks && l_i == *(ulens + 1) && m_i == *(ulens + 2) && hi_i == *(ulens + 3) && v_i == *(ulens + 5) && out_pos == tot_w);
    free(lit_rc.probs); free(ubuf); return ok ? 0 : -8;
}
EULNO_EXPORT int32_t eulno_g12_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n) {
    if (!src || src_len < 11 || expected_n < 0 || expected_n > G12_MAX_DIST) return -1;
    if (memcmp(src, "EZF2", 4u) != 0) return -1;
    uint8_t mode = *(src + 4); int32_t st = (int32_t)eulno_rd_le16(src + 5); uint32_t orig_len = eulno_rd_le32(src + 7);
    if ((int32_t)orig_len != expected_n) return -1;
    if (expected_n == 0) return (src_len == 11) ? 0 : -1;
    if (!dst) return -1;
    const uint8_t *body = src + 11; int32_t body_len = src_len - 11;
    if (mode == 255u) { if (body_len != expected_n) return -2; memcpy(dst, body, (size_t)expected_n); return 0; }
    if (mode == 20u) return g12_decode_state12_bit(body, body_len, st, dst, expected_n);
    if (mode == 4u) return g12_decode_lz_split(body, body_len, 0, dst, expected_n);
    if (mode == 6u) return g12_decode_lz_split(body, body_len, 1, dst, expected_n);
    if (mode == 5u) {
        int32_t rc = g12_decode_lz_split(body, body_len, 0, dst, expected_n);
        if (rc != 0) return rc;
        g12_bit_transpose_8x8(dst, dst, expected_n);
        return 0;
    }
    if (mode == 11u || mode == 12u) {
        uint8_t *tmp = (uint8_t *)malloc((size_t)expected_n);
        if (!tmp) return -4;
        int32_t rc = g12_decode_lz_split(body, body_len, 0, tmp, expected_n);
        if (rc != 0) { free(tmp); return rc; }
        if (mode == 11u) g12_bc1_sep_inv(tmp, dst, expected_n);
        else g12_bc3_sep_inv(tmp, dst, expected_n);
        free(tmp);
        return 0;
    }
    if (mode == 10u) {
        int32_t rc = g12_decode_state12_bit(body, body_len, st, dst, expected_n);
        if (rc != 0) return rc;
        if ((st == 2 || st == 4) && expected_n >= st + 2) {
            for (int32_t i = st; i + 1 < expected_n; i += 2) {
                int16_t diff_s = (int16_t)((uint16_t)(*(dst + i)) | ((uint16_t)(*(dst + i + 1)) << 8));
                int16_t prv_s = (int16_t)((uint16_t)(*(dst + i - st)) | ((uint16_t)(*(dst + i - st + 1)) << 8));
                uint16_t rec_u = (uint16_t)(prv_s + diff_s);
                *(dst + i) = (uint8_t)(rec_u & 0xFFu);
                *(dst + i + 1) = (uint8_t)(rec_u >> 8);
            }
        }
        return 0;
    }
    if (mode == 8u || mode == 9u) {
        int32_t rc = g12_decode_lz_split(body, body_len, 0, dst, expected_n);
        if (rc != 0) return rc;
        if (mode == 9u && st > 0 && st < expected_n) {
            for (int32_t i = st; i < expected_n; i++) *(dst + i) = (uint8_t)(*(dst + i) ^ *(dst + i - st));
        } else if (mode == 8u && st > 0 && st < expected_n) {
            for (int32_t i = st; i < expected_n; i++) *(dst + i) = (uint8_t)(*(dst + i) + *(dst + i - st));
        }
        return 0;
    }
    if (eulno_rans256_dec(body, body_len, dst, expected_n) != 0) return -3;
    if (mode == 0u || st == 0) return 0;
    if (st < 0 || st >= expected_n) return -4;
    if (mode == 1u) { for (int32_t i = st; i < expected_n; i++) *(dst + i) = (uint8_t)(*(dst + i) ^ *(dst + i - st)); return 0; }
    if (mode == 2u) { for (int32_t i = st; i < expected_n; i++) *(dst + i) = (uint8_t)(*(dst + i) + *(dst + i - st)); return 0; }
    return -5;
}

EULNO_EXPORT int32_t eulno_g12_encode_with_dict(
    const uint8_t *dict, int32_t dict_len, const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap
) {
    if (!dict || dict_len < 65536 || !src || n < 4096 || !dst || dst_cap < 11 + n) {
        return eulno_g12_encode(src, n, dst, dst_cap);
    }
    int64_t tot64 = (int64_t)dict_len + (int64_t)n;
    if (tot64 > (int64_t)G12_MAX_DIST) return eulno_g12_encode(src, n, dst, dst_cap);
    int32_t tot_n = (int32_t)tot64;
    uint8_t *comb = (uint8_t *)malloc((size_t)tot_n);
    uint8_t *tmp_out = (uint8_t *)malloc((size_t)tot_n + 65536u);
    if (!comb || !tmp_out) { free(comb); free(tmp_out); return eulno_g12_encode(src, n, dst, dst_cap); }
    memcpy(comb, dict, (size_t)dict_len);
    memcpy(comb + dict_len, src, (size_t)n);

    int32_t fp_pitch = 0; int fp_wav_st = 0, fp_dds = 0;
    g12_scan_fingerprint(src, n, &fp_pitch, &fp_wav_st, &fp_dds);
    (void)fp_wav_st; (void)fp_dds;

    int32_t best_len = -1;
    int32_t s21_len = g12_encode_state12_bit(comb, tot_n, fp_pitch, tmp_out, tot_n + 65536);
    if (s21_len > 0 && (15 + s21_len) < n && (15 + s21_len) <= dst_cap) {
        memcpy(dst, "EZF2", 4u);
        *(dst + 4) = 21u;
        uint16_t st16 = (fp_pitch > 0 && fp_pitch <= 65535) ? (uint16_t)fp_pitch : 0u;
        eulno_wr_le16(dst + 5, st16);
        eulno_wr_le32(dst + 7, (uint32_t)n);
        eulno_wr_le32(dst + 11, (uint32_t)dict_len);
        memcpy(dst + 15, tmp_out, (size_t)s21_len);
        best_len = 15 + s21_len;
    }
    free(comb); free(tmp_out);
    if (best_len > 0) return best_len;
    return eulno_g12_encode(src, n, dst, dst_cap);
}

EULNO_EXPORT int32_t eulno_g12_decode_with_dict(
    const uint8_t *dict, int32_t dict_len, const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n
) {
    if (!src || src_len < 11 || expected_n < 0) return -1;
    if (memcmp(src, "EZF2", 4u) == 0 && *(src + 4) == 21u) {
        if (src_len < 15 || !dict || !dst) return -1;
        int32_t st = (int32_t)eulno_rd_le16(src + 5);
        uint32_t orig_len = eulno_rd_le32(src + 7);
        uint32_t d_len = eulno_rd_le32(src + 11);
        if ((int32_t)orig_len != expected_n || (int32_t)d_len != dict_len) return -1;
        int32_t tot_n = dict_len + expected_n;
        uint8_t *comb = (uint8_t *)malloc((size_t)tot_n);
        if (!comb) return -4;
        int32_t rc = g12_decode_state12_bit(src + 15, src_len - 15, st, comb, tot_n);
        if (rc != 0 || memcmp(comb, dict, (size_t)dict_len) != 0) { free(comb); return -6; }
        memcpy(dst, comb + dict_len, (size_t)expected_n);
        free(comb);
        return 0;
    }
    return eulno_g12_decode(src, src_len, dst, expected_n);
}
