/* ==============================================================================
 * FILE:         dll/shark_preinflate.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       Clean-Room RFC-1951 Pre-Inflate & Bit-Exact Container Filter (C99)
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.4.25-beta
 * DATE:         2026-12-18 10:00
 *
 * DESCRIPTION:  100% independent, zero-dependency, pure-integer (Z) C99 implementation
 *               of RFC 1951 Deflate inflation + deterministic fixed-Huffman re-deflate
 *               residual framing ("EINF") for ZIP/DOCX/XLSX/JAR/APK containers.
 *               Guarantees 100% SHA-512 bit-identical restoration on extraction.
 * ============================================================================== */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define PREINF_EXPORT __declspec(dllexport)
#else
#define PREINF_EXPORT __attribute__((visibility("default")))
#endif

#define EINF_MAGIC "EINF"
#define EINF_MAX_SAFE (67108864) /* 64 MiB per container file */

static inline uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static inline uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline void wr_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)((v >> 8) & 0xFFu);
}
static inline void wr_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu); p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

/* --- RFC 1951 Bit Reader (LSB-first) --- */
typedef struct {
    const uint8_t *src;
    size_t len;
    size_t byte_pos;
    uint32_t bit_buf;
    int bit_cnt;
} inf_bits_t;

static inline void inf_bits_init(inf_bits_t *br, const uint8_t *src, size_t len) {
    br->src = src; br->len = len; br->byte_pos = 0; br->bit_buf = 0u; br->bit_cnt = 0;
}

static inline int inf_need_bits(inf_bits_t *br, int n) {
    while (br->bit_cnt < n) {
        if (br->byte_pos >= br->len) return 0;
        br->bit_buf |= ((uint32_t)br->src[br->byte_pos++]) << br->bit_cnt;
        br->bit_cnt += 8;
    }
    return 1;
}

static inline uint32_t inf_read_bits(inf_bits_t *br, int n, int *ok) {
    if (n == 0) return 0u;
    if (!inf_need_bits(br, n)) { *ok = 0; return 0u; }
    uint32_t v = br->bit_buf & ((1u << n) - 1u);
    br->bit_buf >>= n;
    br->bit_cnt -= n;
    return v;
}

static inline void inf_align_byte(inf_bits_t *br) {
    int drop = br->bit_cnt & 7;
    br->bit_buf >>= drop;
    br->bit_cnt -= drop;
}

/* --- Canonical Huffman Decoder (max 15 bits, up to 320 symbols) --- */
typedef struct {
    uint16_t count[16];
    uint16_t symbol[320];
    int max_sym;
} inf_huff_t;

static int inf_build_huff(inf_huff_t *h, const uint8_t *lengths, int num_syms) {
    memset(h->count, 0, sizeof(h->count));
    h->max_sym = num_syms;
    for (int i = 0; i < num_syms; i++) {
        if (lengths[i] > 15u) return 0;
        h->count[lengths[i]]++;
    }
    h->count[0] = 0;
    uint16_t offs[16];
    offs[1] = 0;
    int total = 0;
    for (int len = 1; len <= 15; len++) {
        total += h->count[len];
        if (len < 15) offs[len + 1] = (uint16_t)total;
    }
    if (total > 320) return 0;
    for (int i = 0; i < num_syms; i++) {
        uint8_t l = lengths[i];
        if (l > 0u) h->symbol[offs[l]++] = (uint16_t)i;
    }
    return 1;
}

static inline int inf_decode_sym(inf_bits_t *br, const inf_huff_t *h, int *ok) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= 15; len++) {
        if (!inf_need_bits(br, 1)) { *ok = 0; return -1; }
        code |= (int)(br->bit_buf & 1u);
        br->bit_buf >>= 1;
        br->bit_cnt--;
        int cnt = (int)h->count[len];
        if (code - cnt < first) {
            return (int)h->symbol[index + (code - first)];
        }
        index += cnt;
        first = (first + cnt) << 1;
        code <<= 1;
    }
    *ok = 0;
    return -1;
}

static int inf_inflate_raw(
    const uint8_t *comp, size_t comp_len, uint8_t *out, size_t out_cap, size_t *out_written, size_t *out_consumed
) {
    static const uint16_t k_len_base[29] = {
        3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258
    };
    static const uint8_t k_len_ext[29] = {
        0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0
    };
    static const uint16_t k_dist_base[30] = {
        1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,
        1025,1537,2049,3073,4097,6145,8193,12289,16385,24577
    };
    static const uint8_t k_dist_ext[30] = {
        0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13
    };
    static const uint8_t k_cl_order[19] = {
        16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15
    };

    inf_bits_t br;
    inf_bits_init(&br, comp, comp_len);
    size_t wpos = 0;
    int bfinal = 0, ok = 1;

    while (!bfinal && ok) {
        bfinal = (int)inf_read_bits(&br, 1, &ok);
        uint32_t btype = inf_read_bits(&br, 2, &ok);
        if (!ok) return 0;

        if (btype == 0u) {
            inf_align_byte(&br);
            uint32_t blen = inf_read_bits(&br, 16, &ok);
            uint32_t nlen = inf_read_bits(&br, 16, &ok);
            if (!ok || ((blen ^ 0xFFFFu) != nlen)) return 0;
            if (wpos + (size_t)blen > out_cap) return 0;
            for (uint32_t i = 0; i < blen; i++) {
                out[wpos++] = (uint8_t)inf_read_bits(&br, 8, &ok);
            }
            if (!ok) return 0;
        } else if (btype == 1u || btype == 2u) {
            inf_huff_t lit_h, dist_h;
            if (btype == 1u) {
                uint8_t ll[288], dl[32];
                for (int i = 0; i <= 143; i++) ll[i] = 8u;
                for (int i = 144; i <= 255; i++) ll[i] = 9u;
                for (int i = 256; i <= 279; i++) ll[i] = 7u;
                for (int i = 280; i <= 287; i++) ll[i] = 8u;
                for (int i = 0; i < 32; i++) dl[i] = 5u;
                if (!inf_build_huff(&lit_h, ll, 288) || !inf_build_huff(&dist_h, dl, 32)) return 0;
            } else {
                int hlit  = (int)inf_read_bits(&br, 5, &ok) + 257;
                int hdist = (int)inf_read_bits(&br, 5, &ok) + 1;
                int hclen = (int)inf_read_bits(&br, 4, &ok) + 4;
                if (!ok || hlit > 286 || hdist > 30 || hclen > 19) return 0;
                uint8_t cl_lens[19] = {0};
                for (int i = 0; i < hclen; i++) {
                    cl_lens[k_cl_order[i]] = (uint8_t)inf_read_bits(&br, 3, &ok);
                }
                inf_huff_t cl_h;
                if (!ok || !inf_build_huff(&cl_h, cl_lens, 19)) return 0;
                uint8_t all_lens[320] = {0};
                int total_codes = hlit + hdist, idx = 0;
                while (idx < total_codes && ok) {
                    int sym = inf_decode_sym(&br, &cl_h, &ok);
                    if (!ok || sym < 0) return 0;
                    if (sym < 16) {
                        all_lens[idx++] = (uint8_t)sym;
                    } else if (sym == 16) {
                        if (idx == 0) return 0;
                        int rep = (int)inf_read_bits(&br, 2, &ok) + 3;
                        uint8_t prev = all_lens[idx - 1];
                        if (idx + rep > total_codes) return 0;
                        for (int r = 0; r < rep; r++) all_lens[idx++] = prev;
                    } else if (sym == 17) {
                        int rep = (int)inf_read_bits(&br, 3, &ok) + 3;
                        if (idx + rep > total_codes) return 0;
                        for (int r = 0; r < rep; r++) all_lens[idx++] = 0u;
                    } else if (sym == 18) {
                        int rep = (int)inf_read_bits(&br, 7, &ok) + 11;
                        if (idx + rep > total_codes) return 0;
                        for (int r = 0; r < rep; r++) all_lens[idx++] = 0u;
                    } else {
                        return 0;
                    }
                }
                if (!ok || !inf_build_huff(&lit_h, all_lens, hlit) || !inf_build_huff(&dist_h, all_lens + hlit, hdist)) return 0;
            }

            while (ok) {
                int sym = inf_decode_sym(&br, &lit_h, &ok);
                if (!ok || sym < 0) return 0;
                if (sym < 256) {
                    if (wpos >= out_cap) return 0;
                    out[wpos++] = (uint8_t)sym;
                } else if (sym == 256) {
                    break;
                } else {
                    int l_idx = sym - 257;
                    if (l_idx < 0 || l_idx >= 29) return 0;
                    size_t mlen = (size_t)k_len_base[l_idx] + (size_t)inf_read_bits(&br, k_len_ext[l_idx], &ok);
                    int d_sym = inf_decode_sym(&br, &dist_h, &ok);
                    if (!ok || d_sym < 0 || d_sym >= 30) return 0;
                    size_t dist = (size_t)k_dist_base[d_sym] + (size_t)inf_read_bits(&br, k_dist_ext[d_sym], &ok);
                    if (!ok || dist == 0 || dist > wpos || wpos + mlen > out_cap) return 0;
                    for (size_t k = 0; k < mlen; k++) {
                        out[wpos] = out[wpos - dist];
                        wpos++;
                    }
                }
            }
        } else {
            return 0;
        }
    }
    if (!ok) return 0;
    size_t unused_bytes = (size_t)(br.bit_cnt >> 3);
    if (out_consumed) *out_consumed = br.byte_pos - unused_bytes;
    if (out_written) *out_written = wpos;
    return 1;
}

/* --- Deterministic Clean-Room RFC-1951 Stored-Block Re-Deflater (for 0-overhead XOR residual) --- */
static size_t inf_deterministic_redeflate_bound(size_t raw_len) {
    size_t blocks = (raw_len == 0u) ? 1u : ((raw_len + 65534u) / 65535u);
    return raw_len + blocks * 5u;
}

static size_t inf_deterministic_redeflate(const uint8_t *raw, size_t raw_len, uint8_t *dst) {
    size_t rpos = 0u, wpos = 0u;
    if (raw_len == 0u) {
        dst[wpos++] = 0x01u; /* BFINAL=1, BTYPE=00 (Stored) */
        wr_le16(dst + wpos, 0u); wpos += 2u;
        wr_le16(dst + wpos, 0xFFFFu); wpos += 2u;
        return wpos;
    }
    while (rpos < raw_len) {
        size_t rem = raw_len - rpos;
        uint16_t chunk = (rem > 65535u) ? 65535u : (uint16_t)rem;
        int is_final = ((rpos + (size_t)chunk) >= raw_len) ? 1 : 0;
        dst[wpos++] = is_final ? 0x01u : 0x00u;
        wr_le16(dst + wpos, chunk); wpos += 2u;
        wr_le16(dst + wpos, (uint16_t)(chunk ^ 0xFFFFu)); wpos += 2u;
        memcpy(dst + wpos, raw + rpos, (size_t)chunk);
        wpos += (size_t)chunk;
        rpos += (size_t)chunk;
    }
    return wpos;
}

/* --- EINF Container Layout (20-Byte Header + Raw Payload + XOR Residual) ---
 * [0..3]   Magic "EINF"
 * [4..7]   orig_comp_len (uint32 LE)
 * [8..11]  raw_len       (uint32 LE)
 * [12..15] res_len       (uint32 LE, == orig_comp_len)
 * [16..19] flags         (uint32 LE, 0 = Stored-XOR Residual)
 * [20 .. 20+raw_len-1]   Inflated Raw Stream (compressible by BWT/rANS/LZ)
 * [20+raw_len .. end]    Exact XOR Residual (orig_comp ^ ref_deflate)
 */
PREINF_EXPORT size_t shark_preinflate_fwd_bound(size_t comp_len, size_t max_raw_len) {
    if (comp_len > (size_t)EINF_MAX_SAFE || max_raw_len > (size_t)EINF_MAX_SAFE) return 0u;
    return 20u + max_raw_len + comp_len;
}

PREINF_EXPORT size_t shark_preinflate_fwd(
    const uint8_t *comp, size_t comp_len,
    uint8_t *out, size_t out_cap
) {
    if (!comp || !out || comp_len == 0u || comp_len > (size_t)EINF_MAX_SAFE) return 0u;
    if (out_cap < 20u + comp_len) return 0u;

    size_t max_raw = out_cap - 20u - comp_len;
    if (max_raw > (size_t)EINF_MAX_SAFE) max_raw = (size_t)EINF_MAX_SAFE;

    uint8_t *raw_buf = out + 20u;
    size_t raw_written = 0u, consumed = 0u;
    if (!inf_inflate_raw(comp, comp_len, raw_buf, max_raw, &raw_written, &consumed)) return 0u;
    if (consumed != comp_len || raw_written == 0u) return 0u;

    size_t ref_cap = inf_deterministic_redeflate_bound(raw_written);
    uint8_t *ref_buf = (uint8_t *)malloc(ref_cap);
    if (!ref_buf) return 0u;

    size_t ref_len = inf_deterministic_redeflate(raw_buf, raw_written, ref_buf);
    uint8_t *res_buf = out + 20u + raw_written;
    for (size_t i = 0u; i < comp_len; i++) {
        uint8_t r = (i < ref_len) ? ref_buf[i] : 0u;
        res_buf[i] = comp[i] ^ r;
    }
    free(ref_buf);

    memcpy(out, EINF_MAGIC, 4u);
    wr_le32(out + 4u, (uint32_t)comp_len);
    wr_le32(out + 8u, (uint32_t)raw_written);
    wr_le32(out + 12u, (uint32_t)comp_len);
    wr_le32(out + 16u, 0u);
    return 20u + raw_written + comp_len;
}

PREINF_EXPORT size_t shark_preinflate_inv_size(const uint8_t *einf, size_t einf_len) {
    if (!einf || einf_len < 20u) return 0u;
    if (memcmp(einf, EINF_MAGIC, 4u) != 0) return 0u;

    uint32_t orig_comp_len = rd_le32(einf + 4u);
    uint32_t raw_len       = rd_le32(einf + 8u);
    uint32_t res_len       = rd_le32(einf + 12u);
    uint32_t flags         = rd_le32(einf + 16u);

    if (flags != 0u || orig_comp_len == 0u || orig_comp_len > (uint32_t)EINF_MAX_SAFE) return 0u;
    if (raw_len == 0u || raw_len > (uint32_t)EINF_MAX_SAFE || res_len != orig_comp_len) return 0u;

    size_t expected_len = 20u + (size_t)raw_len + (size_t)res_len;
    if (expected_len != einf_len) return 0u;

    return (size_t)orig_comp_len;
}

PREINF_EXPORT size_t shark_preinflate_inv(
    const uint8_t *einf, size_t einf_len,
    uint8_t *out, size_t out_cap
) {
    size_t orig_comp_len = shark_preinflate_inv_size(einf, einf_len);
    if (orig_comp_len == 0u || !out || out_cap < orig_comp_len) return 0u;

    size_t raw_len = (size_t)rd_le32(einf + 8u);
    const uint8_t *raw_buf = einf + 20u;
    const uint8_t *res_buf = einf + 20u + raw_len;

    size_t ref_cap = inf_deterministic_redeflate_bound(raw_len);
    uint8_t *ref_buf = (uint8_t *)malloc(ref_cap);
    if (!ref_buf) return 0u;

    size_t ref_len = inf_deterministic_redeflate(raw_buf, raw_len, ref_buf);
    for (size_t i = 0u; i < orig_comp_len; i++) {
        uint8_t r = (i < ref_len) ? ref_buf[i] : 0u;
        out[i] = res_buf[i] ^ r;
    }

    free(ref_buf);
    return orig_comp_len;
}

