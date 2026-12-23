/* ==============================================================================
 * FILE:         dll/shark_deduplicate.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * CODENAME:     EULNO
 * PROJECT:      enshark (.elp8) - Deterministic Integer & Neural Compression Engine
 * MODULE:       Native C99 Phase-Free Rolling-Hash Copy Deduplicator (Cached HT)
 * VERSION:      v2.1.0-beta
 *
 * DESCRIPTION:  100% pure-integer (Z) C99 phase-free 32-byte Gear-hash CDC
 *               anchor deduplicator with 8-way linear-probing hash cache (HtSlot),
 *               64-bit word bidirectional match expansion, and C99 hit-dict packer.
 * ============================================================================== */

#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
  #define SHARK_API __declspec(dllexport)
#else
  #define SHARK_API __attribute__((visibility("default")))
#endif

#define HT_BITS 20
#define HT_SIZE (1U << HT_BITS)
#define HT_MASK (HT_SIZE - 1U)

typedef struct {
    uint64_t key;
    uint32_t pos;
    uint8_t  used;
} HtSlot;

typedef struct {
    uint64_t dst_off;
    uint64_t src_off;
    uint64_t len;
} AnchorSpan;

static uint64_t g_gear[256];
static int g_gear_init = 0;

static void init_gear_table(void) {
    if (g_gear_init) return;
    for (uint32_t i = 0; i < 256; ++i) {
        uint64_t x = (uint64_t)i * 0x9E3779B97F4A7C15ULL + 0xBF58476D1CE4E5B9ULL;
        x ^= (x >> 30);
        x *= 0xBF58476D1CE4E5B9ULL;
        x ^= (x >> 27);
        x *= 0x94D049BB133111EBULL;
        x ^= (x >> 31);
        g_gear[i] = x;
    }
    g_gear_init = 1;
}

SHARK_API void* shark_anchor_build_ht(
    const uint8_t* ref_buf,
    uint64_t ref_len,
    uint64_t cdc_mask
) {
    if (!ref_buf || ref_len < 32) return NULL;
    init_gear_table();
    HtSlot* ht = (HtSlot*)calloc(HT_SIZE, sizeof(HtSlot));
    if (!ht) return NULL;

    uint64_t h = 0;
    for (uint64_t i = 0; i < ref_len; ++i) {
        h = (h << 1) ^ g_gear[ref_buf[i]];
        if (i >= 31 && (h & cdc_mask) == 0) {
            uint64_t start_pos = i - 31;
            if (start_pos <= 0xFFFFFFFFULL) {
                uint32_t slot = (uint32_t)((h >> 12) & HT_MASK);
                for (uint32_t probe = 0; probe < 8; ++probe) {
                    uint32_t idx = (slot + probe) & HT_MASK;
                    if (!ht[idx].used) {
                        ht[idx].key = h;
                        ht[idx].pos = (uint32_t)start_pos;
                        ht[idx].used = 1;
                        break;
                    }
                    if (ht[idx].key == h) {
                        break;
                    }
                }
            }
        }
    }
    return (void*)ht;
}

SHARK_API void shark_anchor_free_ht(void* ht_ptr) {
    if (ht_ptr) {
        free(ht_ptr);
    }
}

SHARK_API int32_t shark_anchor_scan_cached(
    const void* ht_ptr,
    const uint8_t* ref_buf,
    uint64_t ref_len,
    const uint8_t* tgt_buf,
    uint64_t tgt_len,
    uint64_t cdc_mask,
    uint64_t min_copy_len,
    AnchorSpan* out_spans,
    int32_t max_spans,
    uint64_t* out_saved_bytes
) {
    if (!ht_ptr || !ref_buf || !tgt_buf || !out_spans || !out_saved_bytes || max_spans <= 0) {
        return -1;
    }
    *out_saved_bytes = 0;
    if (ref_len < 32 || tgt_len < min_copy_len || min_copy_len < 32) {
        return 0;
    }

    init_gear_table();
    const HtSlot* ht = (const HtSlot*)ht_ptr;
    int32_t span_cnt = 0;
    uint64_t saved = 0;
    uint64_t covered_until = 0;
    uint64_t ht_h = 0;

    for (uint64_t i = 0; i < tgt_len; ++i) {
        ht_h = (ht_h << 1) ^ g_gear[tgt_buf[i]];
        if (i < 31 || (ht_h & cdc_mask) != 0) {
            continue;
        }
        uint64_t tp = i - 31;
        if (tp < covered_until) {
            continue;
        }
        uint32_t slot = (uint32_t)((ht_h >> 12) & HT_MASK);
        uint64_t best_slen = 0;
        uint64_t best_dst = 0;
        uint64_t best_src = 0;

        for (uint32_t probe = 0; probe < 8; ++probe) {
            uint32_t idx = (slot + probe) & HT_MASK;
            if (!ht[idx].used) {
                break;
            }
            if (ht[idx].key != ht_h) {
                continue;
            }
            uint64_t rp = (uint64_t)ht[idx].pos;
            if (rp > ref_len - 32 || tp > tgt_len - 32) {
                continue;
            }
            if (memcmp(ref_buf + rp, tgt_buf + tp, 32) != 0) {
                continue;
            }

            uint64_t back = 0;
            uint64_t max_b = (tp - covered_until < rp) ? (tp - covered_until) : rp;
            while (back + 8 <= max_b) {
                uint64_t w_ref = 0, w_tgt = 0;
                memcpy(&w_ref, ref_buf + rp - back - 8, 8);
                memcpy(&w_tgt, tgt_buf + tp - back - 8, 8);
                if (w_ref != w_tgt) break;
                back += 8;
            }
            while (back < max_b && ref_buf[rp - back - 1] == tgt_buf[tp - back - 1]) {
                back += 1;
            }

            uint64_t fwd = 32;
            uint64_t max_f = (tgt_len - tp < ref_len - rp) ? (tgt_len - tp) : (ref_len - rp);
            while (fwd + 8 <= max_f) {
                uint64_t w_ref = 0, w_tgt = 0;
                memcpy(&w_ref, ref_buf + rp + fwd, 8);
                memcpy(&w_tgt, tgt_buf + tp + fwd, 8);
                if (w_ref != w_tgt) break;
                fwd += 8;
            }
            while (fwd < max_f && ref_buf[rp + fwd] == tgt_buf[tp + fwd]) {
                fwd += 1;
            }

            uint64_t slen = back + fwd;
            if (slen > best_slen) {
                best_slen = slen;
                best_dst = tp - back;
                best_src = rp - back;
            }
        }

        if (best_slen >= min_copy_len) {
            if (span_cnt < max_spans) {
                out_spans[span_cnt].dst_off = best_dst;
                out_spans[span_cnt].src_off = best_src;
                out_spans[span_cnt].len = best_slen;
                span_cnt++;
                saved += best_slen;
                covered_until = best_dst + best_slen;
            } else {
                break;
            }
        }
    }

    *out_saved_bytes = saved;
    return span_cnt;
}

SHARK_API int32_t shark_anchor_scan_c99(
    const uint8_t* ref_buf,
    uint64_t ref_len,
    const uint8_t* tgt_buf,
    uint64_t tgt_len,
    uint64_t cdc_mask,
    uint64_t min_copy_len,
    AnchorSpan* out_spans,
    int32_t max_spans,
    uint64_t* out_saved_bytes
) {
    void* ht = shark_anchor_build_ht(ref_buf, ref_len, cdc_mask);
    if (!ht) return -2;
    int32_t rc = shark_anchor_scan_cached(
        ht, ref_buf, ref_len, tgt_buf, tgt_len, cdc_mask, min_copy_len, out_spans, max_spans, out_saved_bytes
    );
    shark_anchor_free_ht(ht);
    return rc;
}

/*
 * Scans (ref_buf, tgt_buf) and packs matched reference spans directly into out_dict.
 * Returns packed byte count in out_dict (>= 0), or negative error code.
 */
SHARK_API int32_t shark_dedup_extract_dict(
    const uint8_t* ref_buf,
    uint64_t ref_len,
    const uint8_t* tgt_buf,
    uint64_t tgt_len,
    uint64_t cdc_mask,
    uint64_t min_copy_len,
    uint8_t* out_dict,
    uint64_t out_dict_cap,
    uint64_t* out_saved_bytes
) {
    if (!out_saved_bytes) return -1;
    *out_saved_bytes = 0;
    if (!ref_buf || !tgt_buf || ref_len < 32 || tgt_len < min_copy_len) return 0;

    enum { MAX_LOCAL_SPANS = 4096 };
    AnchorSpan* spans = (AnchorSpan*)malloc(MAX_LOCAL_SPANS * sizeof(AnchorSpan));
    if (!spans) return -2;

    uint64_t saved = 0;
    int32_t cnt = shark_anchor_scan_c99(
        ref_buf, ref_len, tgt_buf, tgt_len, cdc_mask, min_copy_len, spans, MAX_LOCAL_SPANS, &saved
    );
    if (cnt <= 0 || !out_dict || out_dict_cap == 0) {
        free(spans);
        *out_saved_bytes = saved;
        return 0;
    }

    uint64_t wpos = 0;
    for (int32_t i = 0; i < cnt; ++i) {
        uint64_t slen = spans[i].len;
        uint64_t soff = spans[i].src_off;
        if (soff + slen > ref_len) continue;
        if (wpos + slen > out_dict_cap) {
            slen = out_dict_cap - wpos;
        }
        if (slen == 0) break;
        memcpy(out_dict + wpos, ref_buf + soff, (size_t)slen);
        wpos += slen;
        if (wpos >= out_dict_cap) break;
    }
    free(spans);
    *out_saved_bytes = saved;
    return (int32_t)wpos;
}
