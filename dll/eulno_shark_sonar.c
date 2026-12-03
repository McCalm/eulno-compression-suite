/* ============================================================================
 * FILE:         eulno_shark_sonar.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       Shark Sonar 2D Numeric & Tabular Raster Engine (0-Header Causal Co-Pilot)
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.0.0 (SONAR_2D_GRID)
 * DATE:         2026-12-01 03:26
 *
 * DESCRIPTION:  100% deterministic C99 numeric & 2D-grid predictor (0 VRAM, 0 Float,
 *               0 bytes header overhead). Maps digits onto 2D coordinates
 *               (table column x digit position x previous-row digit & delta)
 *               and exports a clean C ABI bridge for eulno_shark_resonator.dll.
 * ============================================================================ */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define EULNO_EXPORT __declspec(dllexport)
#else
#include <pthread.h>
#define EULNO_EXPORT __attribute__((visibility("default")))
#endif

#define SONAR_MAX_COLS      32u
#define SONAR_MAX_DIGITS    16u
#define SONAR_GRID_BITS     19u
#define SONAR_GRID_SIZE     (1u << SONAR_GRID_BITS)
#define SONAR_GRID_MASK     (SONAR_GRID_SIZE - 1u)

static int16_t *SONAR_STRETCH = NULL;
static int      SONAR_LUT_OK  = 0;

static void sonar_build_luts(void) {
    SONAR_STRETCH = (int16_t *)malloc(4096u * sizeof(int16_t));
    if (!SONAR_STRETCH) return;
    for (int pr = 1; pr <= 4095; pr++) {
        double v = 256.0 * log((double)pr / (double)(4096 - pr));
        int iv = (int)llround(v);
        if (iv < -2047) iv = -2047;
        if (iv > 2047) iv = 2047;
        *(SONAR_STRETCH + pr) = (int16_t)iv;
    }
    *(SONAR_STRETCH + 0) = -2047;
    SONAR_LUT_OK = 1;
}

#ifdef _WIN32
static INIT_ONCE SONAR_ONCE = INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK sonar_init_win(PINIT_ONCE once, PVOID param, PVOID *ctx) {
    (void)once; (void)param; (void)ctx; sonar_build_luts(); return TRUE;
}
static int sonar_init_tables(void) {
    InitOnceExecuteOnce(&SONAR_ONCE, sonar_init_win, NULL, NULL);
    return SONAR_LUT_OK;
}
#else
static pthread_once_t SONAR_ONCE = PTHREAD_ONCE_INIT;
static int sonar_init_tables(void) {
    pthread_once(&SONAR_ONCE, sonar_build_luts);
    return SONAR_LUT_OK;
}
#endif

typedef struct {
    uint16_t *cell_prob;
    uint8_t   prev_grid[SONAR_MAX_COLS][SONAR_MAX_DIGITS];
    uint8_t   prev_len[SONAR_MAX_COLS];
    int8_t    prev_delta[SONAR_MAX_COLS][SONAR_MAX_DIGITS];
    uint8_t   cur_digits[SONAR_MAX_DIGITS];
    uint8_t   col_idx;
    uint8_t   dig_pos;
    uint8_t   in_number;
    uint8_t   fmt_mask;
    uint8_t   sep_char;
    uint8_t   prev_byte;
    uint64_t  stat_digits;
    uint64_t  stat_2d_hits;
} SharkSonarCtx;
static inline int is_col_sep(uint8_t b) {
    return (b == ';' || b == ',' || b == '\t' || b == '|' || b == '>' || b == '=');
}


static inline void sonar_flush_number(SharkSonarCtx *ctx) {
    if (!ctx->in_number || ctx->dig_pos == 0u) {
        ctx->in_number = 0u;
        ctx->dig_pos = 0u;
        ctx->fmt_mask = 0u;
        return;
    }
    uint8_t col = ctx->col_idx & (SONAR_MAX_COLS - 1u);
    uint8_t len = (ctx->dig_pos < SONAR_MAX_DIGITS) ? ctx->dig_pos : (uint8_t)(SONAR_MAX_DIGITS - 1u);
    for (uint8_t p = 0u; p < len; p++) {
        uint8_t cur_d = *(ctx->cur_digits + p);
        uint8_t old_d = *(*(ctx->prev_grid + col) + p);
        *(*(ctx->prev_delta + col) + p) = (int8_t)((int)cur_d - (int)old_d);
        *(*(ctx->prev_grid + col) + p) = cur_d;
    }
    *(ctx->prev_len + col) = len;
    ctx->in_number = 0u;
    ctx->dig_pos = 0u;
    ctx->fmt_mask = 0u;
}

EULNO_EXPORT void eulno_shark_sonar_reset(void *handle) {
    SharkSonarCtx *ctx = (SharkSonarCtx *)handle;
    if (!ctx) return;
    memset(ctx->prev_grid, 10u, sizeof(ctx->prev_grid));
    memset(ctx->prev_len, 0u, sizeof(ctx->prev_len));
    memset(ctx->prev_delta, 0, sizeof(ctx->prev_delta));
    memset(ctx->cur_digits, 0u, sizeof(ctx->cur_digits));
    ctx->col_idx = 0u;
    ctx->dig_pos = 0u;
    ctx->in_number = 0u;
    ctx->fmt_mask = 0u;
    ctx->sep_char = 0u;
    ctx->prev_byte = 0u;
    ctx->stat_digits = 0u;
    ctx->stat_2d_hits = 0u;
    for (uint32_t i = 0u; i < SONAR_GRID_SIZE; i++) {
        *(ctx->cell_prob + i) = 2048u;
    }
}

EULNO_EXPORT void *eulno_shark_sonar_create(void) {
    if (!sonar_init_tables()) return NULL;
    SharkSonarCtx *ctx = (SharkSonarCtx *)calloc(1u, sizeof(SharkSonarCtx));
    if (!ctx) return NULL;
    ctx->cell_prob = (uint16_t *)malloc(SONAR_GRID_SIZE * sizeof(uint16_t));
    if (!ctx->cell_prob) {
        free(ctx);
        return NULL;
    }
    eulno_shark_sonar_reset(ctx);
    return (void *)ctx;
}

EULNO_EXPORT void eulno_shark_sonar_free(void *handle) {
    SharkSonarCtx *ctx = (SharkSonarCtx *)handle;
    if (!ctx) return;
    free(ctx->cell_prob);
    free(ctx);
}

static inline uint32_t sonar_cell_index(const SharkSonarCtx *ctx, uint32_t partial) {
    uint8_t col = ctx->col_idx & (SONAR_MAX_COLS - 1u);
    uint8_t pos = ctx->dig_pos & (SONAR_MAX_DIGITS - 1u);
    uint8_t above_d = *(*(ctx->prev_grid + col) + pos);
    uint8_t above_l = *(ctx->prev_len + col);
    int8_t  delta_d = *(*(ctx->prev_delta + col) + pos);

    uint32_t k = ((uint32_t)col << 14) ^
                 ((uint32_t)pos << 10) ^
                 ((uint32_t)above_d << 6) ^
                 ((uint32_t)(above_l & 15u) << 2) ^
                 ((uint32_t)(delta_d + 16) << 7) ^
                 ((uint32_t)ctx->fmt_mask << 3) ^
                 ((uint32_t)ctx->prev_byte * 131u) ^
                 (partial & 255u);
    return (k * 2654435761u >> 13) & SONAR_GRID_MASK;
}

EULNO_EXPORT int32_t eulno_shark_sonar_predict_bit(const void *handle, uint32_t partial) {
    const SharkSonarCtx *ctx = (const SharkSonarCtx *)handle;
    if (!ctx || !SONAR_LUT_OK || ctx->col_idx == 0u) return 0;
    int num_context = ctx->in_number ||
                      is_col_sep(ctx->prev_byte) ||
                      ctx->prev_byte == '-' || ctx->prev_byte == '.' || ctx->prev_byte == ':';
    if (!num_context) return 0;
    uint32_t idx = sonar_cell_index(ctx, partial);
    uint16_t pr = *(ctx->cell_prob + idx);
    return (int32_t)*(SONAR_STRETCH + pr);
}
EULNO_EXPORT void eulno_shark_sonar_update_bit(void *handle, uint32_t partial, uint8_t bit) {
    SharkSonarCtx *ctx = (SharkSonarCtx *)handle;
    if (!ctx || ctx->col_idx == 0u) return;
    int num_context = ctx->in_number ||
                      is_col_sep(ctx->prev_byte) ||
                      ctx->prev_byte == '-' || ctx->prev_byte == '.' || ctx->prev_byte == ':';
    if (!num_context) return;

    uint32_t idx = sonar_cell_index(ctx, partial);
    uint16_t *cell = ctx->cell_prob + idx;
    int32_t targ = bit ? 4095 : 1;
    *cell = (uint16_t)((int32_t)*cell + ((targ - (int32_t)*cell) >> 4));
}

EULNO_EXPORT void eulno_shark_sonar_update_byte(void *handle, uint8_t cur_byte) {
    SharkSonarCtx *ctx = (SharkSonarCtx *)handle;
    if (!ctx) return;

    if (cur_byte == '\n' || cur_byte == '\r') {
        sonar_flush_number(ctx);
        ctx->col_idx = 0u;
        ctx->sep_char = cur_byte;
        ctx->prev_byte = cur_byte;
        return;
    }

    if (cur_byte >= '0' && cur_byte <= '9') {
        uint8_t d = (uint8_t)(cur_byte - '0');
        ctx->in_number = 1u;
        ctx->stat_digits++;
        if (ctx->dig_pos < SONAR_MAX_DIGITS) {
            uint8_t col = ctx->col_idx & (SONAR_MAX_COLS - 1u);
            if (*(*(ctx->prev_grid + col) + ctx->dig_pos) == d) {
                ctx->stat_2d_hits++;
            }
            *(ctx->cur_digits + ctx->dig_pos) = d;
            ctx->dig_pos++;
        }
        ctx->prev_byte = cur_byte;
        return;
    }

    if (ctx->in_number && (cur_byte == '.' || cur_byte == ',' || cur_byte == '-' || cur_byte == ':')) {
        if (cur_byte == '.' || cur_byte == ',') ctx->fmt_mask |= 2u;
        else if (cur_byte == '-') ctx->fmt_mask |= 4u;
        else if (cur_byte == ':') ctx->fmt_mask |= 8u;
        ctx->prev_byte = cur_byte;
        return;
    }

    if (!ctx->in_number && (cur_byte == '-' || cur_byte == '+') && is_col_sep(ctx->prev_byte)) {
        ctx->fmt_mask |= 1u;
        ctx->prev_byte = cur_byte;
        return;
    }

    if (ctx->in_number) {
        sonar_flush_number(ctx);
    }

    if (is_col_sep(cur_byte)) {
        if (ctx->col_idx + 1u < SONAR_MAX_COLS) ctx->col_idx++;
        ctx->sep_char = cur_byte;
    }
    ctx->prev_byte = cur_byte;
}

EULNO_EXPORT void eulno_shark_sonar_stats(const void *handle, uint64_t *out_digits, uint64_t *out_2d_hits) {
    const SharkSonarCtx *ctx = (const SharkSonarCtx *)handle;
    if (!ctx) return;
    if (out_digits) *out_digits = ctx->stat_digits;
    if (out_2d_hits) *out_2d_hits = ctx->stat_2d_hits;
}

