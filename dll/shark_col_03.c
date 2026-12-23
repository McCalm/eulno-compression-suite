/* ==============================================================================
 * FILE:         dll/shark_col_03.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * CODENAME:     EULNO
 * PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
 * MODULE:       COL_03 — Calm Word/XML-Tag Vault, Implicit-Space & 2D-Digit-Sonar
 * VERSION:      v2.1.0-beta
 * DATE:         2026-12-23 04:12
 *
 * DESCRIPTION:  Canonical implementation of COL_03_WORD_SONAR_1D_RW22_REF_06_03_01
 *               (see REF_INDEX.md § 16). Performs structural lexical tokenization
 *               and 2D column-aligned numeric decorrelation prior to COL_01 rANS.
 *
 *               Mathematical & Algorithmic Model:
 *               Discovers up to 16,384 high-gain words, XML/HTML tags, entities,
 *               and Wiki-markup tokens via FNV-1a 64-bit probing, assigns minimum
 *               Hamming-transition 15-bit codes (0x8001..0xC000) in lexicographic
 *               front-coded order, applies implicit trailing-space elision (flagged
 *               on bit 7 of EWS3 header byte 3), and decorrelates tabular digits
 *               modulo 10 against the preceding row's column slot (0 float, § 1).
 * ============================================================================== */

#include "shark_worker_internal.h"

enum {
    COL03_MAX_VOCAB   = 16384u,
    COL03_MIN_PAT_LEN = 3u,
    COL03_MAX_PAT_LEN = 24u,
    COL03_HASH_BITS   = 19u,
    COL03_HASH_SIZE   = (1u << COL03_HASH_BITS),
    COL03_HASH_MASK   = (COL03_HASH_SIZE - 1u),
    COL03_SONAR_COLS  = 32u,
    COL03_SONAR_DIGS  = 16u
};

static uint32_t col03_popcnt32(uint32_t x) {
    x = x - ((x >> 1) & 0x55555555u);
    x = (x & 0x33333333u) + ((x >> 2) & 0x33333333u);
    return (((x + (x >> 4)) & 0x0F0F0F0Fu) * 0x01010101u) >> 24;
}

typedef struct { uint16_t code; uint8_t trans; } Col03CalmEntry;

static int col03_cmp_calm(const void *a, const void *b) {
    const Col03CalmEntry *ea = (const Col03CalmEntry *)a;
    const Col03CalmEntry *eb = (const Col03CalmEntry *)b;
    if (ea->trans != eb->trans) return (ea->trans < eb->trans) ? -1 : 1;
    return (ea->code < eb->code) ? -1 : (ea->code > eb->code ? 1 : 0);
}

static void col03_build_calm_codes(uint16_t *out_codes, uint32_t count) {
    Col03CalmEntry *arr = (Col03CalmEntry *)malloc(COL03_MAX_VOCAB * sizeof(Col03CalmEntry));
    if (!arr) return;
    for (uint32_t i = 0u; i < COL03_MAX_VOCAB; i++) {
        uint16_t c = (uint16_t)(i + 1u);
        uint32_t w = 0x8000u | (uint32_t)c;
        arr[i].code = c;
        arr[i].trans = (uint8_t)col03_popcnt32((w ^ (w >> 1)) & 0x7FFFu);
    }
    qsort(arr, COL03_MAX_VOCAB, sizeof(Col03CalmEntry), col03_cmp_calm);
    for (uint32_t i = 0u; i < count && i < COL03_MAX_VOCAB; i++) out_codes[i] = arr[i].code;
    free(arr);
}

static inline int col03_is_word(uint8_t b) {
    return ((b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || (b >= '0' && b <= '9') || b == '_');
}
static inline int col03_is_tag_inner(uint8_t b) {
    return (col03_is_word(b) || b == '/' || b == ':' || b == '=' || b == '-' || b == ' ' || b == '|' || b == '.');
}

typedef struct { uint64_t hash; uint32_t offset; uint32_t count; uint8_t len; } Col03HashSlot;
typedef struct { uint32_t offset; int32_t gain; uint8_t len; } Col03Cand;
typedef struct { uint8_t bytes[COL03_MAX_PAT_LEN]; uint8_t len; } Col03Word;

static int col03_cmp_cand_desc(const void *a, const void *b) {
    const Col03Cand *ca = (const Col03Cand *)a, *cb = (const Col03Cand *)b;
    if (ca->gain != cb->gain) return (ca->gain > cb->gain) ? -1 : 1;
    return (ca->len > cb->len) ? -1 : (ca->len < cb->len ? 1 : 0);
}
static int col03_cmp_vocab_lex(const void *a, const void *b) {
    const Col03Word *va = (const Col03Word *)a, *vb = (const Col03Word *)b;
    uint8_t m = (va->len < vb->len) ? va->len : vb->len;
    int r = memcmp(va->bytes, vb->bytes, m);
    if (r != 0) return r;
    return (va->len < vb->len) ? -1 : (va->len > vb->len ? 1 : 0);
}
static uint64_t col03_fnv1a64(const uint8_t *p, uint8_t len) {
    uint64_t h = 14695981039346656037ULL;
    for (uint8_t i = 0u; i < len; i++) { h ^= (uint64_t)p[i]; h *= 1099511628211ULL; }
    return h ? h : 1ULL;
}
static void col03_hash_insert(Col03HashSlot *tbl, const uint8_t *src, uint32_t pos, uint8_t len) {
    uint64_t h = col03_fnv1a64(src + pos, len);
    uint32_t idx = (uint32_t)(h & COL03_HASH_MASK);
    for (uint32_t probe = 0u; probe < 64u; probe++) {
        Col03HashSlot *s = &tbl[idx];
        if (s->hash == 0u) { s->hash = h; s->offset = pos; s->count = 1u; s->len = len; return; }
        if (s->hash == h && s->len == len && memcmp(src + s->offset, src + pos, len) == 0) { s->count++; return; }
        idx = (idx + 1u) & COL03_HASH_MASK;
    }
}

static uint32_t col03_learn_vocab(const uint8_t *src, uint32_t n, Col03Word **out_vocab) {
    *out_vocab = NULL;
    if (n < 64u) return 0u;
    Col03HashSlot *tbl = (Col03HashSlot *)calloc(COL03_HASH_SIZE, sizeof(Col03HashSlot));
    if (!tbl) return 0u;
    uint32_t step = (n > 16777216u) ? 2u : 1u, i = 0u;
    while (i + COL03_MIN_PAT_LEN <= n) {
        uint8_t b = src[i];
        if (col03_is_word(b)) {
            uint32_t e = i + 1u;
            while (e < n && (e - i) < COL03_MAX_PAT_LEN && col03_is_word(src[e])) e++;
            uint8_t plen = (uint8_t)(e - i);
            if (plen >= COL03_MIN_PAT_LEN) { col03_hash_insert(tbl, src, i, plen); i = e; continue; }
        } else if (b == '<' && i + 3u < n) {
            uint32_t e = i + 1u;
            while (e < n && (e + 1u - i) < COL03_MAX_PAT_LEN && col03_is_tag_inner(src[e])) e++;
            if (e < n && src[e] == '>' && (e + 1u - i) >= COL03_MIN_PAT_LEN) { col03_hash_insert(tbl, src, i, (uint8_t)(e + 1u - i)); i = e + 1u; continue; }
        } else if (b == '&' && i + 3u < n) {
            uint32_t e = i + 1u;
            while (e < n && (e + 1u - i) < 12u && col03_is_word(src[e])) e++;
            if (e < n && src[e] == ';' && (e + 1u - i) >= COL03_MIN_PAT_LEN) { col03_hash_insert(tbl, src, i, (uint8_t)(e + 1u - i)); i = e + 1u; continue; }
        } else if ((b == '[' && i + 4u < n && src[i + 1u] == '[') || (b == '{' && i + 4u < n && src[i + 1u] == '{')) {
            uint8_t cc = (b == '[') ? ']' : '}';
            uint32_t e = i + 2u;
            while (e + 1u < n && (e + 2u - i) < COL03_MAX_PAT_LEN && col03_is_tag_inner(src[e])) e++;
            if (e + 1u < n && src[e] == cc && src[e + 1u] == cc) { col03_hash_insert(tbl, src, i, (uint8_t)(e + 2u - i)); i = e + 2u; continue; }
        }
        i += step;
    }
    uint32_t cand_cap = 0u;
    for (uint32_t k = 0u; k < COL03_HASH_SIZE; k++) if (tbl[k].hash != 0u && tbl[k].count >= 4u) cand_cap++;
    if (cand_cap == 0u) { free(tbl); return 0u; }
    Col03Cand *cands = (Col03Cand *)malloc(cand_cap * sizeof(Col03Cand));
    if (!cands) { free(tbl); return 0u; }
    uint32_t c_num = 0u;
    for (uint32_t k = 0u; k < COL03_HASH_SIZE; k++) {
        if (tbl[k].hash == 0u || tbl[k].count < 4u) continue;
        int32_t plen = (int32_t)tbl[k].len, gain = (plen - 2) * (int32_t)(tbl[k].count * step) - (plen + 2);
        if (gain > 12) { cands[c_num].offset = tbl[k].offset; cands[c_num].gain = gain; cands[c_num].len = tbl[k].len; c_num++; }
    }
    qsort(cands, c_num, sizeof(Col03Cand), col03_cmp_cand_desc);
    uint32_t vlen = (c_num > COL03_MAX_VOCAB) ? COL03_MAX_VOCAB : c_num;
    Col03Word *vocab = (Col03Word *)malloc((vlen > 0u ? vlen : 1u) * sizeof(Col03Word));
    if (!vocab) { free(cands); free(tbl); return 0u; }
    for (uint32_t k = 0u; k < vlen; k++) { vocab[k].len = cands[k].len; memcpy(vocab[k].bytes, src + cands[k].offset, cands[k].len); }
    free(cands); free(tbl);
    qsort(vocab, vlen, sizeof(Col03Word), col03_cmp_vocab_lex);
    *out_vocab = vocab;
    return vlen;
}

typedef struct { int32_t *head; int32_t *next; } Col03PrefixIdx;

static int col03_build_prefix(const Col03Word *vocab, uint32_t vlen, Col03PrefixIdx *pi) {
    pi->head = (int32_t *)malloc(65536u * sizeof(int32_t));
    pi->next = (int32_t *)malloc((vlen > 0u ? vlen : 1u) * sizeof(int32_t));
    if (!pi->head || !pi->next) { free(pi->head); free(pi->next); return 0; }
    for (uint32_t k = 0u; k < 65536u; k++) pi->head[k] = -1;
    for (uint32_t tlen = COL03_MIN_PAT_LEN; tlen <= COL03_MAX_PAT_LEN; tlen++) {
        for (uint32_t idx = 0u; idx < vlen; idx++) {
            if (vocab[idx].len != tlen) continue;
            uint32_t key = ((uint32_t)vocab[idx].bytes[0] << 8) | (uint32_t)vocab[idx].bytes[1];
            pi->next[idx] = pi->head[key]; pi->head[key] = (int32_t)idx;
        }
    }
    return 1;
}

static uint8_t *col03_pack_vocab(const Col03Word *vocab, uint32_t vlen, uint32_t *out_len) {
    uint8_t *buf = (uint8_t *)malloc(4u + vlen * (2u + COL03_MAX_PAT_LEN));
    if (!buf) return NULL;
    shark_wr_le32(buf, vlen);
    uint32_t pos = 4u; const uint8_t *prev = NULL; uint8_t prev_len = 0u;
    for (uint32_t i = 0u; i < vlen; i++) {
        uint8_t sh = 0u;
        if (prev) { uint8_t m = (prev_len < vocab[i].len) ? prev_len : vocab[i].len; while (sh < m && prev[sh] == vocab[i].bytes[sh]) sh++; }
        uint8_t slen = (uint8_t)(vocab[i].len - sh);
        buf[pos++] = sh; buf[pos++] = slen; memcpy(buf + pos, vocab[i].bytes + sh, slen); pos += slen;
        prev = vocab[i].bytes; prev_len = vocab[i].len;
    }
    *out_len = pos; return buf;
}

static Col03Word *col03_unpack_vocab(const uint8_t *buf, uint32_t buf_len, uint32_t *out_vlen) {
    if (buf_len < 4u) return NULL;
    uint32_t vlen = shark_rd_le32(buf);
    if (vlen > COL03_MAX_VOCAB) return NULL;
    Col03Word *vocab = (Col03Word *)malloc((vlen > 0u ? vlen : 1u) * sizeof(Col03Word));
    if (!vocab) return NULL;
    uint32_t pos = 4u;
    for (uint32_t i = 0u; i < vlen; i++) {
        if (pos + 2u > buf_len) { free(vocab); return NULL; }
        uint8_t sh = buf[pos++], slen = buf[pos++];
        if ((uint32_t)sh + (uint32_t)slen > COL03_MAX_PAT_LEN || pos + slen > buf_len) { free(vocab); return NULL; }
        if (sh > 0u) { if (i == 0u || sh > vocab[i - 1u].len) { free(vocab); return NULL; } memcpy(vocab[i].bytes, vocab[i - 1u].bytes, sh); }
        memcpy(vocab[i].bytes + sh, buf + pos, slen); pos += slen; vocab[i].len = (uint8_t)(sh + slen);
    }
    if (pos != buf_len) { free(vocab); return NULL; }
    *out_vlen = vlen; return vocab;
}

typedef struct {
    uint8_t prev_grid[COL03_SONAR_COLS][COL03_SONAR_DIGS];
    uint8_t prev_len[COL03_SONAR_COLS];
    uint8_t col_idx, dig_pos, in_num;
} Col03Sonar;

static inline int col03_is_sep(uint8_t b) { return (b == ';' || b == ',' || b == '\t' || b == '|'); }

static inline uint8_t col03_sonar_fwd(Col03Sonar *sg, uint8_t b) {
    if (b == '\n' || b == '\r') {
        if (sg->in_num && sg->dig_pos > 0u) sg->prev_len[sg->col_idx & 31u] = sg->dig_pos;
        sg->in_num = 0u; sg->dig_pos = 0u; sg->col_idx = 0u; return b;
    }
    if (b >= '0' && b <= '9') {
        uint8_t d = (uint8_t)(b - '0'), col = sg->col_idx & 31u, pos = sg->dig_pos;
        sg->in_num = 1u;
        if (pos < COL03_SONAR_DIGS) {
            uint8_t above = sg->prev_grid[col][pos];
            sg->prev_grid[col][pos] = d; sg->dig_pos = (uint8_t)(pos + 1u);
            if (col > 0u && pos < sg->prev_len[col]) return (uint8_t)('0' + ((d + 10u - above) % 10u));
        }
        return b;
    }
    if (sg->in_num) { if (sg->dig_pos > 0u) sg->prev_len[sg->col_idx & 31u] = sg->dig_pos; sg->in_num = 0u; sg->dig_pos = 0u; }
    if (col03_is_sep(b) && sg->col_idx + 1u < COL03_SONAR_COLS) sg->col_idx++;
    return b;
}

static inline uint8_t col03_sonar_inv(Col03Sonar *sg, uint8_t b) {
    if (b == '\n' || b == '\r') {
        if (sg->in_num && sg->dig_pos > 0u) sg->prev_len[sg->col_idx & 31u] = sg->dig_pos;
        sg->in_num = 0u; sg->dig_pos = 0u; sg->col_idx = 0u; return b;
    }
    if (b >= '0' && b <= '9') {
        uint8_t diff = (uint8_t)(b - '0'), col = sg->col_idx & 31u, pos = sg->dig_pos;
        sg->in_num = 1u;
        if (pos < COL03_SONAR_DIGS) {
            uint8_t above = sg->prev_grid[col][pos];
            uint8_t d = (col > 0u && pos < sg->prev_len[col]) ? (uint8_t)((above + diff) % 10u) : diff;
            sg->prev_grid[col][pos] = d; sg->dig_pos = (uint8_t)(pos + 1u);
            return (uint8_t)('0' + d);
        }
        return b;
    }
    if (sg->in_num) { if (sg->dig_pos > 0u) sg->prev_len[sg->col_idx & 31u] = sg->dig_pos; sg->in_num = 0u; sg->dig_pos = 0u; }
    if (col03_is_sep(b) && sg->col_idx + 1u < COL03_SONAR_COLS) sg->col_idx++;
    return b;
}

static int32_t col_03_word_sonar_1d_rw22_ref_06_03_01_fwd(
    const uint8_t * SHARK_RESTRICT src, int32_t n, uint8_t table_scale,
    uint8_t * SHARK_RESTRICT dst, int32_t dst_cap
) {
    if (!src || !dst || n <= 0 || n > COL01_MAX_SAFE_N) return SHARK_ERR_NULL_OR_BOUNDS;
    if (!col01_valid_params(n, table_scale)) return SHARK_ERR_INVALID_SCALE;
    if (dst_cap < 2100) return SHARK_ERR_DST_CAP;
    uint32_t un = (uint32_t)n;
    Col03Word *vocab = NULL;
    uint32_t vlen = col03_learn_vocab(src, un, &vocab);
    if (vlen == 0u) { free(vocab); return SHARK_ERR_COL03_VOCAB_EMPTY; }
    uint16_t *t1_codes = (uint16_t *)malloc(vlen * sizeof(uint16_t));
    if (!t1_codes) { free(vocab); return SHARK_ERR_OOM; }
    col03_build_calm_codes(t1_codes, vlen);
    Col03PrefixIdx pi;
    if (!col03_build_prefix(vocab, vlen, &pi)) { free(t1_codes); free(vocab); return SHARK_ERR_OOM; }
    size_t tok_cap = (size_t)un * 3u + 64u;
    uint8_t *tok_buf = (uint8_t *)malloc(tok_cap);
    if (!tok_buf) { free(pi.head); free(pi.next); free(t1_codes); free(vocab); return SHARK_ERR_OOM; }

    uint32_t sp_after = 0u, nosp_after = 0u, probe_i = 0u;
    while (probe_i < un) {
        int32_t m_idx = -1;
        if (probe_i + COL03_MIN_PAT_LEN <= un) {
            uint32_t key = ((uint32_t)src[probe_i] << 8) | (uint32_t)src[probe_i + 1u];
            for (int32_t cur = pi.head[key]; cur >= 0; cur = pi.next[cur]) {
                uint8_t plen = vocab[cur].len;
                if (probe_i + plen <= un && memcmp(src + probe_i, vocab[cur].bytes, plen) == 0) { m_idx = cur; break; }
            }
        }
        if (m_idx >= 0) {
            uint32_t nxt = probe_i + vocab[m_idx].len;
            if (nxt < un && src[nxt] == 0x20u) sp_after++; else nosp_after++;
            probe_i = nxt;
        } else { probe_i++; }
    }
    uint8_t imp_sp = (sp_after > (nosp_after * 4u) && sp_after >= 32u) ? 1u : 0u;

    Col03Sonar sg;
    memset(&sg, 0, sizeof(sg));
    memset(sg.prev_grid, 10u, sizeof(sg.prev_grid));
    size_t tpos = 0u; uint32_t i = 0u;
    while (i < un) {
        if (tpos + 4u > tok_cap) { free(pi.head); free(pi.next); free(t1_codes); free(tok_buf); free(vocab); return SHARK_ERR_DST_CAP; }
        int32_t matched_idx = -1;
        if (i + COL03_MIN_PAT_LEN <= un) {
            uint32_t key = ((uint32_t)src[i] << 8) | (uint32_t)src[i + 1u];
            for (int32_t cur = pi.head[key]; cur >= 0; cur = pi.next[cur]) {
                uint8_t plen = vocab[cur].len;
                if (i + plen <= un && memcmp(src + i, vocab[cur].bytes, plen) == 0) { matched_idx = cur; break; }
            }
        }
        if (matched_idx >= 0) {
            uint8_t plen = vocab[matched_idx].len;
            for (uint8_t q = 0u; q < plen; q++) (void)col03_sonar_fwd(&sg, src[i + q]);
            uint16_t c15 = t1_codes[(uint32_t)matched_idx];
            tok_buf[tpos++] = (uint8_t)(0x80u | ((c15 >> 8) & 0x7Fu));
            tok_buf[tpos++] = (uint8_t)(c15 & 0xFFu);
            i += plen;
            if (imp_sp) {
                if (i < un && src[i] == 0x20u) { (void)col03_sonar_fwd(&sg, 0x20u); i++; }
                else { tok_buf[tpos++] = 0xFFu; tok_buf[tpos++] = 0xFFu; }
            }
        } else {
            uint8_t b = col03_sonar_fwd(&sg, src[i++]);
            if (b < 128u) tok_buf[tpos++] = b;
            else { tok_buf[tpos++] = 0x80u; tok_buf[tpos++] = 0x00u; tok_buf[tpos++] = b; }
        }
    }
    free(pi.head); free(pi.next); free(t1_codes);
    if (tpos >= (size_t)(un - (un >> 4))) { free(tok_buf); free(vocab); return SHARK_ERR_MDL_BYPASS; }

    uint32_t raw_vhdr_len = 0u;
    uint8_t *raw_vhdr = col03_pack_vocab(vocab, vlen, &raw_vhdr_len);
    free(vocab);
    if (!raw_vhdr) { free(tok_buf); return SHARK_ERR_OOM; }
    if (dst_cap < (int32_t)(24u + raw_vhdr_len + 2060u)) { free(raw_vhdr); free(tok_buf); return SHARK_ERR_DST_CAP; }

    memcpy(dst, "EWS3", 4u);
    memcpy(dst + 20, raw_vhdr, raw_vhdr_len);
    free(raw_vhdr);

    int32_t comp_body_len = col_01_text_rans_ctx_1d_rw22_ref_06_01_01_fwd(
        tok_buf, (int32_t)tpos, table_scale,
        dst + 20 + (int32_t)raw_vhdr_len, dst_cap - 20 - (int32_t)raw_vhdr_len
    );
    free(tok_buf);
    if (comp_body_len <= 0) return (comp_body_len < 0) ? comp_body_len : SHARK_ERR_MDL_BYPASS;
    int32_t total_out = 20 + (int32_t)raw_vhdr_len + comp_body_len;
    if (total_out >= n) return SHARK_ERR_MDL_BYPASS;

    shark_wr_le32(dst + 4, un);
    shark_wr_le32(dst + 8, raw_vhdr_len);
    shark_wr_le32(dst + 12, (uint32_t)tpos);
    shark_wr_le32(dst + 16, (uint32_t)comp_body_len);
    dst[3] = (uint8_t)('3' | ((imp_sp & 1u) << 7));
    return total_out;
}

static int32_t col_03_word_sonar_1d_rw22_ref_06_03_01_inv(
    const uint8_t * SHARK_RESTRICT src, int32_t src_len,
    uint8_t * SHARK_RESTRICT dst, int32_t expected_n
) {
    if (!src || !dst || src_len < 24 || expected_n <= 0 || expected_n > COL01_MAX_SAFE_N) return SHARK_ERR_NULL_OR_BOUNDS;
    if (src[0] != 'E' || src[1] != 'W' || src[2] != 'S' || (src[3] & 0x7Fu) != '3') return SHARK_ERR_COL03_MAGIC;
    uint8_t imp_sp = (src[3] >> 7) & 1u;
    uint32_t orig_n = shark_rd_le32(src + 4), raw_vhdr_len = shark_rd_le32(src + 8);
    uint32_t tok_len = shark_rd_le32(src + 12), comp_body_len = shark_rd_le32(src + 16);
    if (orig_n != (uint32_t)expected_n || tok_len == 0u || tok_len > (orig_n * 3u + 64u) ||
        (uint64_t)20u + (uint64_t)raw_vhdr_len + (uint64_t)comp_body_len != (uint64_t)(uint32_t)src_len) {
        return SHARK_ERR_COL03_MAGIC;
    }

    uint32_t vlen = 0u;
    Col03Word *vocab = col03_unpack_vocab(src + 20, raw_vhdr_len, &vlen);
    if (!vocab) return SHARK_ERR_COL03_VOCAB_CORRUPT;
    uint16_t *t1_codes = (uint16_t *)malloc((vlen > 0u ? vlen : 1u) * sizeof(uint16_t));
    uint32_t *t1_map = (uint32_t *)malloc(32768u * sizeof(uint32_t));
    if (!t1_codes || !t1_map) { free(t1_codes); free(t1_map); free(vocab); return SHARK_ERR_OOM; }
    memset(t1_map, 0xFF, 32768u * sizeof(uint32_t));
    col03_build_calm_codes(t1_codes, vlen);
    for (uint32_t r = 0u; r < vlen; r++) t1_map[t1_codes[r]] = r;
    free(t1_codes);

    uint8_t *tok_buf = (uint8_t *)malloc(tok_len);
    if (!tok_buf) { free(t1_map); free(vocab); return SHARK_ERR_OOM; }
    if (col_01_text_rans_ctx_1d_rw22_ref_06_01_01_inv(src + 20 + raw_vhdr_len, (int32_t)comp_body_len, tok_buf, (int32_t)tok_len) != SHARK_OK) {
        free(tok_buf); free(t1_map); free(vocab);
        return SHARK_ERR_COL03_RANS_INV;
    }

    Col03Sonar sg;
    memset(&sg, 0, sizeof(sg));
    memset(sg.prev_grid, 10u, sizeof(sg.prev_grid));
    uint32_t tpos = 0u, dpos = 0u;
    while (tpos < tok_len) {
        uint8_t b = tok_buf[tpos++];
        if (b < 128u) {
            if (dpos >= orig_n) { free(tok_buf); free(t1_map); free(vocab); return SHARK_ERR_COL03_TOK_OOB; }
            dst[dpos++] = col03_sonar_inv(&sg, b);
        } else {
            if (tpos >= tok_len) { free(tok_buf); free(t1_map); free(vocab); return SHARK_ERR_COL03_TOK_OOB; }
            uint8_t lo = tok_buf[tpos++];
            uint16_t c15 = ((uint16_t)(b & 0x7Fu) << 8) | (uint16_t)lo;
            if (c15 == 0u) {
                if (tpos >= tok_len || dpos >= orig_n) { free(tok_buf); free(t1_map); free(vocab); return SHARK_ERR_COL03_TOK_OOB; }
                dst[dpos++] = col03_sonar_inv(&sg, tok_buf[tpos++]);
            } else {
                uint32_t r = (c15 < 32768u) ? t1_map[c15] : 0xFFFFFFFFu;
                if (r >= vlen || dpos + vocab[r].len > orig_n) { free(tok_buf); free(t1_map); free(vocab); return SHARK_ERR_COL03_TOK_OOB; }
                for (uint8_t q = 0u; q < vocab[r].len; q++) {
                    uint8_t cb = vocab[r].bytes[q];
                    (void)col03_sonar_fwd(&sg, cb);
                    dst[dpos++] = cb;
                }
                if (imp_sp) {
                    if (tpos + 2u <= tok_len && tok_buf[tpos] == 0xFFu && tok_buf[tpos + 1u] == 0xFFu) {
                        tpos += 2u;
                    } else if (dpos < orig_n) {
                        dst[dpos++] = col03_sonar_inv(&sg, 0x20u);
                    }
                }
            }
        }
    }
    free(tok_buf); free(t1_map); free(vocab);
    return (dpos == orig_n) ? SHARK_OK : SHARK_ERR_COL03_LEN_MISMATCH;
}

/**
 * @brief      COL_03 Calm Word/XML-Tag Vault, Implicit-Space & 2D-Digit-Sonar Encoder (REF_06_03_01).
 * @math       16K FNV-1a front-coded vault + bit-7 implicit space + mod-10 2D digit sonar -> COL_01 rANS.
 * @return     Compressed byte count (> 0) on success, or negative SHARK_ERR_* code (< 0) on error.
 */
SHARK_WORKER_API int32_t shark_worker_col_03_word_sonar_fwd(
    const uint8_t *src, int32_t n, uint8_t table_scale, uint8_t *dst, int32_t dst_cap
) {
    return col_03_word_sonar_1d_rw22_ref_06_03_01_fwd(src, n, table_scale, dst, dst_cap);
}

/**
 * @brief      COL_03 Calm Word/XML-Tag Vault, Implicit-Space & 2D-Digit-Sonar Decoder (REF_06_03_01).
 * @invariant  Recovers exact byte sequence X of length expected_n (rc == SHARK_OK = 0).
 * @return     SHARK_OK (0) on exact reconstruction, or negative SHARK_ERR_* code (< 0) on error.
 */
SHARK_WORKER_API int32_t shark_worker_col_03_word_sonar_inv(
    const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n
) {
    return col_03_word_sonar_1d_rw22_ref_06_03_01_inv(src, src_len, dst, expected_n);
}

