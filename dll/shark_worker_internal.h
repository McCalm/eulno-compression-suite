/* ==============================================================================
 * FILE:         dll/shark_worker_internal.h
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * CODENAME:     EULNO
 * PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
 * MODULE:       Shared C99 Collector Definitions, Global Error Index & Q16 LUTs
 * VERSION:      v2.1.0-beta
 * DATE:         2026-12-23 10:12
 *
 * DESCRIPTION:  Central internal header shared across all native C99 entropy
 *               collectors (dll/shark_col_01.c .. dll/shark_col_06.c) compiled
 *               into shark_worker.dll. Defines platform ABI macros, canonical
 *               collector IDs (REF_06), the conflict-free global negative return
 *               error index (ERR_INDEX.md, SHARK_ERR_* < 0), and deterministic
 *               pure-integer (Z, 0 float) Q16 logarithmic/logistic lookup tables.
 * ============================================================================== */

#ifndef SHARK_WORKER_INTERNAL_H
#define SHARK_WORKER_INTERNAL_H

#include "shark_rans.h"

#if defined(_WIN32) || defined(__CYGWIN__)
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#  define SHARK_WORKER_API __declspec(dllexport)
static INIT_ONCE COL01_TABLES_ONCE = INIT_ONCE_STATIC_INIT;
#else
#  include <pthread.h>
#  define SHARK_WORKER_API __attribute__((visibility("default")))
static pthread_once_t COL01_TABLES_ONCE = PTHREAD_ONCE_INIT;
#endif

#if defined(__GNUC__) || defined(__clang__)
#  define SHARK_RESTRICT __restrict__
#  define SHARK_PREFETCH(addr) __builtin_prefetch((addr), 0, 1)
#  define SHARK_LIKELY(x) __builtin_expect(!!(x), 1)
#  define SHARK_UNLIKELY(x) __builtin_expect(!!(x), 0)
#else
#  define SHARK_RESTRICT
#  define SHARK_PREFETCH(addr) ((void)(addr))
#  define SHARK_LIKELY(x) (x)
#  define SHARK_UNLIKELY(x) (x)
#endif

/* Canonical Collector Registry (aligned with REF_INDEX.md § 16) */
enum {
    COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01    = 0,
    COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01  = 1,
    COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01   = 2,
    COL_03_WORD_SONAR_1D_RW22_REF_06_03_01     = 3,
    COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01    = 4,
    COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01    = 5,
    COL_06_LDR22_MAX_1D_RW22_REF_06_06_01      = 6
};

/* Global Conflict-Free Error Code Registry (aligned with ERR_INDEX.md, rc < 0) */
enum {
    SHARK_OK                         =    0,
    /* General Parameter, Memory & MDL Domain (-10 .. -99) */
    SHARK_ERR_NULL_OR_BOUNDS         =  -10,
    SHARK_ERR_OOM                    =  -11,
    SHARK_ERR_DST_CAP                =  -12,
    SHARK_ERR_MDL_BYPASS             =  -13,
    SHARK_ERR_INVALID_SCALE          =  -14,
    /* COL_01 Context-Adaptive rANS Domain (-100 .. -199) */
    SHARK_ERR_COL01_HDR              = -101,
    SHARK_ERR_COL01_STREAM_TRUNC     = -102,
    SHARK_ERR_COL01_RANS_END         = -103,
    /* COL_02 Pyramid-LZ Dictionary Domain (-200 .. -299) */
    SHARK_ERR_COL02_MAGIC            = -201,
    SHARK_ERR_COL02_DICT_MISMATCH    = -202,
    SHARK_ERR_COL02_MATCH_OOB        = -203,
    SHARK_ERR_COL02_EOF              = -204,
    SHARK_ERR_COL02_MODE             = -205,
    SHARK_ERR_COL02_LEN_OVERFLOW     = -206,
    SHARK_ERR_COL02_ARENA_FAIL       = -207,
    /* COL_03 Word/XML-Tag & 2D-Digit-Sonar Domain (-300 .. -399) */
    SHARK_ERR_COL03_MAGIC            = -301,
    SHARK_ERR_COL03_VOCAB_EMPTY      = -302,
    SHARK_ERR_COL03_VOCAB_CORRUPT    = -303,
    SHARK_ERR_COL03_RANS_INV         = -304,
    SHARK_ERR_COL03_TOK_OOB          = -305,
    SHARK_ERR_COL03_LEN_MISMATCH     = -306,
    /* COL_04 32-KiB BWT + MTF + 2-State-Markov-rANS Domain (-400 .. -499) */
    SHARK_ERR_COL04_HDR              = -401,
    SHARK_ERR_COL04_CTX2_INV         = -402,
    SHARK_ERR_COL04_BWT_INV          = -403,
    SHARK_ERR_COL04_TABLE_CORRUPT    = -404,
    /* COL_05 Vortex Stride & Wave Cascade Domain (-500 .. -599) */
    SHARK_ERR_COL05_SUBHDR           = -501,
    SHARK_ERR_COL05_STRIDE_FLAGS     = -502,
    SHARK_ERR_COL05_RANS_DEC         = -503,
    SHARK_ERR_COL05_ORDER1_ACC       = -504,
    SHARK_ERR_COL05_TRAIL_MISMATCH   = -505,
    /* COL_06 LDR22 22-Expert Neural Mixer Domain (-600 .. -699) */
    SHARK_ERR_COL06_HDR              = -601,
    SHARK_ERR_COL06_BIT_TRUNC        = -602,
    SHARK_ERR_COL06_RANK_OOB         = -603,
    SHARK_ERR_COL06_RANS_END         = -604
};

enum {
    COL01_RANS_BITS  = 12,
    COL01_RANS_M     = 4096,
    COL01_RANS_L     = 65536,
    COL01_LUT_SZ     = 4096,
    COL01_LAP_SZ     = 65536,
    COL01_BYTE_SZ    = 256,
    COL01_REGIMES    = 64,
    COL01_MAX_SAFE_N = 134217728,
    E_C0 = 0, E_C1, E_C2, E_C3, E_C4, E_C6, E_CS, E_SKIP, E_CW, E_CWP,
    E_IND1, E_IND2, E_IND4, E_PYR, E_M1, E_M2, E_M3,
    COL01_NUM_EXP
};

static int16_t  *COL01_STRETCH_LUT   = NULL;
static uint16_t *COL01_SQUASH_LUT    = NULL;
static uint16_t *COL01_LAPLACE_LUT   = NULL;
static uint8_t  *COL01_CHAR_TYPE_LUT = NULL;

/* Pure-integer (Z) Q16 natural logarithm for x in [1..4095] (0 float, § 1) */
static int64_t col01_int_ln_q16(uint32_t x) {
    /* ln(2) in Q16 = 45426; series ln(m) = 2*(u + u^3/3 + u^5/5 + u^7/7), u=(m-1)/(m+1) */
    int k = 31 - __builtin_clz(x);
    uint64_t m_q16 = ((uint64_t)x << 16) >> k; /* m in [65536 .. 131071] */
    int64_t num = (int64_t)m_q16 - 65536;
    int64_t den = (int64_t)m_q16 + 65536;
    int64_t u = (num << 16) / den;
    int64_t u2 = (u * u) >> 16;
    int64_t u3 = (u * u2) >> 16;
    int64_t u5 = (u3 * u2) >> 16;
    int64_t u7 = (u5 * u2) >> 16;
    int64_t ln_m = 2 * (u + (u3 / 3) + (u5 / 5) + (u7 / 7));
    return (int64_t)k * 45426 + ln_m;
}

/* Pure-integer (Z) Q16 exponential exp(z_q16) for z_q16 in [-10*65536 .. 0] (0 float, § 1) */
static uint64_t col01_int_exp_neg_q16(int64_t z_q16) {
    if (z_q16 >= 0) return 65536ULL;
    if (z_q16 <= -10 * 65536) return 0ULL;
    /* Reduce z = -k*ln(2) - r with 0 <= r < ln(2)=45426 */
    int64_t neg_z = -z_q16;
    int k = (int)(neg_z / 45426);
    int64_t r = neg_z - (int64_t)k * 45426;
    /* Taylor exp(-r) = 1 - r + r^2/2 - r^3/6 + r^4/24 - r^5/120 + r^6/720 */
    int64_t r2 = (r * r) >> 16;
    int64_t r3 = (r2 * r) >> 16;
    int64_t r4 = (r3 * r) >> 16;
    int64_t r5 = (r4 * r) >> 16;
    int64_t r6 = (r5 * r) >> 16;
    int64_t er = 65536 - r + (r2 / 2) - (r3 / 6) + (r4 / 24) - (r5 / 120) + (r6 / 720);
    if (er < 0) er = 0;
    return (uint64_t)er >> k;
}

static void col01_build_tables_impl(void) {
    int16_t  *t_st = malloc(COL01_LUT_SZ * sizeof(int16_t));
    uint16_t *t_sq = malloc(COL01_LUT_SZ * sizeof(uint16_t));
    uint16_t *t_la = malloc(COL01_LAP_SZ * sizeof(uint16_t));
    uint8_t  *t_ct = malloc(COL01_BYTE_SZ * sizeof(uint8_t));
    if (!t_st || !t_sq || !t_la || !t_ct) {
        free(t_st); free(t_sq); free(t_la); free(t_ct);
        return;
    }
    for (int p = 0; p < COL01_LUT_SZ; p++) {
        uint32_t pc = (uint32_t)(p < 1 ? 1 : (p > 4095 ? 4095 : p));
        int64_t diff_ln = col01_int_ln_q16(pc) - col01_int_ln_q16(4096u - pc);
        int64_t val = (diff_ln >= 0) ? ((diff_ln + 128) >> 8) : -((-diff_ln + 128) >> 8);
        t_st[p] = (int16_t)(val < -2047 ? -2047 : (val > 2047 ? 2047 : val));
    }
    for (int idx = 0; idx < COL01_LUT_SZ; idx++) {
        int64_t x_q16 = ((int64_t)(idx - 2048)) << 8;
        uint64_t q;
        if (x_q16 >= 0) {
            uint64_t en = col01_int_exp_neg_q16(-x_q16);
            q = (4096ULL * 65536ULL + ((65536ULL + en) >> 1)) / (65536ULL + en);
        } else {
            uint64_t ep = col01_int_exp_neg_q16(x_q16);
            q = (4096ULL * ep + ((65536ULL + ep) >> 1)) / (65536ULL + ep);
        }
        t_sq[idx] = (uint16_t)(q < 1u ? 1u : (q > 4095u ? 4095u : q));
    }
    for (int n0 = 0; n0 < COL01_BYTE_SZ; n0++) {
        int base = n0 << 8;
        for (int n1 = 0; n1 < COL01_BYTE_SZ; n1++) {
            int p = ((n1 << 12) + 2048) / (n0 + n1 + 1);
            t_la[base | n1] = (uint16_t)(p < 1 ? 1 : (p > 4095 ? 4095 : p));
        }
    }
    for (int b = 0; b < COL01_BYTE_SZ; b++) {
        if (b >= 48 && b <= 57) t_ct[b] = 2u;
        else if ((b >= 65 && b <= 90) || (b >= 97 && b <= 122) || b == 95 || b >= 128) t_ct[b] = 1u;
        else t_ct[b] = 0u;
    }
    COL01_STRETCH_LUT = t_st; COL01_SQUASH_LUT = t_sq; COL01_LAPLACE_LUT = t_la; COL01_CHAR_TYPE_LUT = t_ct;
}

#ifdef _WIN32
static BOOL CALLBACK col01_init_tables_win32(PINIT_ONCE once, PVOID param, PVOID *ctx) {
    (void)once; (void)param; (void)ctx; col01_build_tables_impl(); return TRUE;
}
static inline int col01_init_tables(void) {
    InitOnceExecuteOnce(&COL01_TABLES_ONCE, col01_init_tables_win32, NULL, NULL);
    return (COL01_STRETCH_LUT && COL01_SQUASH_LUT && COL01_LAPLACE_LUT && COL01_CHAR_TYPE_LUT) ? 1 : 0;
}
#else
static inline int col01_init_tables(void) {
    pthread_once(&COL01_TABLES_ONCE, col01_build_tables_impl);
    return (COL01_STRETCH_LUT && COL01_SQUASH_LUT && COL01_LAPLACE_LUT && COL01_CHAR_TYPE_LUT) ? 1 : 0;
}
#endif

/* Cross-collector static C99 entry points invoked by COL_03 Word-Sonar */
static int32_t col_01_text_rans_ctx_1d_rw22_ref_06_01_01_fwd(
    const uint8_t * SHARK_RESTRICT src, int32_t n, uint8_t table_scale,
    uint8_t * SHARK_RESTRICT dst, int32_t dst_cap);
static int32_t col_01_text_rans_ctx_1d_rw22_ref_06_01_01_inv(
    const uint8_t * SHARK_RESTRICT src, int32_t comp_len,
    uint8_t * SHARK_RESTRICT dst, int32_t orig_len);

static inline int col01_valid_params(int32_t n, uint8_t table_scale) {
    if (n <= 0 || n > COL01_MAX_SAFE_N) return 0;
    return (table_scale == 1 || table_scale == 2 || table_scale == 4 ||
            table_scale == 16 || table_scale == 32 || table_scale == 64);
}

static inline int16_t col01_eval_ctx(const uint8_t * SHARK_RESTRICT tbl, uint32_t idx,
                                     const uint16_t * SHARK_RESTRICT lap, const int16_t * SHARK_RESTRICT str_lut) {
    const uint8_t *p = tbl + (idx << 1);
    return str_lut[lap[((uint32_t)p[0] << 8) | (uint32_t)p[1]]];
}
static inline void col01_bump_cap(uint8_t * SHARK_RESTRICT tbl, uint32_t idx, int bit, uint8_t cap) {
    uint8_t *p = tbl + (idx << 1);
    uint8_t val = p[bit];
    if (SHARK_LIKELY(val < cap)) p[bit] = (uint8_t)(val + 1u);
    else { p[0] = (uint8_t)((p[0] + 1u) >> 1); p[1] = (uint8_t)((p[1] + 1u) >> 1); }
}
static inline int col01_clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline int col01_probe_match(int32_t cand, int32_t idx, const uint8_t * SHARK_RESTRICT hist, uint8_t b1, uint8_t b2, int max_depth) {
    if (cand < 6 || cand >= idx || hist[cand - 1] != b1 || hist[cand - 2] != b2) return 0;
    int m_len = 2, limit = (cand - max_depth < 0) ? cand : max_depth;
    const uint8_t *p_cand = hist + cand - 1, *p_idx = hist + idx - 1;
    while (m_len < limit && p_cand[-m_len] == p_idx[-m_len]) m_len++;
    return m_len;
}

#endif /* SHARK_WORKER_INTERNAL_H */


