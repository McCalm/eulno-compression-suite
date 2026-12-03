/* ==============================================================================
 * FILE:         dll/eulno_shark_mtf_tetra.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       Gear 5 (G5_MTF_TETRA) - 3D-Tetrahedron Residuals + Move-To-Front
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.0.0
 * ============================================================================== */

#include "eulno_rans.h"

static void g5_predict_fwd(const uint8_t *src, int32_t n, uint8_t *res_out, int32_t nib_len) {
    int32_t plane_sz = 1024;
    int32_t z_dim = (nib_len + plane_sz - 1) / plane_sz;
    uint8_t *vol = (uint8_t *)calloc((size_t)z_dim * (size_t)plane_sz, 1u);
    if (!vol) return;
    for (int32_t i = 0; i < n; i++) {
        vol[i * 2 + 0] = (uint8_t)(src[i] >> 4);
        vol[i * 2 + 1] = (uint8_t)(src[i] & 0x0Fu);
    }
    for (int32_t z = 0; z < z_dim; z++) {
        const uint8_t *pz_prev = (z > 0) ? (vol + (z - 1) * plane_sz) : NULL;
        const uint8_t *pz_curr = vol + z * plane_sz;
        for (int y = 0; y < 32; y++) {
            for (int x = 0; x < 32; x++) {
                int32_t idx = z * plane_sz + y * 32 + x;
                if (idx >= nib_len) { free(vol); return; }
                int vx  = (x > 0) ? (int)pz_curr[y * 32 + (x - 1)] : 0;
                int vy  = (y > 0) ? (int)pz_curr[(y - 1) * 32 + x] : 0;
                int vz  = (z > 0) ? (int)pz_prev[y * 32 + x]       : 0;
                int vxy = (x > 0 && y > 0) ? (int)pz_curr[(y - 1) * 32 + (x - 1)] : 0;
                int vxz = (x > 0 && z > 0) ? (int)pz_prev[y * 32 + (x - 1)]       : 0;
                int vyz = (y > 0 && z > 0) ? (int)pz_prev[(y - 1) * 32 + x]       : 0;
                int gx = ((vy > vxy) ? (vy - vxy) : (vxy - vy)) + ((vz > vxz) ? (vz - vxz) : (vxz - vz));
                int gy = ((vx > vxy) ? (vx - vxy) : (vxy - vx)) + ((vz > vyz) ? (vz - vyz) : (vyz - vy));
                int gz = ((vx > vxz) ? (vx - vxz) : (vxz - vx)) + ((vy > vyz) ? (vy - vyz) : (vyz - vy));
                int pred = (gz <= gx && gz <= gy) ? vz : ((gy <= gx) ? vy : vx);
                res_out[idx] = (uint8_t)(pz_curr[y * 32 + x] ^ (uint8_t)pred);
            }
        }
    }
    free(vol);
}

static int g5_predict_inv(const uint8_t *res_in, int32_t nib_len, uint8_t *dst, int32_t expected_n) {
    int32_t plane_sz = 1024;
    int32_t z_dim = (nib_len + plane_sz - 1) / plane_sz;
    uint8_t *vol = (uint8_t *)calloc((size_t)z_dim * (size_t)plane_sz, 1u);
    if (!vol) return -3;
    for (int32_t z = 0; z < z_dim; z++) {
        const uint8_t *pz_prev = (z > 0) ? (vol + (z - 1) * plane_sz) : NULL;
        volatile uint8_t *pz_curr = vol + z * plane_sz;
        for (int y = 0; y < 32; y++) {
            for (int x = 0; x < 32; x++) {
                int32_t idx = z * plane_sz + y * 32 + x;
                uint8_t r_val = (idx < nib_len) ? res_in[idx] : 0u;
                int vx  = (x > 0) ? (int)pz_curr[y * 32 + (x - 1)] : 0;
                int vy  = (y > 0) ? (int)pz_curr[(y - 1) * 32 + x] : 0;
                int vz  = (z > 0) ? (int)pz_prev[y * 32 + x]       : 0;
                int vxy = (x > 0 && y > 0) ? (int)pz_curr[(y - 1) * 32 + (x - 1)] : 0;
                int vxz = (x > 0 && z > 0) ? (int)pz_prev[y * 32 + (x - 1)]       : 0;
                int vyz = (y > 0 && z > 0) ? (int)pz_prev[(y - 1) * 32 + x]       : 0;
                int gx = ((vy > vxy) ? (vy - vxy) : (vxy - vy)) + ((vz > vxz) ? (vz - vxz) : (vxz - vz));
                int gy = ((vx > vxy) ? (vx - vxy) : (vxy - vx)) + ((vz > vyz) ? (vz - vyz) : (vyz - vy));
                int gz = ((vx > vxz) ? (vx - vxz) : (vxz - vx)) + ((vy > vyz) ? (vy - vyz) : (vyz - vy));
                int pred = (gz <= gx && gz <= gy) ? vz : ((gy <= gx) ? vy : vx);
                pz_curr[y * 32 + x] = (uint8_t)(r_val ^ (uint8_t)pred);
            }
        }
    }
    for (int32_t i = 0; i < expected_n; i++) dst[i] = (uint8_t)((vol[i * 2 + 0] << 4) | vol[i * 2 + 1]);
    free(vol);
    return 0;
}

static int32_t g5_pack_runs(const uint8_t *syms, int32_t nib_len, uint8_t *tok_out) {
    int32_t i = 0, o = 0;
    while (i < nib_len) {
        if (syms[i] == 0u) {
            int32_t run = 1;
            while (i + run < nib_len && syms[i + run] == 0u && run < 32768) run++;
            if (run == 32768)     { tok_out[o++] = 19u; i += 32768; }
            else if (run >= 4096) { tok_out[o++] = 18u; i += 4096; }
            else if (run >= 512)  { tok_out[o++] = 17u; i += 512; }
            else if (run >= 32)   { tok_out[o++] = 16u; i += 32; }
            else { memset(tok_out + o, 0, (size_t)run); o += run; i += run; }
        } else {
            tok_out[o++] = syms[i++];
        }
    }
    return o;
}

static int g5_unpack_runs(const uint8_t *tokens, int32_t tok_len, uint8_t *syms_out, int32_t expected_nib) {
    int32_t o = 0;
    for (int32_t i = 0; i < tok_len; i++) {
        uint8_t t = tokens[i];
        int32_t add = (t == 16u) ? 32 : ((t == 17u) ? 512 : ((t == 18u) ? 4096 : ((t == 19u) ? 32768 : 0)));
        if (t < 16u) {
            if (o + 1 > expected_nib) return -2;
            syms_out[o++] = t;
        } else if (add > 0) {
            if (o + add > expected_nib) return -2;
            memset(syms_out + o, 0, (size_t)add);
            o += add;
        } else return -2;
    }
    return (o == expected_nib) ? 0 : -2;
}

EULNO_EXPORT int32_t eulno_g5_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap) {
    if (!dst || n < 0 || n > EULNO_MAX_CHUNK || dst_cap < 4) return -1;
    if (n == 0) { eulno_wr_le32(dst, 0u); return 4; }
    if (!src) return -1;
    int32_t nib_len = n * 2;
    uint8_t *res = (uint8_t *)malloc((size_t)nib_len), *tok = (uint8_t *)malloc((size_t)nib_len);
    if (!res || !tok) { free(res); free(tok); return -3; }
    g5_predict_fwd(src, n, res, nib_len);
    uint8_t alpha[16];
    for (int k = 0; k < 16; k++) alpha[k] = (uint8_t)k;
    for (int32_t i = 0; i < nib_len; i++) {
        uint8_t sym = res[i]; int pos = 0;
        while (pos < 15 && alpha[pos] != sym) pos++;
        res[i] = (uint8_t)pos;
        for (int s = pos; s > 0; s--) alpha[s] = alpha[s - 1];
        alpha[0] = sym;
    }
    int32_t tlen = g5_pack_runs(res, nib_len, tok);
    free(res);
    eulno_wr_le32(dst, (uint32_t)n);
    int32_t rlen = eulno_rans256_enc(tok, tlen, dst + 4, dst_cap - 4);
    free(tok);
    return (rlen < 0) ? rlen : (4 + rlen);
}

EULNO_EXPORT int32_t eulno_g5_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n) {
    if (!src || src_len < 4 || expected_n < 0 || expected_n > EULNO_MAX_CHUNK) return -1;
    if ((int32_t)eulno_rd_le32(src) != expected_n) return -1;
    if (expected_n == 0) return (src_len == 4) ? 0 : -1;
    if (!dst || src_len < 8) return -1;
    int32_t nib_len = expected_n * 2;
    uint32_t tok_n = eulno_rd_le32(src + 4);
    uint8_t *tok = (uint8_t *)malloc((size_t)nib_len), *mtf = (uint8_t *)malloc((size_t)nib_len);
    if (!tok || !mtf) { free(tok); free(mtf); return -3; }
    if (tok_n > (uint32_t)nib_len || eulno_rans256_dec(src + 4, src_len - 4, tok, (int32_t)tok_n) != 0 ||
        g5_unpack_runs(tok, (int32_t)tok_n, mtf, nib_len) != 0) {
        free(tok); free(mtf); return -2;
    }
    free(tok);
    uint8_t alpha[16];
    for (int k = 0; k < 16; k++) alpha[k] = (uint8_t)k;
    for (int32_t i = 0; i < nib_len; i++) {
        uint8_t pos = mtf[i];
        if (pos >= 16u) { free(mtf); return -2; }
        uint8_t sym = alpha[pos]; mtf[i] = sym;
        for (int s = (int)pos; s > 0; s--) alpha[s] = alpha[s - 1];
        alpha[0] = sym;
    }
    int rc = g5_predict_inv(mtf, nib_len, dst, expected_n);
    free(mtf);
    return rc;
}
