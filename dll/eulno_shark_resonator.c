/* ============================================================================
 * FILE:         eulno_shark_resonator.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       Shark Resonator Core (Alpha Vault + Dynamic Sonar 2D Predictor)
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.3.1 (SHARK_SONAR_DUAL)
 * DATE:         2026-12-01 07:59
 *
 * DESCRIPTION:  100% deterministic C99 compression engine (0 VRAM, 0 Float in data path,
 *               SHA-512 verified) coupling Alpha Vault + 64D FWHT Resonator with the
 *               external eulno_shark_sonar.dll 2D numeric raster predictor via C ABI.
 * ============================================================================ */


#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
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
#include <time.h>
#define EULNO_EXPORT __attribute__((visibility("default")))
#endif

/* --- Zentrale Engine-, Tresor- & Steuerbyte-Konstanten --- */
#define RANS_B_L            65536u
#define RANS_B_BITS         12u
#define RANS_B_M            4096u
#define NUM_EXP             16
#define NUM_DEPTS           4
#define NUM_REGIMES         128
#define RES_DIM             64
#define SEG_BYTES           16777216LL
#define MAX_SHARK_N         1073741824LL

#define VIP_SLOTS           28
#define T2_SLOTS            32768
#define MAX_WORDS           (VIP_SLOTS + T2_SLOTS)

#define CTRL_NOSPACE        31u
#define CTRL_CAP            125u
#define CTRL_CACHE          126u
#define CTRL_ESC            127u
#define CTRL_T2_BASE        128u


#define LOCAL_CACHE_SLOTS   256
#define LOCAL_CACHE_MIN_LEN 5
#define MAX_TAG_LEN         32
#define MAX_WORD_LEN        28
#define HDR_SHORT_REM_MAX   15u

#define WORD_HT_SIZE        2097152u
#define WORD_HT_MASK        (WORD_HT_SIZE - 1u)
#define SCOUT_MAX_CAND      2097152u
#define SCOUT_POOL_CAP      67108864u
#define SCOUT_POOL_SAFE     (SCOUT_POOL_CAP - 64u)
#define LEX_POOL_CAP        4194304u
#define LEX_POOL_SAFE       (LEX_POOL_CAP - 8u)
#define DOM_TOKEN_MASK      0x9E3779B9u

static uint8_t  *FSM_NEXT       = NULL;
static uint16_t *FSM_INIT_PROB  = NULL;
static uint16_t *LAPLACE_LUT    = NULL;
static int16_t  *STRETCH_LUT    = NULL;
static uint16_t *SQUASH_LUT     = NULL;
static uint8_t  *CHAR_TYPE_LUT  = NULL;
static int32_t  *RES_U_PROJ     = NULL;
static int32_t  *RES_W_READ     = NULL;
static uint8_t  *CTRL_ID_TO_B   = NULL;
static int8_t   *CTRL_B_TO_ID   = NULL;
static int       TABLES_OK      = 0;

/* --- Dynamische Bruecke zur externen 2D-Numerik-DLL (eulno_shark_sonar.dll) --- */
#ifndef _WIN32
#include <dlfcn.h>
#endif
typedef void *  (*fn_sonar_create_t)(void);
typedef void    (*fn_sonar_free_t)(void *);
typedef int32_t (*fn_sonar_pred_t)(const void *, uint32_t);
typedef void    (*fn_sonar_updb_t)(void *, uint32_t, uint8_t);
typedef void    (*fn_sonar_updB_t)(void *, uint8_t);

static fn_sonar_create_t p_sonar_create = NULL;
static fn_sonar_free_t   p_sonar_free   = NULL;
static fn_sonar_pred_t   p_sonar_pred   = NULL;
static fn_sonar_updb_t   p_sonar_updb   = NULL;
static fn_sonar_updB_t   p_sonar_updB   = NULL;

static void load_sonar_bridge(void) {
#ifdef _WIN32
    HMODULE h = LoadLibraryA("eulno_shark_sonar.dll");
    if (!h) {
        char mod_path[MAX_PATH];
        HMODULE self = NULL;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                               GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               (LPCSTR)&load_sonar_bridge, &self) &&
            GetModuleFileNameA(self, mod_path, MAX_PATH)) {
            char *sl = strrchr(mod_path, '\\');
            if (!sl) sl = strrchr(mod_path, '/');
            if (sl) {
                strcpy(sl + 1, "eulno_shark_sonar.dll");
                h = LoadLibraryA(mod_path);
            }
        }
    }
    if (!h) return;
    p_sonar_create = (fn_sonar_create_t)(void *)GetProcAddress(h, "eulno_shark_sonar_create");
    p_sonar_free   = (fn_sonar_free_t)(void *)GetProcAddress(h, "eulno_shark_sonar_free");
    p_sonar_pred   = (fn_sonar_pred_t)(void *)GetProcAddress(h, "eulno_shark_sonar_predict_bit");
    p_sonar_updb   = (fn_sonar_updb_t)(void *)GetProcAddress(h, "eulno_shark_sonar_update_bit");
    p_sonar_updB   = (fn_sonar_updB_t)(void *)GetProcAddress(h, "eulno_shark_sonar_update_byte");
#else
    void *h = dlopen("./eulno_shark_sonar.so", RTLD_LAZY);
    if (!h) {
        Dl_info info;
        if (dladdr((void *)&load_sonar_bridge, &info) && info.dli_fname) {
            char mod_path[4096];
            strncpy(mod_path, info.dli_fname, sizeof(mod_path) - 1u);
            mod_path[sizeof(mod_path) - 1u] = '\0';
            char *sl = strrchr(mod_path, '/');
            if (sl && (size_t)(sl - mod_path + 24) < sizeof(mod_path)) {
                strcpy(sl + 1, "eulno_shark_sonar.so");
                h = dlopen(mod_path, RTLD_LAZY);
            }
        }
    }
    if (!h) return;
    p_sonar_create = (fn_sonar_create_t)dlsym(h, "eulno_shark_sonar_create");
    p_sonar_free   = (fn_sonar_free_t)dlsym(h, "eulno_shark_sonar_free");
    p_sonar_pred   = (fn_sonar_pred_t)dlsym(h, "eulno_shark_sonar_predict_bit");
    p_sonar_updb   = (fn_sonar_updb_t)dlsym(h, "eulno_shark_sonar_update_bit");
    p_sonar_updB   = (fn_sonar_updB_t)dlsym(h, "eulno_shark_sonar_update_byte");
#endif
    if (!p_sonar_create || !p_sonar_free || !p_sonar_pred || !p_sonar_updb || !p_sonar_updB) {
        p_sonar_create = NULL;
    }
}

static int is_valid_params(int64_t n, uint8_t stride, uint8_t table_scale) {
    if (n <= 0 || n > MAX_SHARK_N) return 0;
    if (table_scale != 1 && table_scale != 2 && table_scale != 4 &&
        table_scale != 8 && table_scale != 16 && table_scale != 32 && table_scale != 64) return 0;
    if (stride != 1 && stride != 2 && stride != 4 && stride != 8 &&
        stride != 16 && stride != 32 && stride != 64) return 0;
    return 1;
}

static void fsm_step_triple(int n0, int n1, int last, int bit, int *on0, int *on1, int *olast) {
    if (bit == 0) {
        if (last == 2) {
            n1 = (n1 > 2) ? (2 + (n1 >> 2)) : ((n1 + 1) >> 1);
        }
        n0++;
        last = 1;
    } else {
        if (last == 1) {
            n0 = (n0 > 2) ? (2 + (n0 >> 2)) : ((n0 + 1) >> 1);
        }
        n1++;
        last = 2;
    }
    if (n0 > 14 || n1 > 14) {
        n0 = (n0 + 1) >> 1;
        n1 = (n1 + 1) >> 1;
    }
    *on0 = n0; *on1 = n1; *olast = last;
}


static void build_tables_impl(void) {
    FSM_NEXT      = (uint8_t *)calloc(512u, 1u);
    FSM_INIT_PROB = (uint16_t *)malloc(256u * sizeof(uint16_t));
    LAPLACE_LUT   = (uint16_t *)malloc(65536u * sizeof(uint16_t));
    STRETCH_LUT   = (int16_t *)malloc(4096u * sizeof(int16_t));
    SQUASH_LUT    = (uint16_t *)malloc(4096u * sizeof(uint16_t));
    CHAR_TYPE_LUT = (uint8_t *)malloc(256u);
    RES_U_PROJ    = (int32_t *)malloc((size_t)RES_DIM * sizeof(int32_t));
    RES_W_READ    = (int32_t *)malloc((size_t)RES_DIM * sizeof(int32_t));
    CTRL_ID_TO_B  = (uint8_t *)calloc(32u, 1u);
    CTRL_B_TO_ID  = (int8_t *)malloc(256u);
    int16_t *t_map = (int16_t *)malloc(768u * sizeof(int16_t));
    int32_t *q_n0  = (int32_t *)malloc(256u * sizeof(int32_t));
    int32_t *q_n1  = (int32_t *)malloc(256u * sizeof(int32_t));
    int32_t *q_lst = (int32_t *)malloc(256u * sizeof(int32_t));
    if (!FSM_NEXT || !FSM_INIT_PROB || !LAPLACE_LUT || !STRETCH_LUT || !SQUASH_LUT ||
        !CHAR_TYPE_LUT || !RES_U_PROJ || !RES_W_READ || !CTRL_ID_TO_B || !CTRL_B_TO_ID ||
        !t_map || !q_n0 || !q_n1 || !q_lst) {
        free(t_map); free(q_n0); free(q_n1); free(q_lst); return;
    }
    memset(CTRL_B_TO_ID, -1, 256u);
    int cid = 0;
    for (int b = 0; b <= 31; b++) {
        if (b == 9 || b == 10 || b == 13 || b == (int)CTRL_NOSPACE) continue;
        *(CTRL_ID_TO_B + cid) = (uint8_t)b;
        *(CTRL_B_TO_ID + b) = (int8_t)cid;
        cid++;
    }
    for (int k = 0; k < 768; k++) *(t_map + k) = -1;
    *(t_map + 0) = 0;
    *(q_n0 + 0) = 0; *(q_n1 + 0) = 0; *(q_lst + 0) = 0;
    int n_states = 1;
    for (int head = 0; head < n_states; head++) {
        for (int bit = 0; bit <= 1; bit++) {
            int nn0 = 0, nn1 = 0, nlst = 0;
            fsm_step_triple(*(q_n0 + head), *(q_n1 + head), *(q_lst + head), bit, &nn0, &nn1, &nlst);
            int key = (nn0 * 16 + nn1) * 3 + nlst;
            int16_t sid = *(t_map + key);
            if (sid < 0 && n_states < 256) {
                sid = (int16_t)n_states;
                *(t_map + key) = sid;
                *(q_n0 + n_states) = nn0; *(q_n1 + n_states) = nn1; *(q_lst + n_states) = nlst;
                n_states++;
            }
            if (sid < 0) sid = (int16_t)head;
            *(FSM_NEXT + head * 2 + bit) = (uint8_t)sid;
        }
    }
    for (int s = 0; s < 256; s++) {
        int n0 = (s < n_states) ? *(q_n0 + s) : 0;
        int n1 = (s < n_states) ? *(q_n1 + s) : 0;
        int lst = (s < n_states) ? *(q_lst + s) : 0;
        int32_t pr = ((n1 * 2 + 1) * 4096) / ((n0 + n1) * 2 + 2);
        if (lst == 1) pr -= (pr >> 4);
        else if (lst == 2) pr += ((4096 - pr) >> 4);
        if (pr < 1) pr = 1;
        if (pr > 4095) pr = 4095;
        *(FSM_INIT_PROB + s) = (uint16_t)pr;
    }
    free(t_map); free(q_n0); free(q_n1); free(q_lst);
    for (int n0 = 0; n0 < 256; n0++) {
        for (int n1 = 0; n1 < 256; n1++) {
            uint32_t pr = ((uint32_t)n1 * 4096u + 2048u) / (uint32_t)(n0 + n1 + 1);
            if (pr < 1u) pr = 1u;
            if (pr > 4095u) pr = 4095u;
            *(LAPLACE_LUT + ((n0 << 8) | n1)) = (uint16_t)pr;
        }
    }
    for (int pr = 1; pr <= 4095; pr++) {
        double v = 256.0 * log((double)pr / (double)(4096 - pr));
        int iv = (int)llround(v);
        if (iv < -2047) iv = -2047;
        if (iv > 2047) iv = 2047;
        *(STRETCH_LUT + pr) = (int16_t)iv;
    }
    *(STRETCH_LUT + 0) = -2047;
    for (int i = 0; i < 4096; i++) {
        double x = (double)(i - 2048) / 256.0;
        double s = 4096.0 / (1.0 + exp(-x));
        int is = (int)llround(s);
        if (is < 1) is = 1;
        if (is > 4095) is = 4095;
        *(SQUASH_LUT + i) = (uint16_t)is;
    }
    for (int b = 0; b < 256; b++) {
        uint8_t ct = 0;
        if ((b >= 'a' && b <= 'z') || b >= 128) ct = 1;
        else if (b >= 'A' && b <= 'Z') ct = 2;
        else if (b >= '0' && b <= '9') ct = 3;
        else if (b == ' ' || b == '\n' || b == '\r' || b == '\t' || b == (int)CTRL_NOSPACE || b == (int)CTRL_CACHE || b == (int)CTRL_CAP) ct = 4;
        else if (b == '<' || b == '>' || b == '/' || b == '=' || b == '"') ct = 5;
        *(CHAR_TYPE_LUT + b) = ct;
    }
    uint32_t rng = 2654435761u;
    for (int d = 0; d < RES_DIM; d++) {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        *(RES_U_PROJ + d) = (int32_t)(rng & 255u) - 128;
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        *(RES_W_READ + d) = (int32_t)(rng & 255u) - 128;
    }
    load_sonar_bridge();
    TABLES_OK = 1;
}


#ifdef _WIN32
static INIT_ONCE TABLES_ONCE = INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK init_tables_win(PINIT_ONCE once, PVOID param, PVOID *ctx) {
    (void)once; (void)param; (void)ctx; build_tables_impl(); return TRUE;
}
static int init_tables(void) {
    InitOnceExecuteOnce(&TABLES_ONCE, init_tables_win, NULL, NULL); return TABLES_OK;
}
#else
static pthread_once_t TABLES_ONCE = PTHREAD_ONCE_INIT;
static int init_tables(void) {
    pthread_once(&TABLES_ONCE, build_tables_impl); return TABLES_OK;
}
#endif
static int64_t mini_o1_rans_encode(const uint8_t *src, int64_t n, uint8_t *dst, int64_t cap) {
    uint8_t *cnt = (uint8_t *)calloc(65536u * 2u, 1u);
    uint16_t *probs = (uint16_t *)malloc((size_t)n * 8u * sizeof(uint16_t));
    uint8_t *rev = (uint8_t *)malloc((size_t)(n * 2 + 256));
    if (!cnt || !probs || !rev) { free(cnt); free(probs); free(rev); return -1; }
    for (int64_t i = 0; i < n; i++) {
        uint8_t prev = (i > 0) ? *(src + i - 1) : 0u;
        uint8_t b = *(src + i);
        uint32_t part = 1u;
        for (int bp = 7; bp >= 0; bp--) {
            uint8_t *cell = cnt + (((uint32_t)prev << 8) | part) * 2u;
            uint16_t p1 = *(LAPLACE_LUT + (((uint32_t)*(cell + 0) << 8) | *(cell + 1)));
            *(probs + i * 8 + (7 - bp)) = p1;
            uint8_t bit = (b >> bp) & 1u;
            if (*(cell + bit) >= 240u) {
                *(cell + 0) = (uint8_t)((*(cell + 0) + 1u) >> 1);
                *(cell + 1) = (uint8_t)((*(cell + 1) + 1u) >> 1);
            } else {
                (*(cell + bit))++;
            }
            part = (part << 1) | bit;
        }
    }
    uint32_t x = RANS_B_L;
    int64_t rpos = 0;
    for (int64_t t = n * 8 - 1; t >= 0; t--) {
        uint8_t bit = (*(src + (t >> 3)) >> (7 - (t & 7))) & 1u;
        uint16_t p1 = *(probs + t);
        uint32_t f = bit ? (uint32_t)p1 : (RANS_B_M - (uint32_t)p1);
        uint32_t s = bit ? (RANS_B_M - (uint32_t)p1) : 0u;
        uint32_t x_max = ((RANS_B_L >> RANS_B_BITS) << 16) * f;
        while (x >= x_max) {
            *(rev + rpos++) = (uint8_t)((x >> 8) & 255u);
            *(rev + rpos++) = (uint8_t)(x & 255u);
            x >>= 16;
        }
        x = ((x / f) << RANS_B_BITS) + (x % f) + s;
    }
    if (8 + rpos > cap) { free(cnt); free(probs); free(rev); return -1; }
    uint32_t clen = (uint32_t)rpos;
    *(dst + 0) = (uint8_t)(x & 255u); *(dst + 1) = (uint8_t)((x >> 8) & 255u);
    *(dst + 2) = (uint8_t)((x >> 16) & 255u); *(dst + 3) = (uint8_t)((x >> 24) & 255u);
    *(dst + 4) = (uint8_t)(clen & 255u); *(dst + 5) = (uint8_t)((clen >> 8) & 255u);
    *(dst + 6) = (uint8_t)((clen >> 16) & 255u); *(dst + 7) = (uint8_t)((clen >> 24) & 255u);
    for (int64_t k = 0; k < rpos; k++) *(dst + 8 + k) = *(rev + rpos - 1 - k);
    free(cnt); free(probs); free(rev);
    return 8 + rpos;
}

static int64_t mini_o1_rans_decode(const uint8_t *src, int64_t src_len, uint8_t *dst, int64_t orig_n) {
    if (src_len < 8) return -1;
    uint32_t x = (uint32_t)*(src + 0) | ((uint32_t)*(src + 1) << 8) |
                 ((uint32_t)*(src + 2) << 16) | ((uint32_t)*(src + 3) << 24);
    uint32_t clen = (uint32_t)*(src + 4) | ((uint32_t)*(src + 5) << 8) |
                    ((uint32_t)*(src + 6) << 16) | ((uint32_t)*(src + 7) << 24);
    if (8 + (int64_t)clen > src_len) return -1;
    uint8_t *cnt = (uint8_t *)calloc(65536u * 2u, 1u);
    if (!cnt) return -1;
    int64_t pos = 8, end_pos = 8 + (int64_t)clen;
    for (int64_t i = 0; i < orig_n; i++) {
        uint8_t prev = (i > 0) ? *(dst + i - 1) : 0u;
        uint32_t part = 1u;
        for (int bp = 7; bp >= 0; bp--) {
            uint8_t *cell = cnt + (((uint32_t)prev << 8) | part) * 2u;
            uint16_t p1 = *(LAPLACE_LUT + (((uint32_t)*(cell + 0) << 8) | *(cell + 1)));
            uint32_t rem = x & (RANS_B_M - 1u), p0 = RANS_B_M - (uint32_t)p1;
            uint8_t bit = (rem >= p0) ? 1u : 0u;
            uint32_t f = bit ? (uint32_t)p1 : p0, s = bit ? p0 : 0u;
            x = f * (x >> RANS_B_BITS) + (rem - s);
            while (x < RANS_B_L) {
                if (pos + 2 > end_pos) { free(cnt); return -1; }
                uint32_t lo = *(src + pos), hi = *(src + pos + 1);
                pos += 2;
                x = (x << 16) | (hi << 8) | lo;
            }
            if (*(cell + bit) >= 240u) {
                *(cell + 0) = (uint8_t)((*(cell + 0) + 1u) >> 1);
                *(cell + 1) = (uint8_t)((*(cell + 1) + 1u) >> 1);
            } else {
                (*(cell + bit))++;
            }
            part = (part << 1) | bit;
        }
        *(dst + i) = (uint8_t)(part & 255u);
    }
    free(cnt);
    return (x == RANS_B_L && pos == end_pos) ? end_pos : -1;
}

typedef struct {
    int32_t  n_words;
    uint8_t  *pool;
    uint32_t *offs;
    uint8_t  *lens;
    uint8_t  *pos_tags;
    int32_t  *ht;
} WordLexicon;

static void lex_free(WordLexicon *lx) {
    free(lx->pool); free(lx->offs); free(lx->lens); free(lx->pos_tags); free(lx->ht);
}

static int scan_tag_len(const uint8_t *src, int64_t i, int64_t n) {
    uint8_t c = *(src + i);
    if (c == '<' && i + 2 < n) {
        int eq_quote_len = 0;
        for (int64_t j = i + 1; j < n && j - i < MAX_TAG_LEN; j++) {
            uint8_t cj = *(src + j);
            if (cj == '"' && j > i + 2 && *(src + j - 1) == '=' && eq_quote_len == 0) {
                uint8_t nxt = (j + 1 < n) ? *(src + j + 1) : 0;
                if ((nxt >= '0' && nxt <= '9') || nxt == '-') eq_quote_len = (int)(j + 1 - i);
            }
            if (cj == '>') return eq_quote_len ? eq_quote_len : (int)(j + 1 - i);
            if (cj == '<' || cj == '\n' || cj == '\r') break;
        }
    } else if (c == '&' && i + 2 < n) {
        for (int64_t j = i + 1; j < n && j - i < 12; j++) {
            uint8_t cj = *(src + j);
            if (cj == ';') return (int)(j + 1 - i);
            if (!((cj >= 'a' && cj <= 'z') || (cj >= 'A' && cj <= 'Z') || (cj >= '0' && cj <= '9') || cj == '#')) break;
        }
    } else if (c == '\'' && i + 1 < n && *(src + i + 1) == '\'') {
        int k = 2;
        while (i + k < n && k < 5 && *(src + i + k) == '\'') k++;
        return k;
    } else if (c == '[' && i + 1 < n && *(src + i + 1) == '[') {
        if (i + 11 < n && memcmp(src + i, "[[Category:", 11u) == 0) return 11;
        return 2;
    } else if (c == ']' && i + 1 < n && *(src + i + 1) == ']') {
        return 2;
    } else if (c == '{' && i + 1 < n && (*(src + i + 1) == '{' || *(src + i + 1) == '|')) {
        return 2;
    } else if ((c == '}' || c == '|') && i + 1 < n && *(src + i + 1) == '}') {
        return 2;
    } else if (c == '|' && i + 1 < n && *(src + i + 1) == '-') {
        return 2;
    } else if (c == '=' && i + 1 < n && *(src + i + 1) == '=') {
        int k = 2;
        while (i + k < n && k < 5 && *(src + i + k) == '=') k++;
        return k;
    } else if (c == '-' && i + 3 < n && *(src + i + 1) == '-' && *(src + i + 2) == '-' && *(src + i + 3) == '-') {
        return 4;
    } else if (c == 'h' && i + 7 < n && memcmp(src + i, "http://", 7u) == 0) {
        return 7;
    } else if (c == 'h' && i + 8 < n && memcmp(src + i, "https://", 8u) == 0) {
        return 8;
    }
    return 0;
}
static uint8_t classify_pos_tag(const uint8_t *w, int len) {
    if (len <= 0) return 0u;
    if (*(w + 0) == ' ' || *(w + 0) == '<' || *(w + 0) == '&' || *(w + 0) == '\'' ||
        *(w + 0) == '[' || *(w + 0) == ']' || *(w + 0) == '{' ||
        *(w + 0) == '}' || *(w + 0) == '|' || *(w + 0) == '=' || *(w + 0) == '-') return 0u;
    int end = len, has_sp = 0, has_utf8 = 0, has_upper = 0;
    for (int i = 0; i < len; i++) {
        uint8_t ch = *(w + i);
        if (ch == ':' || ch == '/') return 0u;
        if (ch == 32u && !has_sp) { end = i; has_sp = 1; }
        if (ch >= 128u) has_utf8 = 1;
        if (ch >= 'A' && ch <= 'Z') has_upper = 1;
    }
    if (end <= 0) return 0u;
    if (has_sp) return 6u;
    if (has_upper) return 4u;
    if (has_utf8) return 5u;

    /* 1u: Artikel & Demonstrativa (EN + DE + ES/FR) */
    if ((end == 1 && *(w + 0) == 'a') ||
        (end == 2 && (memcmp(w, "an", 2u) == 0 || memcmp(w, "el", 2u) == 0 || memcmp(w, "la", 2u) == 0 ||
                      memcmp(w, "le", 2u) == 0 || memcmp(w, "un", 2u) == 0)) ||
        (end == 3 && (memcmp(w, "the", 3u) == 0 || memcmp(w, "his", 3u) == 0 || memcmp(w, "her", 3u) == 0 ||
                      memcmp(w, "its", 3u) == 0 || memcmp(w, "der", 3u) == 0 || memcmp(w, "die", 3u) == 0 ||
                      memcmp(w, "das", 3u) == 0 || memcmp(w, "den", 3u) == 0 || memcmp(w, "dem", 3u) == 0 ||
                      memcmp(w, "des", 3u) == 0 || memcmp(w, "ein", 3u) == 0 || memcmp(w, "los", 3u) == 0 ||
                      memcmp(w, "las", 3u) == 0 || memcmp(w, "les", 3u) == 0 || memcmp(w, "una", 3u) == 0)) ||
        (end == 4 && (memcmp(w, "this", 4u) == 0 || memcmp(w, "that", 4u) == 0 || memcmp(w, "eine", 4u) == 0)) ||
        (end == 5 && (memcmp(w, "their", 5u) == 0 || memcmp(w, "einer", 5u) == 0 || memcmp(w, "einem", 5u) == 0))) return 1u;

    /* 2u: Praepositionen & Konjunktionen (EN + DE + ES/FR) */
    if ((end == 2 && (memcmp(w, "of", 2u) == 0 || memcmp(w, "in", 2u) == 0 || memcmp(w, "to", 2u) == 0 ||
                      memcmp(w, "on", 2u) == 0 || memcmp(w, "by", 2u) == 0 || memcmp(w, "at", 2u) == 0 ||
                      memcmp(w, "as", 2u) == 0 || memcmp(w, "zu", 2u) == 0 || memcmp(w, "im", 2u) == 0 ||
                      memcmp(w, "am", 2u) == 0 || memcmp(w, "de", 2u) == 0 || memcmp(w, "en", 2u) == 0 ||
                      memcmp(w, "et", 2u) == 0 || memcmp(w, "du", 2u) == 0 || memcmp(w, "au", 2u) == 0)) ||
        (end == 3 && (memcmp(w, "and", 3u) == 0 || memcmp(w, "for", 3u) == 0 || memcmp(w, "but", 3u) == 0 ||
                      memcmp(w, "und", 3u) == 0 || memcmp(w, "von", 3u) == 0 || memcmp(w, "mit", 3u) == 0 ||
                      memcmp(w, "auf", 3u) == 0 || memcmp(w, "aus", 3u) == 0 || memcmp(w, "bei", 3u) == 0 ||
                      memcmp(w, "que", 3u) == 0 || memcmp(w, "del", 3u) == 0 || memcmp(w, "por", 3u) == 0 ||
                      memcmp(w, "con", 3u) == 0 || memcmp(w, "par", 3u) == 0)) ||
        (end == 4 && (memcmp(w, "with", 4u) == 0 || memcmp(w, "from", 4u) == 0 || memcmp(w, "into", 4u) == 0 ||
                      memcmp(w, "nach", 4u) == 0 || memcmp(w, "auch", 4u) == 0 || memcmp(w, "oder", 4u) == 0 ||
                      memcmp(w, "aber", 4u) == 0 || memcmp(w, "para", 4u) == 0 || memcmp(w, "dans", 4u) == 0))) return 2u;

    /* 3u: Verben & Hilfsverben (EN + DE + ES/FR) */
    if ((end == 2 && (memcmp(w, "is", 2u) == 0 || memcmp(w, "be", 2u) == 0 || memcmp(w, "es", 2u) == 0)) ||
        (end == 3 && (memcmp(w, "was", 3u) == 0 || memcmp(w, "are", 3u) == 0 || memcmp(w, "has", 3u) == 0 ||
                      memcmp(w, "had", 3u) == 0 || memcmp(w, "ist", 3u) == 0 || memcmp(w, "war", 3u) == 0 ||
                      memcmp(w, "hat", 3u) == 0 || memcmp(w, "est", 3u) == 0 || memcmp(w, "son", 3u) == 0)) ||
        (end == 4 && (memcmp(w, "were", 4u) == 0 || memcmp(w, "have", 4u) == 0 || memcmp(w, "been", 4u) == 0 ||
                      memcmp(w, "sind", 4u) == 0 || memcmp(w, "wird", 4u) == 0 || memcmp(w, "sont", 4u) == 0)) ||
        (end >= 5 && (memcmp(w + end - 3, "ing", 3u) == 0 || memcmp(w + end - 3, "ten", 3u) == 0)) ||
        (end >= 4 && memcmp(w + end - 2, "ed", 2u) == 0)) return 3u;

    /* 4u/5u: Adjektive, Adverbien & Nominal-Suffixe (EN + DE + ES/FR) */
    if ((end >= 6 && (memcmp(w + end - 4, "able", 4u) == 0 || memcmp(w + end - 4, "ible", 4u) == 0 ||
                      memcmp(w + end - 4, "lich", 4u) == 0 || memcmp(w + end - 4, "isch", 4u) == 0)) ||
        (end >= 5 && (memcmp(w + end - 3, "ful", 3u) == 0 || memcmp(w + end - 3, "ous", 3u) == 0 || memcmp(w + end - 3, "ive", 3u) == 0)) ||
        (end >= 4 && (memcmp(w + end - 2, "al", 2u) == 0 || memcmp(w + end - 2, "ic", 2u) == 0 || memcmp(w + end - 2, "ly", 2u) == 0))) return 4u;
    if ((end >= 6 && (memcmp(w + end - 4, "tion", 4u) == 0 || memcmp(w + end - 4, "ment", 4u) == 0 ||
                      memcmp(w + end - 4, "ness", 4u) == 0 || memcmp(w + end - 4, "heit", 4u) == 0 ||
                      memcmp(w + end - 4, "keit", 4u) == 0)) ||
        (end >= 5 && (memcmp(w + end - 3, "ity", 3u) == 0 || memcmp(w + end - 3, "ism", 3u) == 0 ||
                      memcmp(w + end - 3, "ist", 3u) == 0 || memcmp(w + end - 3, "ung", 3u) == 0))) return 5u;

    /* 6u: Lange Komposita / Fachbegriffe (>= 8 B) | 7u: Standard-Inhaltswoerter */
    return (end >= 8) ? 6u : 7u;
}

static inline uint32_t entry_fnv1a(const uint8_t *w, int len, int exact_case) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < len; i++) {
        uint8_t c = *(w + i);
        if (!exact_case && c >= 'A' && c <= 'Z') c = (uint8_t)(c + 32u);
        h = (h ^ c) * 16777619u;
    }
    return h;
}

static int lex_cmp_u64_desc(const void *pa, const void *pb) {
    uint64_t a = *(const uint64_t *)pa;
    uint64_t b = *(const uint64_t *)pb;
    if (b > a) return 1;
    if (b < a) return -1;
    return 0;
}

static void lex_sort_class_alpha(WordLexicon *lx, int32_t start, int32_t end) {
    for (int32_t i = start + 1; i < end; i++) {
        uint32_t off_i = *(lx->offs + i);
        uint8_t  len_i = *(lx->lens + i);
        uint8_t  pos_i = *(lx->pos_tags + i);
        int32_t j = i - 1;
        while (j >= start) {
            uint32_t off_j = *(lx->offs + j);
            uint8_t  len_j = *(lx->lens + j);
            uint8_t  mlen  = (len_i < len_j) ? len_i : len_j;
            int cmp = memcmp(lx->pool + off_j, lx->pool + off_i, (size_t)mlen);
            if (cmp < 0 || (cmp == 0 && len_j <= len_i)) break;
            *(lx->offs + j + 1)     = off_j;
            *(lx->lens + j + 1)     = len_j;
            *(lx->pos_tags + j + 1) = *(lx->pos_tags + j);
            j--;
        }
        *(lx->offs + j + 1)     = off_i;
        *(lx->lens + j + 1)     = len_i;
        *(lx->pos_tags + j + 1) = pos_i;
    }
}

static void lex_insert_cand(uint8_t *t_pool, uint32_t *t_offs, uint8_t *t_lens, uint32_t *t_cnts,
                            int32_t *t_ht, int32_t *n_uniq, uint32_t *p_used,
                            const uint8_t *src, int64_t start, int wlen, uint32_t weight, int exact_case) {
    uint32_t h = entry_fnv1a(src + start, wlen, exact_case) & WORD_HT_MASK;
    int32_t found = -1;
    for (int probe = 0; probe < 64; probe++) {
        int32_t id = *(t_ht + ((h + (uint32_t)probe) & WORD_HT_MASK));
        if (id < 0) break;
        if ((int)*(t_lens + id) == wlen) {
            int eq = 1;
            const uint8_t *wp = t_pool + *(t_offs + id);
            for (int q = 0; q < wlen; q++) {
                uint8_t c1 = *(src + start + q);
                if (!exact_case && c1 >= 'A' && c1 <= 'Z') c1 = (uint8_t)(c1 + 32u);
                if (c1 != *(wp + q)) { eq = 0; break; }
            }
            if (eq) { found = id; break; }
        }
    }
    if (found >= 0) {
        *(t_cnts + found) += weight;
    } else if (*n_uniq < (int32_t)SCOUT_MAX_CAND && *p_used + (uint32_t)wlen < SCOUT_POOL_SAFE) {
        int32_t nid = (*n_uniq)++;
        *(t_offs + nid) = *p_used;
        *(t_lens + nid) = (uint8_t)wlen;
        *(t_cnts + nid) = weight;
        for (int q = 0; q < wlen; q++) {
            uint8_t c1 = *(src + start + q);
            if (!exact_case && c1 >= 'A' && c1 <= 'Z') c1 = (uint8_t)(c1 + 32u);
            *(t_pool + (*p_used)++) = c1;
        }
        for (int probe = 0; probe < 64; probe++) {
            uint32_t slot = (h + (uint32_t)probe) & WORD_HT_MASK;
            if (*(t_ht + slot) < 0) { *(t_ht + slot) = nid; break; }
        }
    }
}
static int lex_build_from_src(WordLexicon *lx, const uint8_t *src, int64_t n) {
    memset(lx, 0, sizeof(*lx));
    uint8_t  *t_pool = (uint8_t *)malloc((size_t)SCOUT_POOL_CAP);
    uint32_t *t_offs = (uint32_t *)malloc((size_t)SCOUT_MAX_CAND * sizeof(uint32_t));
    uint8_t  *t_lens = (uint8_t *)malloc((size_t)SCOUT_MAX_CAND);
    uint32_t *t_cnts = (uint32_t *)calloc((size_t)SCOUT_MAX_CAND, sizeof(uint32_t));
    int32_t  *t_ht   = (int32_t *)malloc((size_t)WORD_HT_SIZE * sizeof(int32_t));
    if (!t_pool || !t_offs || !t_lens || !t_cnts || !t_ht) {
        free(t_pool); free(t_offs); free(t_lens); free(t_cnts); free(t_ht); return -1;
    }
    for (uint32_t k = 0; k < WORD_HT_SIZE; k++) *(t_ht + k) = -1;
    int32_t n_uniq = 0;
    uint32_t p_used = 0;
    int64_t i = 0, prev_w_start = -1, prev_w_end = -1;
    while (i < n) {
        int tlen = scan_tag_len(src, i, n);
        if (tlen >= 2 && tlen <= MAX_TAG_LEN) {
            lex_insert_cand(t_pool, t_offs, t_lens, t_cnts, t_ht, &n_uniq, &p_used, src, i, tlen, 1u, 1);
            prev_w_start = -1;
            i += tlen;
            continue;
        }
        uint8_t c = *(src + i);
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 128u) {
            int64_t j = i;
            while (j < n && j - i < MAX_WORD_LEN &&
                   ((*(src + j) >= 'a' && *(src + j) <= 'z') || (*(src + j) >= 'A' && *(src + j) <= 'Z') || *(src + j) >= 128u)) j++;
            int wlen = (int)(j - i);
            int all_low = 1, title = 0, has_utf8 = 0, has_low = 0;
            for (int q = 0; q < wlen; q++) {
                uint8_t ch = *(src + i + q);
                if (ch >= 128u) has_utf8 = 1;
                if (ch >= 'a' && ch <= 'z') has_low = 1;
                if (ch >= 'A' && ch <= 'Z') {
                    all_low = 0;
                    if (q == 0 && wlen >= 2) title = 1;
                    else title = 0;
                }
            }
            int is_camel = (!all_low && !title && has_low && !has_utf8 && wlen >= 4);
            if (has_utf8 || is_camel) { title = 0; all_low = 1; }
            int exact_w = (has_utf8 || is_camel) ? 1 : 0;
            if (wlen >= 2 && (all_low || title)) {
                lex_insert_cand(t_pool, t_offs, t_lens, t_cnts, t_ht, &n_uniq, &p_used, src, i, wlen, 1u, exact_w);
                if (!exact_w && prev_w_start >= 0 && prev_w_end + 1 == i && *(src + prev_w_end) == 32u) {
                    int plen = (int)(j - prev_w_start);
                    if (plen <= MAX_WORD_LEN) {
                        lex_insert_cand(t_pool, t_offs, t_lens, t_cnts, t_ht, &n_uniq, &p_used, src, prev_w_start, plen, 1u, 0);
                    }
                }
                prev_w_start = exact_w ? -1 : i; prev_w_end = j;
            } else { prev_w_start = -1; }
            i = j;
        } else {
            if (c != 32u || prev_w_end != i) prev_w_start = -1;
            i++;
        }
    }
    uint32_t min_cnt = (n < 65536LL) ? 3u : ((n < 4194304LL) ? 6u : 5u);
    uint64_t *pairs = (uint64_t *)malloc((size_t)n_uniq * sizeof(uint64_t));
    if (!pairs) { free(t_pool); free(t_offs); free(t_lens); free(t_cnts); free(t_ht); return -1; }
    int32_t n_cand = 0;
    for (int32_t id = 0; id < n_uniq; id++) {
        uint32_t cnt = *(t_cnts + id);
        uint32_t wlen = (uint32_t)*(t_lens + id);
        const uint8_t *wp = t_pool + *(t_offs + id);
        uint8_t c0 = *(wp + 0);
        uint32_t hdr_cost = wlen + 2u;
        int is_tag = (c0 == '<' || c0 == '&' || c0 == '\'' || c0 == '[' || c0 == ']' ||
                      c0 == '{' || c0 == '}' || c0 == '|' || c0 == '=' || c0 == '-');
        if (is_tag) {
            uint32_t saved = (wlen > 2u) ? (cnt * (wlen - 2u)) : (cnt * 2u);
            if (cnt >= min_cnt && saved > hdr_cost + 4u) {
                *(pairs + n_cand++) = ((uint64_t)(saved - hdr_cost) << 32) | (uint64_t)(uint32_t)id;
            }
        } else {
            int has_sp = 0;
            for (uint32_t q = 0; q < wlen; q++) { if (*(wp + q) == 32u) { has_sp = 1; break; } }
            uint32_t saved = cnt * (wlen > 2u ? (wlen - 2u) : 1u);
            if (((!has_sp && cnt >= min_cnt && (wlen >= 3u || cnt >= 24u)) || (has_sp && cnt >= min_cnt * 5u)) && saved > hdr_cost + 4u) {
                *(pairs + n_cand++) = ((uint64_t)(saved - hdr_cost) << 32) | (uint64_t)(uint32_t)id;
            }
        }
    }
    qsort(pairs, (size_t)n_cand, sizeof(uint64_t), lex_cmp_u64_desc);
    int32_t keep = (n_cand > MAX_WORDS) ? MAX_WORDS : n_cand;
    for (int32_t r = 0; r < keep; r++) {
        uint32_t oid = (uint32_t)(*(pairs + r) & 0xFFFFFFFFULL);
        *(pairs + r) = ((uint64_t)*(t_cnts + oid) << 32) | (uint64_t)oid;
    }
    qsort(pairs, (size_t)keep, sizeof(uint64_t), lex_cmp_u64_desc);

    lx->n_words = keep;
    lx->pool = (uint8_t *)malloc((size_t)LEX_POOL_CAP);
    lx->offs = (uint32_t *)malloc((size_t)(keep + 1) * sizeof(uint32_t));
    lx->lens = (uint8_t *)malloc((size_t)(keep + 1));
    lx->pos_tags = (uint8_t *)malloc((size_t)(keep + 1));
    lx->ht   = (int32_t *)malloc((size_t)WORD_HT_SIZE * sizeof(int32_t));
    if (!lx->pool || !lx->offs || !lx->lens || !lx->pos_tags || !lx->ht) {
        free(pairs); free(t_pool); free(t_offs); free(t_lens); free(t_cnts); free(t_ht); lex_free(lx); return -1;
    }
    uint32_t out_p = 0;
    for (int32_t r = 0; r < keep; r++) {
        uint32_t oid = (uint32_t)(*(pairs + r) & 0xFFFFFFFFULL);
        uint8_t wlen = *(t_lens + oid);
        if (out_p + (uint32_t)wlen >= LEX_POOL_SAFE) { keep = r; lx->n_words = r; break; }
        *(lx->offs + r) = out_p;
        *(lx->lens + r) = wlen;
        memcpy(lx->pool + out_p, t_pool + *(t_offs + oid), (size_t)wlen);
        *(lx->pos_tags + r) = classify_pos_tag(lx->pool + out_p, (int)wlen);
        out_p += (uint32_t)wlen;
    }
    int32_t k1 = (keep < VIP_SLOTS) ? keep : VIP_SLOTS;
    lex_sort_class_alpha(lx, 0, k1);
    lex_sort_class_alpha(lx, k1, keep);

    for (uint32_t k = 0; k < WORD_HT_SIZE; k++) *(lx->ht + k) = -1;
    for (int32_t r = 0; r < keep; r++) {
        const uint8_t *wp = lx->pool + *(lx->offs + r);
        uint8_t wlen = *(lx->lens + r);
        int has_upper = 0;
        for (uint8_t q = 0; q < wlen; q++) if (*(wp + q) >= 'A' && *(wp + q) <= 'Z') has_upper = 1;
        int is_tag = (*(lx->pos_tags + r) == 0u) || (*(wp + 0) >= 128u) || has_upper;
        uint32_t h = entry_fnv1a(wp, (int)wlen, is_tag) & WORD_HT_MASK;
        for (int probe = 0; probe < 128; probe++) {
            uint32_t slot = (h + (uint32_t)probe) & WORD_HT_MASK;
            if (*(lx->ht + slot) < 0) { *(lx->ht + slot) = r; break; }
        }
    }
    free(pairs); free(t_pool); free(t_offs); free(t_lens); free(t_cnts); free(t_ht);
    return 0;
}
static void g5_mtf_encode(uint8_t *buf, int64_t len) {
    uint8_t *stk = (uint8_t *)malloc(256u);
    if (!stk) return;
    for (int k = 0; k < 256; k++) *(stk + k) = (uint8_t)k;
    for (int64_t i = 0; i < len; i++) {
        uint8_t v = *(buf + i);
        int idx = 0;
        while (idx < 255 && *(stk + idx) != v) idx++;
        *(buf + i) = (uint8_t)idx;
        for (int s = idx; s > 0; s--) *(stk + s) = *(stk + s - 1);
        *(stk + 0) = v;
    }
    free(stk);
}

static void g5_mtf_decode(uint8_t *buf, int64_t len) {
    uint8_t *stk = (uint8_t *)malloc(256u);
    if (!stk) return;
    for (int k = 0; k < 256; k++) *(stk + k) = (uint8_t)k;
    for (int64_t i = 0; i < len; i++) {
        uint8_t idx = *(buf + i);
        uint8_t v = *(stk + idx);
        *(buf + i) = v;
        for (int s = (int)idx; s > 0; s--) *(stk + s) = *(stk + s - 1);
        *(stk + 0) = v;
    }
    free(stk);
}

static int64_t lex_write_header(const WordLexicon *lx, uint8_t *dst, int64_t cap) {
    if (cap < 16) return -1;
    int32_t nw = lx->n_words;
    uint8_t *raw = (uint8_t *)malloc((size_t)(nw * (MAX_TAG_LEN + 2) + 32));
    if (!raw) return -1;
    int64_t rpos = 0;
    for (int32_t r = 0; r < nw; r++) {
        uint8_t len = *(lx->lens + r);
        const uint8_t *wp = lx->pool + *(lx->offs + r);
        uint8_t pref = 0u;
        if (r > 0) {
            uint8_t plen = *(lx->lens + r - 1);
            const uint8_t *pp = lx->pool + *(lx->offs + r - 1);
            uint8_t lim = (len < plen) ? len : plen;
            if (lim > HDR_SHORT_REM_MAX) lim = HDR_SHORT_REM_MAX;
            while (pref < lim && *(wp + pref) == *(pp + pref)) pref++;
        }
        uint8_t rem = (uint8_t)(len - pref);
        *(raw + rpos++) = (uint8_t)((pref << 4) | ((rem >= HDR_SHORT_REM_MAX) ? HDR_SHORT_REM_MAX : rem));
        if (rem >= HDR_SHORT_REM_MAX) *(raw + rpos++) = rem;
        memcpy(raw + rpos, wp + pref, (size_t)rem);
        rpos += (int64_t)rem;
    }
    g5_mtf_encode(raw, rpos);
    uint32_t unw = (uint32_t)nw;
    *(dst + 0) = (uint8_t)(unw & 255u);
    *(dst + 1) = (uint8_t)((unw >> 8) & 255u);
    *(dst + 2) = (uint8_t)((unw >> 16) & 255u);
    *(dst + 3) = (uint8_t)((unw >> 24) & 255u);
    uint32_t urpos = (uint32_t)rpos;
    *(dst + 4) = (uint8_t)(urpos & 255u);
    *(dst + 5) = (uint8_t)((urpos >> 8) & 255u);
    *(dst + 6) = (uint8_t)((urpos >> 16) & 255u);
    *(dst + 7) = (uint8_t)((urpos >> 24) & 255u);
    int64_t clen = (rpos > 0) ? mini_o1_rans_encode(raw, rpos, dst + 8, cap - 8) : 0;
    free(raw);
    return (clen < 0) ? -1 : (8 + clen);
}

static int64_t lex_read_header(WordLexicon *lx, const uint8_t *src, int64_t src_len) {
    memset(lx, 0, sizeof(*lx));
    if (src_len < 8) return -1;
    int32_t nw = (int32_t)((uint32_t)*(src + 0) | ((uint32_t)*(src + 1) << 8) |
                           ((uint32_t)*(src + 2) << 16) | ((uint32_t)*(src + 3) << 24));
    uint32_t urpos = (uint32_t)*(src + 4) | ((uint32_t)*(src + 5) << 8) |
                     ((uint32_t)*(src + 6) << 16) | ((uint32_t)*(src + 7) << 24);
    if (nw < 0 || nw > MAX_WORDS || urpos > LEX_POOL_CAP * 2u) return -1;
    lx->n_words = nw;
    lx->pool = (uint8_t *)malloc((size_t)LEX_POOL_CAP);
    lx->offs = (uint32_t *)malloc((size_t)(nw + 1) * sizeof(uint32_t));
    lx->lens = (uint8_t *)malloc((size_t)(nw + 1));
    lx->pos_tags = (uint8_t *)malloc((size_t)(nw + 1));
    if (!lx->pool || !lx->offs || !lx->lens || !lx->pos_tags) { lex_free(lx); return -1; }
    if (nw == 0) return 8;
    uint8_t *raw = (uint8_t *)malloc((size_t)urpos + 16u);
    if (!raw) { lex_free(lx); return -1; }
    int64_t clen = mini_o1_rans_decode(src + 8, src_len - 8, raw, (int64_t)urpos);
    if (clen < 0) { free(raw); lex_free(lx); return -1; }
    g5_mtf_decode(raw, (int64_t)urpos);
    int64_t pos = 0;
    uint32_t p_used = 0;
    for (int32_t r = 0; r < nw; r++) {
        if (pos >= (int64_t)urpos) { free(raw); lex_free(lx); return -1; }
        uint8_t tag = *(raw + pos++);
        uint8_t pref = (uint8_t)(tag >> 4);
        uint8_t rem = (uint8_t)(tag & 15u);
        if (rem == HDR_SHORT_REM_MAX) {
            if (pos >= (int64_t)urpos) { free(raw); lex_free(lx); return -1; }
            rem = *(raw + pos++);
        }
        uint8_t len = (uint8_t)(pref + rem);
        if (len > (uint8_t)MAX_TAG_LEN || pos + (int64_t)rem > (int64_t)urpos || p_used + (uint32_t)len >= LEX_POOL_CAP) {
            free(raw); lex_free(lx); return -1;
        }
        if (pref > 0u) {
            if (r == 0 || pref > *(lx->lens + r - 1)) { free(raw); lex_free(lx); return -1; }
            memcpy(lx->pool + p_used, lx->pool + *(lx->offs + r - 1), (size_t)pref);
        }
        memcpy(lx->pool + p_used + pref, raw + pos, (size_t)rem);
        *(lx->offs + r) = p_used;
        *(lx->lens + r) = len;
        *(lx->pos_tags + r) = classify_pos_tag(lx->pool + p_used, (int)len);
        p_used += (uint32_t)len;
        pos += (int64_t)rem;
    }
    free(raw);
    return (pos == (int64_t)urpos) ? (8 + clen) : -1;
}

static inline int32_t lex_lookup(const WordLexicon *lx, const uint8_t *src, int64_t pos, int len, int exact_case) {
    uint32_t h = entry_fnv1a(src + pos, len, exact_case) & WORD_HT_MASK;
    for (int probe = 0; probe < 128; probe++) {
        int32_t r = *(lx->ht + ((h + (uint32_t)probe) & WORD_HT_MASK));
        if (r < 0) break;
        if ((int)*(lx->lens + r) == len) {
            int eq = 1;
            const uint8_t *wp = lx->pool + *(lx->offs + r);
            for (int q = 0; q < len; q++) {
                uint8_t c1 = *(src + pos + q);
                uint8_t c2 = *(wp + q);
                if (!exact_case) {
                    if (c2 >= 'A' && c2 <= 'Z') { eq = 0; break; }
                    if (c1 >= 'A' && c1 <= 'Z') c1 = (uint8_t)(c1 + 32u);
                }
                if (c1 != c2) { eq = 0; break; }
            }
            if (eq) return r;
        }
    }
    return -1;
}

/* --- Synchroner 256-Plaetze 2-Byte-Lokal-Cache (0 Bytes Header, 100% kausal) --- */
typedef struct {
    uint8_t words[LOCAL_CACHE_SLOTS][MAX_WORD_LEN];
    uint8_t lens[LOCAL_CACHE_SLOTS];
    uint8_t next_slot;
} LocalPageCache;

static inline int lcache_find(const LocalPageCache *lc, const uint8_t *w, int len) {
    if (len < LOCAL_CACHE_MIN_LEN || len > MAX_WORD_LEN) return -1;
    for (int s = 0; s < LOCAL_CACHE_SLOTS; s++) {
        if ((int)*(lc->lens + s) == len && memcmp(*(lc->words + s), w, (size_t)len) == 0) return s;
    }
    return -1;
}

static inline void lcache_put(LocalPageCache *lc, const uint8_t *w, int len) {
    if (len < LOCAL_CACHE_MIN_LEN || len > MAX_WORD_LEN) return;
    if (lcache_find(lc, w, len) >= 0) return;
    uint8_t s = lc->next_slot;
    memcpy(*(lc->words + s), w, (size_t)len);
    *(lc->lens + s) = (uint8_t)len;
    lc->next_slot = (uint8_t)((s + 1u) & (LOCAL_CACHE_SLOTS - 1u));
}

static inline int lex_emit_rank(int32_t rank, uint8_t *dst, int64_t *o, int64_t cap) {
    if (rank < VIP_SLOTS) {
        if (*o + 1 > cap) return -1;
        *(dst + (*o)++) = *(CTRL_ID_TO_B + rank);
    } else {
        int32_t r2 = rank - VIP_SLOTS;
        if (*o + 2 > cap) return -1;
        *(dst + (*o)++) = (uint8_t)(CTRL_T2_BASE + (uint32_t)(r2 >> 8));
        *(dst + (*o)++) = (uint8_t)(r2 & 255);
    }
    return 0;
}

static int64_t lex_encode_stream(const WordLexicon *lx, const uint8_t *src, int64_t n, uint8_t *dst, int64_t cap, uint8_t *out_imp_sp) {
    uint64_t hits_sp = 0, hits_no = 0;
    for (int64_t si = 0; si < n; ) {
        int tl = scan_tag_len(src, si, n);
        if (tl >= 2 && tl <= MAX_TAG_LEN) { si += tl; continue; }
        uint8_t sc = *(src + si);
        if ((sc >= 'a' && sc <= 'z') || (sc >= 'A' && sc <= 'Z') || sc >= 128u) {
            int64_t sj = si;
            while (sj < n && sj - si < MAX_WORD_LEN &&
                   ((*(src + sj) >= 'a' && *(src + sj) <= 'z') || (*(src + sj) >= 'A' && *(src + sj) <= 'Z') || *(src + sj) >= 128u)) sj++;
            int wl = (int)(sj - si);
            int al = 1, ti = 0, hu = 0, hl = 0;
            for (int q = 0; q < wl; q++) {
                uint8_t ch = *(src + si + q);
                if (ch >= 128u) hu = 1;
                if (ch >= 'a' && ch <= 'z') hl = 1;
                if (ch >= 'A' && ch <= 'Z') { al = 0; ti = (q == 0 && wl >= 2) ? 1 : 0; }
            }
            int ic = (!al && !ti && hl && !hu && wl >= 4);
            if (hu || ic) { ti = 0; al = 1; }
            int ew = (hu || ic) ? 1 : 0;
            if (wl >= 2 && (al || ti)) {
                int32_t rk = lex_lookup(lx, src, si, wl, ew);
                if (rk >= 0 && *(lx->pos_tags + rk) != 0u) {
                    if (sj < n && *(src + sj) == 32u) hits_sp++;
                    else hits_no++;
                }
            }
            si = sj;
        } else { si++; }
    }
    uint8_t imp_sp = (hits_sp > hits_no * 6u) ? 1u : 0u;
    if (out_imp_sp) *out_imp_sp = imp_sp;


    LocalPageCache lc;
    memset(&lc, 0, sizeof(lc));
    int64_t i = 0, o = 0;
    while (i < n) {
        uint8_t c = *(src + i);
        int tlen = scan_tag_len(src, i, n);
        if (tlen >= 2 && tlen <= MAX_TAG_LEN) {
            int32_t trank = lex_lookup(lx, src, i, tlen, 1);
            if (trank >= 0) {
                if (lex_emit_rank(trank, dst, &o, cap) != 0) return -1;
                i += tlen;
                continue;
            }
        }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 128u) {
            int64_t j = i;
            while (j < n && j - i < MAX_WORD_LEN &&
                   ((*(src + j) >= 'a' && *(src + j) <= 'z') || (*(src + j) >= 'A' && *(src + j) <= 'Z') || *(src + j) >= 128u)) j++;
            int wlen = (int)(j - i);
            int all_low = 1, title = 0, has_utf8 = 0, has_low = 0;
            for (int q = 0; q < wlen; q++) {
                uint8_t ch = *(src + i + q);
                if (ch >= 128u) has_utf8 = 1;
                if (ch >= 'a' && ch <= 'z') has_low = 1;
                if (ch >= 'A' && ch <= 'Z') {
                    all_low = 0;
                    if (q == 0 && wlen >= 2) title = 1;
                    else title = 0;
                }
            }
            int is_camel = (!all_low && !title && has_low && !has_utf8 && wlen >= 4);
            if (has_utf8 || is_camel) { title = 0; all_low = 1; }
            int exact_w = (has_utf8 || is_camel) ? 1 : 0;
            int32_t rank = -1;
            int64_t next_i = j;
            if (wlen >= 2 && (all_low || title)) {
                if (!exact_w && j + 2 < n && *(src + j) == 32u && *(src + j + 1) >= 'a' && *(src + j + 1) <= 'z') {
                    int64_t k = j + 1;
                    while (k < n && k - i <= MAX_WORD_LEN && *(src + k) >= 'a' && *(src + k) <= 'z') k++;
                    if (k > j + 1 && (k == n || !((*(src + k) >= 'a' && *(src + k) <= 'z') || (*(src + k) >= 'A' && *(src + k) <= 'Z')))) {
                        int plen = (int)(k - i);
                        if (plen <= MAX_WORD_LEN) {
                            int32_t pr = lex_lookup(lx, src, i, plen, 0);
                            if (pr >= 0 && *(lx->pos_tags + pr) != 0u) { rank = pr; next_i = k; }
                        }
                    }
                }
                if (rank < 0) {
                    int32_t wr = lex_lookup(lx, src, i, wlen, exact_w);
                    if (wr >= 0 && *(lx->pos_tags + wr) != 0u) rank = wr;
                }
            }
            if (rank >= 0) {
                if (title) {
                    if (o + 1 > cap) return -1;
                    *(dst + o++) = CTRL_CAP;
                }
                if (lex_emit_rank(rank, dst, &o, cap) != 0) return -1;
                if (imp_sp) {
                    if (next_i < n && *(src + next_i) == 32u) {
                        i = next_i + 1;
                    } else {
                        if (o + 1 > cap) return -1;
                        *(dst + o++) = CTRL_NOSPACE;
                        i = next_i;
                    }
                } else {
                    i = next_i;
                }
                continue;
            }
            int cslot = lcache_find(&lc, src + i, wlen);
            if (cslot >= 0) {
                if (o + 2 > cap) return -1;
                *(dst + o++) = CTRL_CACHE;
                *(dst + o++) = (uint8_t)cslot;
                i = j;
                continue;
            }
            for (int64_t p = i; p < j; p++) {
                uint8_t cp = *(src + p);
                if (cp == CTRL_NOSPACE || cp == CTRL_CAP || cp >= CTRL_CACHE || *(CTRL_B_TO_ID + cp) >= 0) {
                    if (o + 2 > cap) return -1;
                    *(dst + o++) = CTRL_ESC;
                    *(dst + o++) = cp;
                } else {
                    if (o + 1 > cap) return -1;
                    *(dst + o++) = cp;
                }
            }
            lcache_put(&lc, src + i, wlen);
            i = j;
            continue;
        }
        if (c == CTRL_NOSPACE || c == CTRL_CAP || c >= CTRL_CACHE || *(CTRL_B_TO_ID + c) >= 0) {
            if (o + 2 > cap) return -1;
            *(dst + o++) = CTRL_ESC;
            *(dst + o++) = c;
            i++;
        } else {
            if (o + 1 > cap) return -1;
            *(dst + o++) = c;
            i++;
        }
    }
    return o;
}

static inline int is_word_byte(uint8_t b) {
    return ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || b >= 128u);
}

static int64_t lex_decode_stream(const WordLexicon *lx, const uint8_t *src, int64_t src_len, uint8_t *dst, int64_t orig_n, uint8_t imp_sp) {
    LocalPageCache lc;
    memset(&lc, 0, sizeof(lc));
    int64_t i = 0, o = 0, raw_w_start = -1;
    int cap_next = 0;
    while (i < src_len) {
        uint8_t c = *(src + i++);
        int8_t cid = *(CTRL_B_TO_ID + c);
        int is_tok = (c == CTRL_NOSPACE || c == CTRL_CAP || c == CTRL_CACHE || cid >= 0 || c >= CTRL_T2_BASE);
        if (is_tok && raw_w_start >= 0) {
            lcache_put(&lc, dst + raw_w_start, (int)(o - raw_w_start));
            raw_w_start = -1;
        }
        if (c == CTRL_NOSPACE) {
            return -1;
        } else if (c == CTRL_CAP) {
            if (cap_next) return -1;
            cap_next = 1;
        } else if (c == CTRL_CACHE) {
            if (cap_next || i >= src_len) return -1;
            uint8_t slot = *(src + i++);
            uint8_t len = *(lc.lens + slot);
            if (len < LOCAL_CACHE_MIN_LEN || o + (int64_t)len > orig_n) return -1;
            memcpy(dst + o, *(lc.words + slot), (size_t)len);
            o += (int64_t)len;
        } else if (cid >= 0 || c >= CTRL_T2_BASE) {
            int32_t rank = 0;
            if (cid >= 0) {
                rank = (int32_t)cid;
            } else {
                if (i >= src_len) return -1;
                uint8_t lo = *(src + i++);
                rank = VIP_SLOTS + (((int32_t)(c - CTRL_T2_BASE) << 8) | (int32_t)lo);
            }
            if (rank < 0 || rank >= lx->n_words) return -1;
            uint8_t len = *(lx->lens + rank);
            if (o + (int64_t)len > orig_n) return -1;
            memcpy(dst + o, lx->pool + *(lx->offs + rank), (size_t)len);
            if (cap_next) {
                if (*(dst + o) < 'a' || *(dst + o) > 'z') return -1;
                *(dst + o) = (uint8_t)(*(dst + o) - 32u);
                cap_next = 0;
            }
            o += (int64_t)len;
            if (imp_sp && *(lx->pos_tags + rank) > 0u) {
                if (i < src_len && *(src + i) == CTRL_NOSPACE) {
                    i++;
                } else {
                    if (o + 1 > orig_n) return -1;
                    *(dst + o++) = 32u;
                }
            }
        } else {
            uint8_t out_c = c;
            if (c == CTRL_ESC) {
                if (cap_next || i >= src_len) return -1;
                out_c = *(src + i++);
            }
            if (cap_next || o + 1 > orig_n) return -1;
                    if (is_word_byte(out_c)) {
                if (raw_w_start < 0) raw_w_start = o;
            } else if (raw_w_start >= 0) {
                lcache_put(&lc, dst + raw_w_start, (int)(o - raw_w_start));
                raw_w_start = -1;
            }
            *(dst + o++) = out_c;
            if (raw_w_start >= 0 && (o - raw_w_start) == MAX_WORD_LEN) {
                lcache_put(&lc, dst + raw_w_start, MAX_WORD_LEN);
                raw_w_start = -1;
            }
        }

    }
    if (raw_w_start >= 0) lcache_put(&lc, dst + raw_w_start, (int)(o - raw_w_start));
    return (!cap_next && o == orig_n) ? o : -1;
}

static int build_tetra_header(const uint8_t *src, int64_t n, uint8_t *out_hdr,
                              uint8_t *b2r, uint16_t *pair_id, uint8_t *valid_norm) {
    uint64_t *cnt    = (uint64_t *)calloc(256u, sizeof(uint64_t));
    uint64_t *pcnt   = (uint64_t *)calloc(65536u, sizeof(uint64_t));
    uint8_t  *used   = (uint8_t *)calloc(256u, 1u);
    uint8_t  *p_used = (uint8_t *)calloc(65536u, 1u);
    uint8_t  *p_buf  = (uint8_t *)malloc(512u * 3u);
    uint8_t  *r2b    = (uint8_t *)calloc(256u, 1u);
    if (!cnt || !pcnt || !used || !p_used || !p_buf || !r2b) {
        free(cnt); free(pcnt); free(used); free(p_used); free(p_buf); free(r2b);
        return -1;
    }
    for (int64_t i = 0; i < n; i++) (*(cnt + *(src + i)))++;
    memset(b2r, 0, 256u);
    int n_act = 0;
    for (int r = 0; r < 256; r++) {
        uint64_t best = 0; int bi = -1;
        for (int b = 0; b < 256; b++) {
            if (!*(used + b) && *(cnt + b) > best) { best = *(cnt + b); bi = b; }
        }
        if (bi < 0) break;
        *(used + bi) = 1; *(b2r + bi) = (uint8_t)r; *(r2b + r) = (uint8_t)bi; n_act++;
    }
    for (int64_t i = 1; i < n; i++) (*(pcnt + (((uint32_t)*(src + i - 1) << 8) | *(src + i))))++;
    memset(pair_id, 0, 65536u * sizeof(uint16_t));
    int n_pairs = 0;
    for (int k = 1; k <= 255; k++) {
        uint64_t best = 0; int bp = -1;
        for (int p = 0; p < 65536; p++) {
            if (!*(p_used + p) && *(pcnt + p) > best) { best = *(pcnt + p); bp = p; }
        }
        if (bp < 0 || best < 8u) break;
        *(p_used + bp) = 1; *(pair_id + bp) = (uint16_t)k;
        *(p_buf + n_pairs * 3) = (uint8_t)(bp >> 8);
        *(p_buf + n_pairs * 3 + 1) = (uint8_t)(bp & 255);
        *(p_buf + n_pairs * 3 + 2) = (uint8_t)k;
        n_pairs++;
    }
    *(out_hdr + 0) = (uint8_t)(n_act - 1);
    *(out_hdr + 1) = (uint8_t)(n_pairs & 255);
    *(out_hdr + 2) = (uint8_t)(n_pairs >> 8);
    *(out_hdr + 3) = 0u;
    memcpy(out_hdr + 4, r2b, (size_t)n_act);
    memcpy(out_hdr + 4 + n_act, p_buf, (size_t)n_pairs * 3u);
    memset(valid_norm, 0, 512u);
    for (int b = 0; b < 256; b++) {
        if (*(used + b)) {
            uint32_t pr = 1u;
            for (int bp = 7; bp >= 0; bp--) {
                uint8_t bit = (uint8_t)((b >> bp) & 1);
                *(valid_norm + pr) |= (uint8_t)(1u << bit);
                pr = (pr << 1) | bit;
            }
        }
    }
    free(cnt); free(pcnt); free(used); free(p_used); free(p_buf); free(r2b);
    return 4 + n_act + n_pairs * 3;
}
typedef struct {
    uint8_t  *c1, *c2, *c4, *c6, *cskip, *cw, *pyr, *cres, *gap_tbl, *mag_tbl, *nb_tbl, *gram_tbl;
    uint8_t  *ind2_st, *ind_cnt;
    uint16_t *smap, *match_smap;
    int64_t  *m_ring, *lzp_tbl;
    uint16_t *apm1, *apm2, *apm3, *apm4;
    uint32_t c2_m, c4_m, c6_m, csk_m, cw_m, cres_m, gap_m, mag_m, nb_m, gram_m, mt_m, lzp_m;
    int32_t  *w, *rep, *dw, *drep, *h_res;
    uint16_t page_anchor, prev_anchor, local_mag, local_age;
    uint32_t w_hist2, w_hist3, pos_chain;
    int32_t  text_qual;
    uint8_t  sent_words, at_line_start;
    uint16_t fmt_mask;
    uint8_t  valid_norm[512];
    void    *sonar_ctx;
} SharkResonatorArena;


static void arena_free(SharkResonatorArena *a) {
    if (a->sonar_ctx && p_sonar_free) {
        p_sonar_free(a->sonar_ctx);
        a->sonar_ctx = NULL;
    }
    free(a->c1); free(a->c2); free(a->c4); free(a->c6);
    free(a->cskip); free(a->cw); free(a->pyr); free(a->cres);
    free(a->gap_tbl); free(a->mag_tbl); free(a->nb_tbl); free(a->gram_tbl);
    free(a->ind2_st); free(a->ind_cnt); free(a->smap); free(a->match_smap);
    free(a->m_ring); free(a->lzp_tbl);
    free(a->apm1); free(a->apm2); free(a->apm3); free(a->apm4);
    free(a->w); free(a->rep); free(a->dw); free(a->drep); free(a->h_res);
}

static int arena_alloc(SharkResonatorArena *a, uint8_t table_scale) {
    memset(a, 0, sizeof(*a));
    uint32_t sc = (uint32_t)table_scale;
    uint32_t c2_sz  = (1u << 21) * sc, c4_sz  = (1u << 23) * sc;
    uint32_t c6_sz  = (1u << 23) * sc, csk_sz = (1u << 22) * sc, cw_sz  = (1u << 22) * sc;
    uint32_t cr_sz  = (1u << 22) * sc, gp_sz  = (1u << 22) * sc, mg_sz  = (1u << 22) * sc;
    uint32_t nb_sz  = (1u << 22) * sc, gr_sz  = (1u << 21) * sc;
    uint32_t mt_sz  = (1u << 20) * sc, lzp_sz = (1u << 22) * sc;

    a->c2_m = c2_sz - 1u; a->c4_m = c4_sz - 1u;
    a->c6_m = c6_sz - 1u; a->csk_m = csk_sz - 1u; a->cw_m = cw_sz - 1u;
    a->cres_m = cr_sz - 1u; a->gap_m = gp_sz - 1u; a->mag_m = mg_sz - 1u;
    a->nb_m = nb_sz - 1u; a->gram_m = gr_sz - 1u;
    a->mt_m = mt_sz - 1u; a->lzp_m = lzp_sz - 1u;

    a->c1         = (uint8_t *)calloc(65536u, 1u);
    a->c2         = (uint8_t *)calloc((size_t)c2_sz, 1u);
    a->c4         = (uint8_t *)calloc((size_t)c4_sz, 1u);
    a->c6         = (uint8_t *)calloc((size_t)c6_sz, 1u);
    a->cskip      = (uint8_t *)calloc((size_t)csk_sz, 1u);
    a->cw         = (uint8_t *)calloc((size_t)cw_sz, 1u);
    a->pyr        = (uint8_t *)calloc((1u << 22), 1u);
    a->cres       = (uint8_t *)calloc((size_t)cr_sz, 1u);
    a->gap_tbl    = (uint8_t *)calloc((size_t)gp_sz, 1u);
    a->mag_tbl    = (uint8_t *)calloc((size_t)mg_sz, 1u);
    a->nb_tbl     = (uint8_t *)calloc((size_t)nb_sz, 1u);
    a->gram_tbl   = (uint8_t *)calloc((size_t)gr_sz, 1u);
    a->ind2_st    = (uint8_t *)calloc(65536u, 1u);
    a->ind_cnt    = (uint8_t *)calloc(262144u, 1u);
    a->smap       = (uint16_t *)malloc(16u * 8u * 256u * sizeof(uint16_t));
    a->match_smap = (uint16_t *)malloc(3u * 64u * 8u * 2u * sizeof(uint16_t));
    a->m_ring     = (int64_t *)malloc((size_t)mt_sz * 4u * sizeof(int64_t));
    a->lzp_tbl    = (int64_t *)malloc((size_t)lzp_sz * 2u * sizeof(int64_t));
    a->apm1       = (uint16_t *)malloc(65536u * 33u * sizeof(uint16_t));
    a->apm2       = (uint16_t *)malloc(65536u * 33u * sizeof(uint16_t));
    a->apm3       = (uint16_t *)malloc(65536u * 33u * sizeof(uint16_t));
    a->apm4       = (uint16_t *)malloc(16384u * 33u * sizeof(uint16_t));
    a->w          = (int32_t *)malloc((size_t)NUM_REGIMES * (size_t)NUM_EXP * sizeof(int32_t));
    a->rep        = (int32_t *)malloc((size_t)NUM_REGIMES * (size_t)NUM_EXP * sizeof(int32_t));
    a->dw         = (int32_t *)malloc((size_t)NUM_REGIMES * (size_t)NUM_DEPTS * sizeof(int32_t));
    a->drep       = (int32_t *)malloc((size_t)NUM_REGIMES * (size_t)NUM_DEPTS * sizeof(int32_t));
    a->h_res      = (int32_t *)calloc((size_t)RES_DIM * 3u, sizeof(int32_t));

    if (!a->c1 || !a->c2 || !a->c4 || !a->c6 || !a->cskip || !a->cw || !a->pyr ||
        !a->cres || !a->gap_tbl || !a->mag_tbl || !a->nb_tbl || !a->gram_tbl ||
        !a->ind2_st || !a->ind_cnt || !a->smap || !a->match_smap || !a->m_ring ||
        !a->lzp_tbl || !a->apm1 || !a->apm2 || !a->apm3 || !a->apm4 ||
        !a->w || !a->rep || !a->dw || !a->drep || !a->h_res) {
        arena_free(a); return -1;
    }
    for (int m = 0; m < 128; m++) {
        for (int s = 0; s < 256; s++) *(a->smap + m * 256 + s) = *(FSM_INIT_PROB + s);
    }
    for (int m = 0; m < 3; m++) {
        for (int l = 0; l < 64; l++) {
            int32_t conf = 3400 + l * 10;
            if (conf > 4060) conf = 4060;
            for (int bp = 0; bp < 8; bp++) {
                *(a->match_smap + ((m * 64 + l) * 8 + bp) * 2 + 0) = (uint16_t)(4096 - conf);
                *(a->match_smap + ((m * 64 + l) * 8 + bp) * 2 + 1) = (uint16_t)conf;
            }
        }
    }
    for (size_t i = 0; i < (size_t)mt_sz * 4u; i++) *(a->m_ring + i) = -1;
    for (size_t i = 0; i < (size_t)lzp_sz * 2u; i++) *(a->lzp_tbl + i) = -1;
    for (int i = 0; i < 65536; i++) {
        for (int b = 0; b < 33; b++) {
            uint32_t v32 = (uint32_t)b * 128u;
            if (v32 < 1u) v32 = 1u;
            if (v32 > 4095u) v32 = 4095u;
            uint16_t v = (uint16_t)v32;
            *(a->apm1 + i * 33 + b) = v; *(a->apm2 + i * 33 + b) = v; *(a->apm3 + i * 33 + b) = v;
            if (i < 16384) *(a->apm4 + i * 33 + b) = v;
        }
    }
    for (int r = 0; r < NUM_REGIMES; r++) {
        for (int e = 0; e < NUM_EXP; e++) {
            *(a->w + r * NUM_EXP + e) = 160;
            *(a->rep + r * NUM_EXP + e) = 128;
        }
        for (int d = 0; d < NUM_DEPTS; d++) {
            *(a->dw + r * NUM_DEPTS + d) = 256;
            *(a->drep + r * NUM_DEPTS + d) = 128;
        }
    }
    a->text_qual = 128;
    a->at_line_start = 1u;
    a->sonar_ctx = p_sonar_create ? p_sonar_create() : NULL;
    return 0;
}


static inline int probe_match(const uint8_t *src, int64_t idx, int64_t cand, int max_len) {
    if (cand < 0 || cand >= idx) return 0;
    int mlen = 0, lim = max_len;
    if (idx < (int64_t)lim) lim = (int)idx;
    if (cand < (int64_t)lim) lim = (int)cand;
    while (mlen < lim && *(src + cand - 1 - mlen) == *(src + idx - 1 - mlen)) mlen++;
    return mlen;
}

static inline uint8_t rans_pull_bit(uint32_t *x, const uint8_t *src, int64_t *pos, int64_t end_pos, uint16_t p1) {
    uint32_t x_val = *x, rem = x_val & (RANS_B_M - 1u), p0 = RANS_B_M - (uint32_t)p1;
    uint8_t bit = (rem >= p0) ? 1u : 0u;
    uint32_t f = bit ? (uint32_t)p1 : p0, s = bit ? p0 : 0u;
    x_val = f * (x_val >> RANS_B_BITS) + (rem - s);
    while (x_val < RANS_B_L) {
        if (*pos + 2 > end_pos) { *x = 0u; return 2u; }
        uint32_t lo = *(src + *pos), hi = *(src + *pos + 1);
        *pos += 2;
        x_val = (x_val << 16) | (hi << 8) | lo;
    }
    *x = x_val;
    return bit;
}
static inline int predict_and_update_byte(
    SharkResonatorArena *a, const WordLexicon *lx, const uint8_t *src, int64_t idx, uint8_t byte_val,
    uint8_t stride, const uint8_t *b2r, const uint16_t *pair_id,
    int64_t *act_p1, int64_t *act_p2, uint32_t *word_hash, uint32_t *prev_word_hash,
    uint8_t *word_len, uint8_t *word_first, uint8_t *num_len, uint16_t *probs_out,
    int is_encode, uint32_t *rx, const uint8_t *rsrc, int64_t *rpos, int64_t rend, uint8_t *out_byte)
{
    (void)stride;
    uint8_t b1 = (idx >= 1) ? *(src + idx - 1) : 0;
    uint8_t b2 = (idx >= 2) ? *(src + idx - 2) : 0;
    uint8_t b3 = (idx >= 3) ? *(src + idx - 3) : 0;
    uint8_t b4 = (idx >= 4) ? *(src + idx - 4) : 0;
    uint8_t b5 = (idx >= 5) ? *(src + idx - 5) : 0;
    uint8_t b6 = (idx >= 6) ? *(src + idx - 6) : 0;
    uint8_t b7 = (idx >= 7) ? *(src + idx - 7) : 0;
    uint8_t b8 = (idx >= 8) ? *(src + idx - 8) : 0;

    int b2_is_esc    = (idx >= 3 && b3 == CTRL_ESC && !(idx >= 4 && b4 == CTRL_ESC));
    int b1_is_esc    = (idx >= 2 && b2 == CTRL_ESC && !b2_is_esc);
    int cur_is_esc   = (idx >= 1 && b1 == CTRL_ESC && !b1_is_esc);
    int cur_is_ca_lo = (idx >= 1 && b1 == CTRL_CACHE && !b1_is_esc);
    int cur_is_t2_lo = (idx >= 1 && b1 >= CTRL_T2_BASE && !b1_is_esc);
    int cur_is_low   = (cur_is_t2_lo || cur_is_ca_lo);

    uint8_t r0 = *(b2r + b1), r1 = *(b2r + b2), r2 = *(b2r + b3);
    int dr1 = (int)r0 - (int)r1;
    int dr2 = (int)r0 - 2 * (int)r1 + (int)r2;
    uint16_t pid = (idx >= 2) ? *(pair_id + (((uint32_t)b2 << 8) | b1)) : 0;
    uint32_t h_pyr = (((uint32_t)r0 * 131u) ^ ((uint32_t)(dr1 & 255) * 31u) ^
                      ((uint32_t)(dr2 & 255) * 17u) ^ ((uint32_t)pid * 7u)) & 0x3FFFFFu;

    int is_page_bound = (idx >= 4 && !cur_is_low && !cur_is_esc && b1 == '>' && b3 == 'g' && b4 == '/');
    if (is_page_bound) {
        for (int d = 0; d < RES_DIM; d++) *(a->h_res + d) >>= 2;
        if (a->page_anchor > 0) a->prev_anchor = a->page_anchor;
        a->page_anchor = 0;
        a->local_mag >>= 1;
        a->fmt_mask = 0u;
    }

    int tok_gate = (cur_is_low || cur_is_esc || (!b1_is_esc && (b1 == CTRL_NOSPACE || b1 == CTRL_CAP || b1 >= CTRL_CACHE || *(CTRL_B_TO_ID + b1) >= 0)));
    int32_t u_in = tok_gate ? 0 : ((int32_t)b1 - 128);
    int32_t *h_slow = a->h_res + RES_DIM;
    int32_t *h_fast = a->h_res + RES_DIM + 32;
    for (int d = 0; d < 32; d++) {
        int32_t xs = (*(a->h_res + d) * 248 + *(RES_U_PROJ + d) * u_in) >> 8;
        int32_t axs = (xs < 0) ? -xs : xs;
        xs = xs - ((xs * axs) >> 13);
        if (xs > 2048) xs = 2048;
        if (xs < -2048) xs = -2048;
        *(h_slow + ((11 * d + 3) & 31)) = xs;

        int32_t xf = (*(a->h_res + 32 + d) * 192 + *(RES_U_PROJ + 32 + d) * u_in) >> 8;
        int32_t axf = (xf < 0) ? -xf : xf;
        xf = xf - ((xf * axf) >> 13);
        if (xf > 2048) xf = 2048;
        if (xf < -2048) xf = -2048;
        *(h_fast + ((11 * d + 3) & 31)) = xf;
    }
    for (int step = 1; step < 32; step <<= 1) {
        for (int i = 0; i < 32; i += (step << 1)) {
            for (int j = 0; j < step; j++) {
                int32_t us = *(h_slow + i + j), vs = *(h_slow + i + j + step);
                *(h_slow + i + j) = us + vs; *(h_slow + i + j + step) = us - vs;
                int32_t uf = *(h_fast + i + j), vf = *(h_fast + i + j + step);
                *(h_fast + i + j) = uf + vf; *(h_fast + i + j + step) = uf - vf;
            }
        }
    }
    int32_t sig_slow = 0, sig_fast = 0;
    for (int d = 0; d < 32; d++) {
        int32_t hms = *(h_slow + d) >> 2;
        if (hms > 2048) hms = 2048;
        if (hms < -2048) hms = -2048;
        *(a->h_res + d) = hms;
        sig_slow += (hms * *(RES_W_READ + d)) >> 8;

        int32_t hmf = *(h_fast + d) >> 2;
        if (hmf > 2048) hmf = 2048;
        if (hmf < -2048) hmf = -2048;
        *(a->h_res + 32 + d) = hmf;
        sig_fast += (hmf * *(RES_W_READ + 32 + d)) >> 8;
    }
    uint32_t dom_mask  = tok_gate ? DOM_TOKEN_MASK : 0u;
    uint32_t res_q     = (uint32_t)(((sig_fast + sig_slow) >> 6) + 2048) & 0xFFFu;
    uint32_t h_res_ctx = (((res_q << 8) ^ (uint32_t)b1 ^ ((uint32_t)*word_len << 12)) ^ dom_mask) & a->cres_m;
    uint32_t h2  = ((((uint32_t)b2 << 8) | b1) ^ dom_mask) & a->c2_m;
    uint32_t h3  = (((((uint32_t)b3 << 16) | ((uint32_t)b2 << 8) | b1) * 2654435761u >> 11) ^ dom_mask) & 65535u;
    uint32_t h4  = (((((uint32_t)b4 << 24) | ((uint32_t)b3 << 16) | ((uint32_t)b2 << 8) | b1) * 2246822519u >> 9) ^ dom_mask) & a->c4_m;
    uint32_t h6  = ((((h4 * 31u) ^ ((uint32_t)b5 << 8) ^ b6) * 16777619u >> 9) ^ dom_mask) & a->c6_m;
    uint32_t h8  = ((((h6 * 31u) ^ ((uint32_t)b7 << 8) ^ b8) * 2654435761u >> 10) ^ dom_mask) & a->csk_m;
    uint32_t hw  = (*word_hash ^ (*prev_word_hash * 31u) ^ ((uint32_t)*word_first << 16) ^ ((uint32_t)b1 << 8)) & a->cw_m;
    uint32_t hgp = (((((uint32_t)b1 << 16) ^ ((uint32_t)b3 << 8) ^ ((uint32_t)b5)) * 2654435761u >> 10) ^ dom_mask) & a->gap_m;
    uint16_t active_mag = a->page_anchor ? a->page_anchor : a->prev_anchor;
    uint32_t hmg = ((((uint32_t)active_mag << 16) ^ ((uint32_t)a->local_mag << 4) ^ (uint32_t)b1) * 2654435761u >> 10) & a->mag_m;
    uint32_t hnb = ((a->w_hist3 ^ (*word_hash * 131u) ^ (uint32_t)b1) * 2654435761u >> 10) & a->nb_m;
    uint8_t sw_q = (a->sent_words > 15u) ? 15u : a->sent_words;
    uint32_t hgr = ((((a->pos_chain & 511u) << 12) ^ ((uint32_t)sw_q << 8) ^ (uint32_t)b1) * 2246822519u >> 11) & a->gram_m;

    int64_t mc0 = -1, mc1 = -1, mc2 = -1, mc3 = -1, mc4 = -1, mc5 = -1;
    int ml0 = 0, ml1 = 0, ml2 = 0, ml3 = 0, ml4 = 0, ml5 = 0;
    if (*act_p1 > 0 && (*act_p1 + 1) < idx && *(src + *act_p1) == b1) {
        mc0 = *act_p1 + 1; ml0 = probe_match(src, idx, mc0, 1024);
    } else *act_p1 = -1;
    if (*act_p2 > 0 && (*act_p2 + 1) < idx && *(src + *act_p2) == b1) {
        mc1 = *act_p2 + 1; ml1 = probe_match(src, idx, mc1, 1024);
    } else *act_p2 = -1;
    if (idx >= 4) {
        uint32_t mh4 = ((((uint32_t)b4 << 24) | ((uint32_t)b3 << 16) | ((uint32_t)b2 << 8) | b1) * 2654435761u >> 12) & a->mt_m;
        int64_t *slot = a->m_ring + mh4 * 4u;
        if (*(slot + 0) > 0) { mc2 = *(slot + 0); ml2 = probe_match(src, idx, mc2, 256); }
        if (*(slot + 1) > 0) { mc3 = *(slot + 1); ml3 = probe_match(src, idx, mc3, 256); }
        if (*(slot + 2) > 0) { mc4 = *(slot + 2); ml4 = probe_match(src, idx, mc4, 256); }
        if (*(slot + 3) > 0) { mc5 = *(slot + 3); ml5 = probe_match(src, idx, mc5, 256); }
    }
    int64_t best_p1 = -1, best_p2 = -1; int best_l1 = 0, best_l2 = 0;
    int64_t mcs = mc0; int mls = ml0;
    for (int k = 0; k < 6; k++) {
        if (k == 1) { mcs = mc1; mls = ml1; } else if (k == 2) { mcs = mc2; mls = ml2; }
        else if (k == 3) { mcs = mc3; mls = ml3; } else if (k == 4) { mcs = mc4; mls = ml4; }
        else if (k == 5) { mcs = mc5; mls = ml5; }
        if (mls > best_l1) { best_l2 = best_l1; best_p2 = best_p1; best_l1 = mls; best_p1 = mcs; }
        else if (mls > best_l2 && mcs != best_p1) { best_l2 = mls; best_p2 = mcs; }
    }
    if (best_l1 >= 4) *act_p1 = best_p1;
    if (best_l2 >= 4) *act_p2 = best_p2;

    int64_t lzp_p = -1; int lzp_l = 0;
    if (idx >= 8) {
        uint64_t v8 = 0;
        for (int k = 1; k <= 8; k++) v8 = (v8 << 8) | *(src + idx - k);
        uint32_t lzp_h = (uint32_t)((v8 * 11400714819323198485ULL) >> 42) & a->lzp_m;
        int64_t *lslot = a->lzp_tbl + lzp_h * 2u;
        int64_t cand0 = *(lslot + 0), cand1 = *(lslot + 1);
        int l0 = (cand0 >= 8) ? probe_match(src, idx, cand0, 8192) : 0;
        int l1 = (cand1 >= 8) ? probe_match(src, idx, cand1, 8192) : 0;
        if (l0 >= l1 && l0 >= 8) { lzp_l = l0; lzp_p = cand0; }
        else if (l1 >= 8) { lzp_l = l1; lzp_p = cand1; }
    }
    uint8_t c_type = cur_is_low ? 6u : *(CHAR_TYPE_LUT + b1);
    uint8_t wl_q = (*word_len > 7) ? 7 : *word_len;
    uint8_t m_q = (lzp_l >= 8) ? 3 : ((best_l1 >= 8) ? 2 : ((best_l1 >= 4) ? 1 : 0));
    uint32_t reg = (((uint32_t)c_type * 16u + (uint32_t)wl_q * 2u + (uint32_t)(m_q & 1u)) ^ ((uint32_t)m_q << 5)) & (NUM_REGIMES - 1);
    int32_t *rw = a->w + reg * NUM_EXP;
    int32_t *rr = a->rep + reg * NUM_EXP;
    int32_t *rd = a->dw + reg * NUM_DEPTS;
    int32_t *dr = a->drep + reg * NUM_DEPTS;
    if (is_page_bound) {
        for (int r = 0; r < NUM_REGIMES; r++) {
            int32_t *wr = a->w + r * NUM_EXP;
            int32_t *rp = a->rep + r * NUM_EXP;
            int32_t *dp = a->dw + r * NUM_DEPTS;
            int32_t *drp = a->drep + r * NUM_DEPTS;
            for (int e = 0; e < NUM_EXP; e++) {
                *(wr + e) = (*(wr + e) * 3 + 160) >> 2;
                *(rp + e) = (*(rp + e) * 3 + 128) >> 2;
            }
            for (int d = 0; d < NUM_DEPTS; d++) {
                *(dp + d) = (*(dp + d) * 3 + 256) >> 2;
                *(drp + d) = (*(drp + d) * 3 + 128) >> 2;
            }
        }
    }
    int ml1_q = (best_l1 >= 4) ? ((best_l1 - 4 > 63) ? 63 : (best_l1 - 4)) : 0;
    int ml2_q = (best_l2 >= 4) ? ((best_l2 - 4 > 63) ? 63 : (best_l2 - 4)) : 0;
    int lzp_q = (lzp_l >= 8)   ? ((lzp_l - 8 > 63)   ? 63 : (lzp_l - 8))   : 0;
    uint32_t partial = 1u;
    int32_t L0, L1, L2, L3, L4, L5, L6, L7, L8, L9, L10, L11, L12, L13, L14, L15;
    int32_t byte_err_sum = 0;
    int32_t syn_acc = 0;
    for (int bit_pos = 7; bit_pos >= 0; bit_pos--) {
        uint32_t bpi = (uint32_t)(7 - bit_pos);
        uint32_t bp_off = bpi * 256u;
        uint8_t *p_c1 = a->c1 + (((uint32_t)b1 << 8) | partial);
        uint8_t *p_c2 = a->c2 + (((h2 << 8) | partial) & a->c2_m);
        uint8_t *p_c4 = a->c4 + (((h4 << 8) | partial) & a->c4_m);
        uint8_t *p_c6 = a->c6 + (((h6 << 8) | partial) & a->c6_m);
        uint8_t *p_c8 = a->cskip + (((h8 << 8) | partial) & a->csk_m);
        uint8_t *p_cw = a->cw + (((hw << 8) | partial) & a->cw_m);
        uint8_t *p_py = a->pyr + (((h_pyr << 8) | partial) & 0x3FFFFFu);
        uint8_t *p_rs = a->cres + (((h_res_ctx << 8) | partial) & a->cres_m);
        uint8_t *p_gp = a->gap_tbl + (((hgp << 8) | partial) & a->gap_m);
        uint8_t *p_mg = a->mag_tbl + (((hmg << 8) | partial) & a->mag_m);
        uint8_t *p_nb = a->nb_tbl + (((hnb << 8) | partial) & a->nb_m);
        uint8_t *p_gr = a->gram_tbl + (((hgr << 8) | partial) & a->gram_m);
        uint32_t ic2 = (h2 ^ partial) & 65535u;
        uint8_t *p_i2 = a->ind_cnt + (65536u + (((uint32_t)*(a->ind2_st + ic2) << 8) | (b2 ^ (uint8_t)partial)));

        uint8_t s0 = *p_c1, s1 = *p_c2, s2 = *p_c4, s3 = *p_c6, s4 = *p_cw;
        uint8_t s5 = *p_i2, s9 = *p_py, s10 = *p_rs, s11 = *p_c8, s12 = *p_gp;
        uint8_t s13 = *p_mg, s14 = *p_nb, s15 = *p_gr;

        uint16_t *sm0  = a->smap + (0u * 8u * 256u) + bp_off + s0;
        uint16_t *sm1  = a->smap + (1u * 8u * 256u) + bp_off + s1;
        uint16_t *sm2  = a->smap + (2u * 8u * 256u) + bp_off + s2;
        uint16_t *sm3  = a->smap + (3u * 8u * 256u) + bp_off + s3;
        uint16_t *sm4  = a->smap + (4u * 8u * 256u) + bp_off + s4;
        uint16_t *sm5  = a->smap + (5u * 8u * 256u) + bp_off + s5;
        uint16_t *sm9  = a->smap + (9u * 8u * 256u) + bp_off + s9;
        uint16_t *sm10 = a->smap + (10u * 8u * 256u) + bp_off + s10;
        uint16_t *sm11 = a->smap + (11u * 8u * 256u) + bp_off + s11;
        uint16_t *sm12 = a->smap + (12u * 8u * 256u) + bp_off + s12;
        uint16_t *sm13 = a->smap + (13u * 8u * 256u) + bp_off + s13;
        uint16_t *sm14 = a->smap + (14u * 8u * 256u) + bp_off + s14;
        uint16_t *sm15 = a->smap + (15u * 8u * 256u) + bp_off + s15;

        uint8_t mb0 = (best_l1 >= 4) ? ((*(src + best_p1) >> bit_pos) & 1u) : 0u;
        uint8_t mb1 = (best_l2 >= 4) ? ((*(src + best_p2) >> bit_pos) & 1u) : 0u;
        uint8_t mb2 = (lzp_l >= 8)   ? ((*(src + lzp_p)   >> bit_pos) & 1u) : 0u;
        uint16_t *msm0 = a->match_smap + (((0 * 64 + ml1_q) * 8 + (int)bpi) * 2 + mb0);
        uint16_t *msm1 = a->match_smap + (((1 * 64 + ml2_q) * 8 + (int)bpi) * 2 + mb1);
        uint16_t *msm2 = a->match_smap + (((2 * 64 + lzp_q) * 8 + (int)bpi) * 2 + mb2);

        L0  = *(STRETCH_LUT + *sm0);  L1  = *(STRETCH_LUT + *sm1);
        L2  = *(STRETCH_LUT + *sm2);  L3  = *(STRETCH_LUT + *sm3);
        L4  = *(STRETCH_LUT + *sm4);  L5  = *(STRETCH_LUT + *sm5);
        L6  = (best_l1 >= 4) ? *(STRETCH_LUT + *msm0) : 0;
        L7  = (best_l2 >= 4) ? *(STRETCH_LUT + *msm1) : 0;
        L8  = (lzp_l >= 8)   ? *(STRETCH_LUT + *msm2) : 0;
        L9  = *(STRETCH_LUT + *sm9);  L10 = *(STRETCH_LUT + *sm10);
        L11 = *(STRETCH_LUT + *sm11); L12 = *(STRETCH_LUT + *sm12);
        L13 = *(STRETCH_LUT + *sm13); L14 = *(STRETCH_LUT + *sm14);
        L15 = *(STRETCH_LUT + *sm15);

        int64_t sum_d0 =
            (((int64_t)*(rw + 0)  * *(rr + 0))  >> 7) * L0  + (((int64_t)*(rw + 1)  * *(rr + 1))  >> 7) * L1  +
            (((int64_t)*(rw + 2)  * *(rr + 2))  >> 7) * L2  + (((int64_t)*(rw + 3)  * *(rr + 3))  >> 7) * L3  +
            (((int64_t)*(rw + 5)  * *(rr + 5))  >> 7) * L5  + (((int64_t)*(rw + 9)  * *(rr + 9))  >> 7) * L9  +
            (((int64_t)*(rw + 11) * *(rr + 11)) >> 7) * L11 + (((int64_t)*(rw + 12) * *(rr + 12)) >> 7) * L12;
        int64_t sum_d1 =
            (((int64_t)*(rw + 6)  * *(rr + 6))  >> 7) * L6  + (((int64_t)*(rw + 7)  * *(rr + 7))  >> 7) * L7  +
            (((int64_t)*(rw + 8)  * *(rr + 8))  >> 7) * L8;
        int64_t sum_d2 =
            (((int64_t)*(rw + 4)  * *(rr + 4))  >> 7) * L4  + (((int64_t)*(rw + 14) * *(rr + 14)) >> 7) * L14 +
            (((int64_t)*(rw + 15) * *(rr + 15)) >> 7) * L15;
        int64_t sum_d3 =
            (((int64_t)*(rw + 10) * *(rr + 10)) >> 7) * L10 + (((int64_t)*(rw + 13) * *(rr + 13)) >> 7) * L13;

        int32_t D0 = (int32_t)(sum_d0 >> 10), D1 = (int32_t)(sum_d1 >> 10);
        int32_t D2 = (int32_t)(sum_d2 >> 10), D3 = (int32_t)(sum_d3 >> 10);

        int32_t d_min = D0, d_max = D0;
        if (D1 < d_min) d_min = D1; else if (D1 > d_max) d_max = D1;
        if (D2 < d_min) d_min = D2; else if (D2 > d_max) d_max = D2;
        if (D3 < d_min) d_min = D3; else if (D3 > d_max) d_max = D3;
        int32_t unity = 256 - ((d_max - d_min) >> 4);
        if (unity < 32) unity = 32;
        syn_acc += (a->text_qual * unity) >> 8;

        int64_t lsum =
            (((int64_t)*(rd + 0) * *(dr + 0)) >> 7) * sum_d0 + (((int64_t)*(rd + 1) * *(dr + 1)) >> 7) * sum_d1 +
            (((int64_t)*(rd + 2) * *(dr + 2)) >> 7) * sum_d2 + (((int64_t)*(rd + 3) * *(dr + 3)) >> 7) * sum_d3;
        int32_t sonar_L = (a->sonar_ctx && p_sonar_pred) ? p_sonar_pred(a->sonar_ctx, partial) : 0;
        int32_t sq_i = (int32_t)(lsum >> 18) + (sonar_L >> 2) + 2048;
        if (sq_i < 0) sq_i = 0;
        if (sq_i > 4095) sq_i = 4095;
        uint16_t p_raw = *(SQUASH_LUT + sq_i);


        uint32_t ai1 = (((uint32_t)b1 << 8) | partial) & 65535u;
        uint16_t *cell1 = a->apm1 + ai1 * 33u + (uint32_t)(p_raw >> 7);
        uint16_t p1 = (uint16_t)(((uint32_t)p_raw * 3u + (uint32_t)*cell1) >> 2);

        uint32_t ai2 = ((h2 ^ ((uint32_t)*word_len << 8)) ^ partial) & 65535u;
        uint16_t *cell2 = a->apm2 + ai2 * 33u + (uint32_t)(p1 >> 7);
        uint16_t p2 = (uint16_t)(((uint32_t)p1 * 3u + (uint32_t)*cell2) >> 2);

        uint32_t ai3 = ((h3 ^ res_q ^ ((a->pos_chain & 63u) << 10) ^ ((uint32_t)sw_q << 8)) ^ partial) & 65535u;
        uint16_t *cell3 = a->apm3 + ai3 * 33u + (uint32_t)(p2 >> 7);
        uint16_t p3 = (uint16_t)(((uint32_t)p2 * 3u + (uint32_t)*cell3) >> 2);

        uint32_t fmt_idx = (((uint32_t)a->fmt_mask * 131u) ^ ((uint32_t)b1 << 4) ^ partial) & 16383u;
        uint16_t *cell4 = a->apm4 + fmt_idx * 33u + (uint32_t)(p3 >> 7);
        uint16_t p_fin = (uint16_t)(((uint32_t)p3 * 3u + (uint32_t)*cell4) >> 2);
        if (p_fin < 1u) p_fin = 1u;
        if (p_fin > 4095u) p_fin = 4095u;
        if (!cur_is_low && !cur_is_esc) {
            uint8_t mask = *(a->valid_norm + partial);
            if (mask == 1u) p_fin = 1u;
            else if (mask == 2u) p_fin = 4095u;
        }
        if (probs_out) *(probs_out + 7 - bit_pos) = p_fin;

        uint8_t bit = is_encode ? ((byte_val >> bit_pos) & 1u) : rans_pull_bit(rx, rsrc, rpos, rend, p_fin);
        if (bit > 1u) return -1;

        int32_t err = ((int32_t)bit << 12) - (int32_t)p_fin;
        int32_t abs_err = (err < 0) ? -err : err;
        byte_err_sum += abs_err;
        int32_t lr = (m_q >= 2) ? 17 : 16;
        int32_t sign_bit = bit ? 1 : -1;
        int32_t L_grp = *(STRETCH_LUT + p_raw);

        int32_t D_cur = D0;
        for (int d = 0; d < NUM_DEPTS; d++) {
            if (d == 1) D_cur = D1; else if (d == 2) D_cur = D2; else if (d == 3) D_cur = D3;
            int32_t nwd = *(rd + d) + (int32_t)(((int64_t)err * (int64_t)D_cur) >> 18);
            if (nwd > 1024) nwd = 1024;
            if (nwd < 32) nwd = 32;
            *(rd + d) = nwd;

            int32_t edge_d = sign_bit * (D_cur - L_grp);
            int32_t dong_d = (int32_t)(((int64_t)edge_d * (int64_t)abs_err) >> 18);
            int32_t nrd = *(dr + d) + dong_d;
            if (nrd > 192) nrd = 192;
            if (nrd < 80) nrd = 80;
            *(dr + d) = nrd;
        }

        int32_t L_cur = L0, L_dept = D0;
        for (int e = 0; e < NUM_EXP; e++) {
            if (e == 0 || e == 1 || e == 2 || e == 3 || e == 5 || e == 9 || e == 11 || e == 12) L_dept = D0;
            else if (e == 6 || e == 7 || e == 8) L_dept = D1;
            else if (e == 4 || e == 14 || e == 15) L_dept = D2;
            else L_dept = D3;

            if (e == 1) L_cur = L1; else if (e == 2) L_cur = L2; else if (e == 3) L_cur = L3;
            else if (e == 4) L_cur = L4; else if (e == 5) L_cur = L5; else if (e == 6) L_cur = L6;
            else if (e == 7) L_cur = L7; else if (e == 8) L_cur = L8; else if (e == 9) L_cur = L9;
            else if (e == 10) L_cur = L10; else if (e == 11) L_cur = L11; else if (e == 12) L_cur = L12;
            else if (e == 13) L_cur = L13; else if (e == 14) L_cur = L14; else if (e == 15) L_cur = L15;

            int32_t nw = *(rw + e) + (int32_t)(((int64_t)err * (int64_t)L_cur) >> lr);
            if (nw > 4096) nw = 4096;
            if (nw < -4096) nw = -4096;
            *(rw + e) = nw;

            int32_t edge = sign_bit * (L_cur - L_dept);
            int32_t dong = (int32_t)(((int64_t)edge * (int64_t)abs_err) >> 18);
            int32_t nr = *(rr + e) + dong;
            if (nr > 192) nr = 192;
            if (nr < 80) nr = 80;
            *(rr + e) = nr;
        }
        int32_t targ = (int32_t)bit << 12;
        *cell1 = (uint16_t)((int32_t)*cell1 + ((targ - (int32_t)*cell1) >> 5));
        *cell2 = (uint16_t)((int32_t)*cell2 + ((targ - (int32_t)*cell2) >> 5));
        *cell3 = (uint16_t)((int32_t)*cell3 + ((targ - (int32_t)*cell3) >> 6));
        *cell4 = (uint16_t)((int32_t)*cell4 + ((targ - (int32_t)*cell4) >> 5));

        int32_t st_targ = bit ? 4095 : 1;
        *sm0  = (uint16_t)((int32_t)*sm0  + ((st_targ - (int32_t)*sm0)  >> 7));
        *sm1  = (uint16_t)((int32_t)*sm1  + ((st_targ - (int32_t)*sm1)  >> 7));
        *sm2  = (uint16_t)((int32_t)*sm2  + ((st_targ - (int32_t)*sm2)  >> 7));
        *sm3  = (uint16_t)((int32_t)*sm3  + ((st_targ - (int32_t)*sm3)  >> 7));
        *sm4  = (uint16_t)((int32_t)*sm4  + ((st_targ - (int32_t)*sm4)  >> 7));
        *sm5  = (uint16_t)((int32_t)*sm5  + ((st_targ - (int32_t)*sm5)  >> 7));
        *sm9  = (uint16_t)((int32_t)*sm9  + ((st_targ - (int32_t)*sm9)  >> 7));
        *sm10 = (uint16_t)((int32_t)*sm10 + ((st_targ - (int32_t)*sm10) >> 7));
        *sm11 = (uint16_t)((int32_t)*sm11 + ((st_targ - (int32_t)*sm11) >> 7));
        *sm12 = (uint16_t)((int32_t)*sm12 + ((st_targ - (int32_t)*sm12) >> 7));
        *sm13 = (uint16_t)((int32_t)*sm13 + ((st_targ - (int32_t)*sm13) >> 7));
        *sm14 = (uint16_t)((int32_t)*sm14 + ((st_targ - (int32_t)*sm14) >> 6));
        *sm15 = (uint16_t)((int32_t)*sm15 + ((st_targ - (int32_t)*sm15) >> 6));

        if (best_l1 >= 4) *msm0 = (uint16_t)((int32_t)*msm0 + ((st_targ - (int32_t)*msm0) >> 6));
        if (best_l2 >= 4) *msm1 = (uint16_t)((int32_t)*msm1 + ((st_targ - (int32_t)*msm1) >> 6));
        if (lzp_l >= 8)   *msm2 = (uint16_t)((int32_t)*msm2 + ((st_targ - (int32_t)*msm2) >> 6));

        *p_c1 = *(FSM_NEXT + (uint32_t)s0 * 2u + bit); *p_c2 = *(FSM_NEXT + (uint32_t)s1 * 2u + bit);
        *p_c4 = *(FSM_NEXT + (uint32_t)s2 * 2u + bit); *p_c6 = *(FSM_NEXT + (uint32_t)s3 * 2u + bit);
        *p_cw = *(FSM_NEXT + (uint32_t)s4 * 2u + bit); *p_i2 = *(FSM_NEXT + (uint32_t)s5 * 2u + bit);
        *p_py = *(FSM_NEXT + (uint32_t)s9 * 2u + bit); *p_rs = *(FSM_NEXT + (uint32_t)s10 * 2u + bit);
        *p_c8 = *(FSM_NEXT + (uint32_t)s11 * 2u + bit); *p_gp = *(FSM_NEXT + (uint32_t)s12 * 2u + bit);
        *p_mg = *(FSM_NEXT + (uint32_t)s13 * 2u + bit); *p_nb = *(FSM_NEXT + (uint32_t)s14 * 2u + bit);
        *p_gr = *(FSM_NEXT + (uint32_t)s15 * 2u + bit);

        if (a->sonar_ctx && p_sonar_updb) p_sonar_updb(a->sonar_ctx, partial, bit);
        *(a->ind2_st + ic2) = (uint8_t)((*(a->ind2_st + ic2) << 1) | bit);
        partial = (partial << 1) | bit;
    }

    int32_t inst_qual = (byte_err_sum < 10000) ? 192 : ((byte_err_sum > 18000) ? 64 : 128);
    a->text_qual = (a->text_qual * 63 + inst_qual) >> 6;
    int32_t syn_avg = syn_acc >> 3;
    int32_t eq_target = 120 + (syn_avg >> 4);
    if (eq_target > 136) eq_target = 136;
    if (eq_target < 120) eq_target = 120;

    for (int e = 0; e < NUM_EXP; e++) {
        *(rr + e) = (*(rr + e) * 31 + eq_target) >> 5;
        if (byte_err_sum > 22000) *(rw + e) = (*(rw + e) * 3 + 160) >> 2;
    }
    for (int d = 0; d < NUM_DEPTS; d++) {
        *(dr + d) = (*(dr + d) * 31 + eq_target) >> 5;
        if (byte_err_sum > 22000) *(rd + d) = (*(rd + d) * 3 + 256) >> 2;
    }

    uint8_t cur_b = is_encode ? byte_val : (uint8_t)(partial & 255u);
    if (out_byte) *out_byte = cur_b;
    if (idx >= 3) {
        uint32_t mh_cur = ((((uint32_t)b3 << 24) | ((uint32_t)b2 << 16) | ((uint32_t)b1 << 8) | cur_b) * 2654435761u >> 12) & a->mt_m;
        int64_t *slot = a->m_ring + mh_cur * 4u;
        int keep = 3;
        if (*(slot + 0) > 0 && *(slot + 0) <= idx && cur_b == *(src + *(slot + 0) - 1) && probe_match(src, idx, *(slot + 0) - 1, 63) >= 11) keep = 2;
        for (int s = keep; s > 0; s--) *(slot + s) = *(slot + s - 1);
        *(slot + 0) = idx + 1;
    }
    if (idx >= 7) {
        uint64_t v8c = (uint64_t)cur_b;
        for (int k = 1; k <= 7; k++) v8c |= ((uint64_t)*(src + idx - k) << (8 * k));
        uint32_t lh_c = (uint32_t)((v8c * 11400714819323198485ULL) >> 42) & a->lzp_m;
        int64_t *lslot = a->lzp_tbl + lh_c * 2u;
        *(lslot + 1) = *(lslot + 0);
        *(lslot + 0) = idx + 1;
    }
    if (a->local_age > 0) a->local_age--;
    if (a->local_age == 0) a->local_mag = 0;

    int32_t vec_rank = -1;
    if (!cur_is_esc) {
        if (cur_is_ca_lo) {
            vec_rank = MAX_WORDS + (int32_t)cur_b;
        } else if (cur_is_t2_lo) {
            vec_rank = VIP_SLOTS + (((int32_t)(b1 - CTRL_T2_BASE) << 8) | (int32_t)cur_b);
        } else {
            int8_t cid = *(CTRL_B_TO_ID + cur_b);
            if (cid >= 0) vec_rank = (int32_t)cid;
        }
    }

    int word_done = 0;
    if (vec_rank >= 0) {
        uint8_t ptag = (vec_rank < lx->n_words) ? *(lx->pos_tags + vec_rank) : 7u;
        if (ptag == 0u) {
            a->fmt_mask = (uint16_t)((a->fmt_mask << 5) ^ (uint32_t)(vec_rank + 1));
        } else {
            uint32_t wh = 2166136261u ^ (uint32_t)vec_rank;
            a->w_hist3 = (a->w_hist2 * 131u) ^ wh;
            a->w_hist2 = wh;
            a->pos_chain = (a->pos_chain << 3) | (uint32_t)(ptag & 7u);
            word_done = 1;
            if (vec_rank >= 320) {
                uint16_t wr16 = (uint16_t)(vec_rank & 0xFFFF);
                if (wr16 >= a->page_anchor) a->page_anchor = wr16;
                if (wr16 >= a->local_mag || a->local_age < 40u) {
                    a->local_mag = wr16;
                    a->local_age = 160u;
                }
            }
            *prev_word_hash = wh;
        }
        *word_hash = 2166136261u; *word_len = 0; *word_first = 0;
    } else if (!cur_is_low && !cur_is_esc && cur_b < CTRL_T2_BASE) {
        if (cur_b == CTRL_CAP) {
            if (*word_len > 0) {
                a->w_hist3 = (a->w_hist2 * 131u) ^ *word_hash;
                a->w_hist2 = *word_hash;
                *prev_word_hash = *word_hash; *word_hash = 2166136261u; *word_len = 0; *word_first = 0;
            }
        } else if ((cur_b >= 'a' && cur_b <= 'z') || (cur_b >= 'A' && cur_b <= 'Z') || cur_b == '_') {
            uint8_t lc = (cur_b >= 'A' && cur_b <= 'Z') ? (uint8_t)(cur_b + 32u) : cur_b;
            if (*word_len == 0) *word_first = lc;
            *word_hash = (*word_hash ^ lc) * 16777619u;
            if (*word_len < 255) (*word_len)++;
        } else if (*word_len > 0) {
            if (cur_b != '_' && cur_b != '(' && cur_b != ')' && cur_b != '[' && cur_b != ']') {
                a->w_hist3 = (a->w_hist2 * 131u) ^ *word_hash;
                a->w_hist2 = *word_hash;
                a->pos_chain = (a->pos_chain << 3) | 7u;
                word_done = 1;
            }
            *prev_word_hash = *word_hash; *word_hash = 2166136261u; *word_len = 0; *word_first = 0;
        }
    }
    if (word_done && a->sent_words < 255u) a->sent_words++;

    if (!cur_is_low && !cur_is_esc && cur_b < CTRL_T2_BASE) {
        int is_num_start = (cur_b >= '0' && cur_b <= '9' && *num_len == 0 && a->at_line_start);
        if (cur_b >= '0' && cur_b <= '9') { if (*num_len < 255) (*num_len)++; }
        else *num_len = 0;

        if (cur_b == '.' || cur_b == '!' || cur_b == '?' || cur_b == '\n' || is_num_start) {
            a->pos_chain = 0u;
            a->sent_words = 0u;
            for (int d = 32; d < 64; d++) *(a->h_res + d) >>= 1;
        }
        if (cur_b == '\n' || cur_b == '\r') a->at_line_start = 1u;
        else if (cur_b != ' ' && cur_b != '\t' && vec_rank < 0) a->at_line_start = 0u;
    }
    if (a->sonar_ctx && p_sonar_updB) p_sonar_updB(a->sonar_ctx, cur_b);
    return 0;
}


static double now_sec(void) {
#ifdef _WIN32
    return (double)GetTickCount64() * 0.001;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
#endif
}

EULNO_EXPORT int64_t eulno_shark_encode(
    const uint8_t *src, int64_t n, uint8_t stride, uint8_t table_scale,
    uint8_t *dst, int64_t dst_cap, uint32_t *out_state)
{
    if (!src || !dst || !out_state || !is_valid_params(n, stride, table_scale) || !init_tables()) return -1;
    WordLexicon lx;
    if (lex_build_from_src(&lx, src, n) != 0) return -3;
    int64_t lex_hdr_len = lex_write_header(&lx, dst + 8, dst_cap - 8);
    if (lex_hdr_len < 0) { lex_free(&lx); return -2; }

    uint8_t *wrt_buf = (uint8_t *)malloc((size_t)(n * 2 + 64));
    if (!wrt_buf) { lex_free(&lx); return -3; }
    uint8_t imp_sp = 0u;
    int64_t wn = lex_encode_stream(&lx, src, n, wrt_buf, n * 2 + 64, &imp_sp);
    if (wn <= 0) { lex_free(&lx); free(wrt_buf); return -2; }

    uint8_t *b2r = (uint8_t *)malloc(256u), *hdr_buf = (uint8_t *)malloc(2048u);
    uint16_t *pair_id = (uint16_t *)malloc(65536u * sizeof(uint16_t));
    if (!b2r || !pair_id || !hdr_buf) { lex_free(&lx); free(wrt_buf); free(b2r); free(pair_id); free(hdr_buf); return -2; }
    SharkResonatorArena arena;
    if (arena_alloc(&arena, table_scale) != 0) {
        lex_free(&lx); free(wrt_buf); free(b2r); free(pair_id); free(hdr_buf); return -3;
    }
    int hdr_len = build_tetra_header(wrt_buf, wn, hdr_buf, b2r, pair_id, arena.valid_norm);
    if (hdr_len < 0 || dst_cap < 8 + lex_hdr_len + (int64_t)hdr_len + 64) {
        arena_free(&arena); lex_free(&lx); free(wrt_buf); free(b2r); free(pair_id); free(hdr_buf); return -2;
    }
    *(hdr_buf + 3) = (uint8_t)(imp_sp | (arena.sonar_ctx ? 2u : 0u));

    int64_t max_seg = (wn < SEG_BYTES) ? wn : SEG_BYTES;
    int64_t rev_cap = max_seg * 2 + 1024;
    uint16_t *probs = (uint16_t *)malloc((size_t)max_seg * 8u * sizeof(uint16_t));
    uint8_t *rev_buf = (uint8_t *)malloc((size_t)rev_cap);
    if (!probs || !rev_buf) {
        free(probs); free(rev_buf); arena_free(&arena); lex_free(&lx); free(wrt_buf); free(b2r); free(pair_id); free(hdr_buf); return -3;
    }

    uint64_t uwn = (uint64_t)wn;
    for (int k = 0; k < 8; k++) *(dst + k) = (uint8_t)((uwn >> (8 * k)) & 255u);
    int64_t out_pos = 8 + lex_hdr_len;
    memcpy(dst + out_pos, hdr_buf, (size_t)hdr_len);
    out_pos += (int64_t)hdr_len;

    int64_t act_p1 = -1, act_p2 = -1;
    uint32_t word_hash = 2166136261u, prev_word_hash = 2166136261u;
    uint8_t word_len = 0, word_first = 0, num_len = 0;
    double t0 = now_sec();

    for (int64_t seg_start = 0; seg_start < wn; seg_start += SEG_BYTES) {
        int64_t seg_len = wn - seg_start;
        if (seg_len > SEG_BYTES) seg_len = SEG_BYTES;

        for (int64_t i = seg_start; i < seg_start + seg_len; i++) {
            predict_and_update_byte(&arena, &lx, wrt_buf, i, *(wrt_buf + i), stride, b2r, pair_id,
                &act_p1, &act_p2, &word_hash, &prev_word_hash, &word_len, &word_first,
                &num_len, probs + (i - seg_start) * 8, 1, NULL, NULL, NULL, 0, NULL);
        }

        uint32_t x = RANS_B_L;
        int64_t rpos = 0;
        for (int64_t t = seg_len * 8 - 1; t >= 0; t--) {
            uint8_t bit = (*(wrt_buf + seg_start + (t >> 3)) >> (7 - (t & 7))) & 1u;
            uint16_t p1 = *(probs + t);
            uint32_t f = bit ? (uint32_t)p1 : (RANS_B_M - (uint32_t)p1);
            uint32_t s = bit ? (RANS_B_M - (uint32_t)p1) : 0u;
            uint32_t x_max = ((RANS_B_L >> RANS_B_BITS) << 16) * f;
            while (x >= x_max) {
                if (rpos + 2 > rev_cap) {
                    free(probs); free(rev_buf); arena_free(&arena); lex_free(&lx); free(wrt_buf); free(b2r); free(pair_id); free(hdr_buf); return -4;
                }
                *(rev_buf + rpos++) = (uint8_t)((x >> 8) & 255u);
                *(rev_buf + rpos++) = (uint8_t)(x & 255u);
                x >>= 16;
            }
            x = ((x / f) << RANS_B_BITS) + (x % f) + s;
        }

        if (out_pos + 8 + rpos > dst_cap) {
            free(probs); free(rev_buf); arena_free(&arena); lex_free(&lx); free(wrt_buf); free(b2r); free(pair_id); free(hdr_buf); return -4;
        }
        uint32_t seg_clen = (uint32_t)rpos;
        *(dst + out_pos + 0) = (uint8_t)(x & 255u); *(dst + out_pos + 1) = (uint8_t)((x >> 8) & 255u);
        *(dst + out_pos + 2) = (uint8_t)((x >> 16) & 255u); *(dst + out_pos + 3) = (uint8_t)((x >> 24) & 255u);
        *(dst + out_pos + 4) = (uint8_t)(seg_clen & 255u); *(dst + out_pos + 5) = (uint8_t)((seg_clen >> 8) & 255u);
        *(dst + out_pos + 6) = (uint8_t)((seg_clen >> 16) & 255u); *(dst + out_pos + 7) = (uint8_t)((seg_clen >> 24) & 255u);
        out_pos += 8;
        for (int64_t k = 0; k < rpos; k++) *(dst + out_pos + k) = *(rev_buf + rpos - 1 - k);
        out_pos += rpos;

        if (wn >= SEG_BYTES && !getenv("EULNO_SHARK_QUIET")) {
            int64_t done = seg_start + seg_len;
            double el = now_sec() - t0;
            double eta = (done > 0) ? (el * (double)(wn - done) / (double)done) : 0.0;
            fprintf(stderr, "\r[SHARK-ENC] %5.1f%% | %4lld/%4lld MiB | Zeit: %6.1fs | ETA: %6.1fs   ",
                    100.0 * (double)done / (double)wn, (long long)(done >> 20), (long long)(wn >> 20), el, eta);
            fflush(stderr);
        }
    }
    if (wn >= SEG_BYTES && !getenv("EULNO_SHARK_QUIET")) { fprintf(stderr, "\n"); fflush(stderr); }


    *out_state = RANS_B_L;
    free(probs); free(rev_buf); arena_free(&arena); lex_free(&lx); free(wrt_buf); free(b2r); free(pair_id); free(hdr_buf);
    return out_pos;
}

EULNO_EXPORT int32_t eulno_shark_decode(
    const uint8_t *src, int64_t src_len, uint8_t stride, uint8_t table_scale,
    uint32_t init_state, uint8_t *dst, int64_t n)
{
    (void)init_state;
    if (!src || !dst || src_len < 16 || !is_valid_params(n, stride, table_scale) || !init_tables()) return -1;
    uint64_t uwn = 0;
    for (int k = 0; k < 8; k++) uwn |= ((uint64_t)*(src + k) << (8 * k));
    int64_t wn = (int64_t)uwn;
    if (wn <= 0 || wn > n * 2 + 64) return -2;

    WordLexicon lx;
    int64_t lex_hdr_len = lex_read_header(&lx, src + 8, src_len - 8);
    if (lex_hdr_len < 0) return -2;

    const uint8_t *rsrc = src + 8 + lex_hdr_len;
    int64_t rsrc_len = src_len - 8 - lex_hdr_len;
    if (rsrc_len < 4) { lex_free(&lx); return -2; }
    int n_act = (int)*(rsrc + 0) + 1, n_pairs = (int)*(rsrc + 1) | ((int)*(rsrc + 2) << 8);
    uint8_t imp_sp = *(rsrc + 3) & 1u;
    uint8_t need_sonar = (*(rsrc + 3) >> 1) & 1u;
    int64_t hdr_len = 4 + (int64_t)n_act + (int64_t)n_pairs * 3;
    if (n_pairs > 512 || rsrc_len < hdr_len + 8) { lex_free(&lx); return -2; }

    uint8_t *wrt_buf = (uint8_t *)calloc((size_t)wn, 1u);
    uint8_t *b2r = (uint8_t *)calloc(256u, 1u);
    uint16_t *pair_id = (uint16_t *)calloc(65536u, sizeof(uint16_t));
    if (!wrt_buf || !b2r || !pair_id) { lex_free(&lx); free(wrt_buf); free(b2r); free(pair_id); return -3; }
    for (int k = 0; k < n_pairs; k++) {
        int64_t off = 4 + n_act + k * 3;
        *(pair_id + (((uint32_t)*(rsrc + off) << 8) | *(rsrc + off + 1))) = *(rsrc + off + 2);
    }

    SharkResonatorArena arena;
    if (arena_alloc(&arena, table_scale) != 0) { lex_free(&lx); free(wrt_buf); free(b2r); free(pair_id); return -3; }
    memset(arena.valid_norm, 0, 512u);
    for (int r = 0; r < n_act; r++) {
        uint8_t b = *(rsrc + 4 + r);
        *(b2r + b) = (uint8_t)r;
        uint32_t pr = 1u;
        for (int bp = 7; bp >= 0; bp--) {
            uint8_t bit = (uint8_t)((b >> bp) & 1);
            *(arena.valid_norm + pr) |= (uint8_t)(1u << bit);
            pr = (pr << 1) | bit;
        }
    }
    if (need_sonar && !arena.sonar_ctx && p_sonar_create) {
        for (int tries = 0; tries < 50 && !arena.sonar_ctx; tries++) {
#ifdef _WIN32
            Sleep(20);
#endif
            arena.sonar_ctx = p_sonar_create();
        }
        if (!arena.sonar_ctx) { arena_free(&arena); lex_free(&lx); free(wrt_buf); free(b2r); free(pair_id); return -3; }
    }

    int64_t pos = hdr_len, act_p1 = -1, act_p2 = -1;
    uint32_t word_hash = 2166136261u, prev_word_hash = 2166136261u;
    uint8_t word_len = 0, word_first = 0, num_len = 0;
    double t0 = now_sec();

    for (int64_t seg_start = 0; seg_start < wn; seg_start += SEG_BYTES) {
        int64_t seg_len = wn - seg_start;
        if (seg_len > SEG_BYTES) seg_len = SEG_BYTES;
        if (pos + 8 > rsrc_len) { arena_free(&arena); lex_free(&lx); free(wrt_buf); free(b2r); free(pair_id); return -2; }

        uint32_t x = (uint32_t)*(rsrc + pos + 0) | ((uint32_t)*(rsrc + pos + 1) << 8) |
                     ((uint32_t)*(rsrc + pos + 2) << 16) | ((uint32_t)*(rsrc + pos + 3) << 24);
        uint32_t seg_clen = (uint32_t)*(rsrc + pos + 4) | ((uint32_t)*(rsrc + pos + 5) << 8) |
                            ((uint32_t)*(rsrc + pos + 6) << 16) | ((uint32_t)*(rsrc + pos + 7) << 24);
        pos += 8;
        int64_t seg_end = pos + (int64_t)seg_clen;
        if (seg_end > rsrc_len) { arena_free(&arena); lex_free(&lx); free(wrt_buf); free(b2r); free(pair_id); return -2; }

        for (int64_t i = seg_start; i < seg_start + seg_len; i++) {
            if (predict_and_update_byte(&arena, &lx, wrt_buf, i, 0, stride, b2r, pair_id,
                &act_p1, &act_p2, &word_hash, &prev_word_hash, &word_len, &word_first,
                &num_len, NULL, 0, &x, rsrc, &pos, seg_end, wrt_buf + i) != 0) {
                arena_free(&arena); lex_free(&lx); free(wrt_buf); free(b2r); free(pair_id); return -4;
            }
        }
        if (x != RANS_B_L || pos != seg_end) { arena_free(&arena); lex_free(&lx); free(wrt_buf); free(b2r); free(pair_id); return -5; }

        if (wn >= SEG_BYTES && !getenv("EULNO_SHARK_QUIET")) {
            int64_t done = seg_start + seg_len;
            double el = now_sec() - t0;
            double eta = (done > 0) ? (el * (double)(wn - done) / (double)done) : 0.0;
            fprintf(stderr, "\r[SHARK-DEC] %5.1f%% | %4lld/%4lld MiB | Zeit: %6.1fs | ETA: %6.1fs   ",
                    100.0 * (double)done / (double)wn, (long long)(done >> 20), (long long)(wn >> 20), el, eta);
            fflush(stderr);
        }
    }
    if (wn >= SEG_BYTES && !getenv("EULNO_SHARK_QUIET")) { fprintf(stderr, "\n"); fflush(stderr); }


    int64_t dec_n = lex_decode_stream(&lx, wrt_buf, wn, dst, n, imp_sp);
    lex_free(&lx); arena_free(&arena); free(wrt_buf); free(b2r); free(pair_id);
    return (pos == rsrc_len && dec_n == n) ? 0 : -5;
}


EULNO_EXPORT int64_t eulno_shark_xray_wrt(
    const uint8_t *src, int64_t n, uint8_t *wrt_out, int64_t wrt_cap,
    char *report_out, int64_t report_cap
) {
    if (!src || n <= 0 || !wrt_out || !report_out || !init_tables()) return -1;
    WordLexicon lx;
    if (lex_build_from_src(&lx, src, n) != 0) return -2;
    uint8_t imp_sp = 0u;
    int64_t wn = lex_encode_stream(&lx, src, n, wrt_out, wrt_cap, &imp_sp);
    if (wn <= 0) { lex_free(&lx); return -3; }

    int64_t tok_1b = 0, tok_2b = 0, cache_2b = 0, esc_cnt = 0, cap_cnt = 0, raw_cnt = 0;
    int64_t i = 0;
    while (i < wn) {
        uint8_t c = *(wrt_out + i++);
        if (c == CTRL_CACHE && i < wn) { cache_2b++; i++; }
        else if (c == CTRL_CAP || c == CTRL_NOSPACE) { cap_cnt++; }
        else if (c == CTRL_ESC && i < wn) { esc_cnt++; i++; }
        else if (*(CTRL_B_TO_ID + c) >= 0) { tok_1b++; }
        else if (c >= CTRL_T2_BASE && i < wn) { tok_2b++; i++; }
        else { raw_cnt++; }
    }
    int pos = snprintf(report_out, (size_t)report_cap,
        "LEX_WORDS=%d / %d (FREI=%d) | ORIG_BYTES=%lld | WRT_BYTES=%lld (%.2f%%)\n"
        "TOK_1BYTE=%lld | TOK_2BYTE=%lld | CACHE_2B=%lld | CAP_125=%lld | ESC_127=%lld | RAW_ASCII=%lld\n"
        "--- TOP 30 LEXIKON-EINTRAEGE ---\n",
        lx.n_words, MAX_WORDS, MAX_WORDS - lx.n_words, (long long)n, (long long)wn, (double)wn * 100.0 / (double)n,
        (long long)tok_1b, (long long)tok_2b, (long long)cache_2b, (long long)cap_cnt,
        (long long)esc_cnt, (long long)raw_cnt);

    int show = (lx.n_words < 30) ? lx.n_words : 30;
    for (int r = 0; r < show && pos < report_cap - 64; r++) {
        uint8_t len = *(lx.lens + r);
        const uint8_t *wp = lx.pool + *(lx.offs + r);
        pos += snprintf(report_out + pos, (size_t)(report_cap - pos), "[ID:%05d|pos=%u] \"", r, *(lx.pos_tags + r));
        for (int q = 0; q < len && pos < report_cap - 16; q++) {
            uint8_t ch = *(wp + q);
            *(report_out + pos++) = (ch >= 32 && ch < 127) ? (char)ch : '.';
        }
        pos += snprintf(report_out + pos, (size_t)(report_cap - pos), "\"\n");
    }
    if (pos < report_cap) *(report_out + pos) = '\0';
    lex_free(&lx);
    return wn;
}
