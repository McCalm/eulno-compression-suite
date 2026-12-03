/* ==============================================================================
 * FILE:         dll/eulno_shark_tetra3d.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * MODULE:       Gear 3 (G3_TETRA3D) - 3D-Tetrahedron Causal Gradient & Macro-Run Codec
 * PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
 * VERSION:      v1.0.1
 * ============================================================================== */

#include "eulno_rans.h"

static void g3_vol_fwd(const uint8_t *src, int32_t n, uint8_t *res_out, int32_t nib_len) {
    int32_t z_dim = (nib_len + 1023) / 1024;
    uint8_t *vol = (uint8_t *)calloc((size_t)z_dim * 1024u, 1u);
    if (!vol) return;
    for (int32_t i = 0; i < n; i++) {
        vol[i * 2 + 0] = (uint8_t)(src[i] >> 4);
        vol[i * 2 + 1] = (uint8_t)(src[i] & 0x0Fu);
    }
    for (int32_t z = 0; z < z_dim; z++) {
        const uint8_t *pz0 = (z > 0) ? (vol + (z - 1) * 1024) : NULL;
        const uint8_t *pz1 = vol + z * 1024;
        for (int y = 0; y < 32; y++) {
            for (int x = 0; x < 32; x++) {
                int32_t idx = z * 1024 + y * 32 + x;
                if (idx >= nib_len) { free(vol); return; }
                int vx  = (x > 0) ? (int)pz1[y * 32 + (x - 1)] : 0;
                int vy  = (y > 0) ? (int)pz1[(y - 1) * 32 + x] : 0;
                int vz  = (z > 0) ? (int)pz0[y * 32 + x]       : 0;
                int vxy = (x > 0 && y > 0) ? (int)pz1[(y - 1) * 32 + (x - 1)] : 0;
                int vxz = (x > 0 && z > 0) ? (int)pz0[y * 32 + (x - 1)]       : 0;
                int vyz = (y > 0 && z > 0) ? (int)pz0[(y - 1) * 32 + x]       : 0;
                int gx = ((vy > vxy) ? (vy - vxy) : (vxy - vy)) + ((vz > vxz) ? (vz - vxz) : (vxz - vz));
                int gy = ((vx > vxy) ? (vx - vxy) : (vxy - vx)) + ((vz > vyz) ? (vz - vyz) : (vyz - vy));
                int gz = ((vx > vxz) ? (vx - vxz) : (vxz - vx)) + ((vy > vyz) ? (vy - vyz) : (vyz - vy));
                int pred = (gz <= gx && gz <= gy) ? vz : ((gy <= gx) ? vy : vx);
                res_out[idx] = (uint8_t)(pz1[y * 32 + x] ^ (uint8_t)pred);
            }
        }
    }
    free(vol);
}

static int g3_vol_inv(const uint8_t *res_in, int32_t nib_len, uint8_t *dst, int32_t expected_n) {
    int32_t z_dim = (nib_len + 1023) / 1024;
    uint8_t *vol = (uint8_t *)calloc((size_t)z_dim * 1024u, 1u);
    if (!vol) return -3;
    for (int32_t z = 0; z < z_dim; z++) {
        const uint8_t *pz0 = (z > 0) ? (vol + (z - 1) * 1024) : NULL;
        volatile uint8_t *pz1 = vol + z * 1024;
        for (int y = 0; y < 32; y++) {
            for (int x = 0; x < 32; x++) {
                int32_t idx = z * 1024 + y * 32 + x;
                uint8_t rv = (idx < nib_len) ? res_in[idx] : 0u;
                int vx  = (x > 0) ? (int)pz1[y * 32 + (x - 1)] : 0;
                int vy  = (y > 0) ? (int)pz1[(y - 1) * 32 + x] : 0;
                int vz  = (z > 0) ? (int)pz0[y * 32 + x]       : 0;
                int vxy = (x > 0 && y > 0) ? (int)pz1[(y - 1) * 32 + (x - 1)] : 0;
                int vxz = (x > 0 && z > 0) ? (int)pz0[y * 32 + (x - 1)]       : 0;
                int vyz = (y > 0 && z > 0) ? (int)pz0[(y - 1) * 32 + x]       : 0;
                int gx = ((vy > vxy) ? (vy - vxy) : (vxy - vy)) + ((vz > vxz) ? (vz - vxz) : (vxz - vz));
                int gy = ((vx > vxy) ? (vx - vxy) : (vxy - vx)) + ((vz > vyz) ? (vz - vyz) : (vyz - vy));
                int gz = ((vx > vxz) ? (vx - vxz) : (vxz - vx)) + ((vy > vyz) ? (vy - vyz) : (vyz - vy));
                int pred = (gz <= gx && gz <= gy) ? vz : ((gy <= gx) ? vy : vx);
                pz1[y * 32 + x] = (uint8_t)(rv ^ (uint8_t)pred);
            }
        }
    }
    for (int32_t i = 0; i < expected_n; i++) dst[i] = (uint8_t)((vol[i * 2 + 0] << 4) | vol[i * 2 + 1]);
    free(vol);
    return 0;
}

static int32_t g3_runs_enc(const uint8_t *s, int32_t n, uint8_t *t) {
    int32_t i = 0, o = 0;
    while (i < n) {
        if (s[i] == 0u) {
            int32_t r = 1;
            while (i + r < n && s[i + r] == 0u && r < 32768) r++;
            if (r == 32768)     { t[o++] = 19u; i += 32768; }
            else if (r >= 4096) { t[o++] = 18u; i += 4096; }
            else if (r >= 512)  { t[o++] = 17u; i += 512; }
            else if (r >= 32)   { t[o++] = 16u; i += 32; }
            else { memset(t + o, 0, (size_t)r); o += r; i += r; }
        } else t[o++] = s[i++];
    }
    return o;
}

static int g3_runs_dec(const uint8_t *t, int32_t tl, uint8_t *s, int32_t en) {
    int32_t o = 0;
    for (int32_t i = 0; i < tl; i++) {
        uint8_t v = t[i];
        int32_t a = (v == 16u) ? 32 : ((v == 17u) ? 512 : ((v == 18u) ? 4096 : ((v == 19u) ? 32768 : 0)));
        if (v < 16u) { if (o + 1 > en) return -2; s[o++] = v; }
        else if (a > 0) { if (o + a > en) return -2; memset(s + o, 0, (size_t)a); o += a; }
        else return -2;
    }
    return (o == en) ? 0 : -2;
}

EULNO_EXPORT int32_t eulno_g3_encode(const uint8_t *src, int32_t n, uint8_t *dst, int32_t dst_cap) {
    if (!dst || n < 0 || n > EULNO_MAX_CHUNK || dst_cap < 4) return -1;
    if (n == 0) { eulno_wr_le32(dst, 0u); return 4; }
    if (!src) return -1;
    int32_t nl = n * 2;
    uint8_t *res = (uint8_t *)malloc((size_t)nl), *tok = (uint8_t *)malloc((size_t)nl);
    if (!res || !tok) { free(res); free(tok); return -3; }
    g3_vol_fwd(src, n, res, nl);
    int32_t tl = g3_runs_enc(res, nl, tok);
    free(res);
    eulno_wr_le32(dst, (uint32_t)n);
    int32_t rl = eulno_rans256_enc(tok, tl, dst + 4, dst_cap - 4);
    free(tok);
    return (rl < 0) ? rl : (4 + rl);
}

EULNO_EXPORT int32_t eulno_g3_decode(const uint8_t *src, int32_t src_len, uint8_t *dst, int32_t expected_n) {
    if (!src || src_len < 4 || expected_n < 0 || expected_n > EULNO_MAX_CHUNK) return -1;
    if ((int32_t)eulno_rd_le32(src) != expected_n) return -1;
    if (expected_n == 0) return (src_len == 4) ? 0 : -1;
    if (!dst || src_len < 8) return -1;
    int32_t nl = expected_n * 2;
    uint32_t tn = eulno_rd_le32(src + 4);
    uint8_t *tok = (uint8_t *)malloc((size_t)nl), *res = (uint8_t *)malloc((size_t)nl);
    if (!tok || !res) { free(tok); free(res); return -3; }
    if (tn > (uint32_t)nl || eulno_rans256_dec(src + 4, src_len - 4, tok, (int32_t)tn) != 0 ||
        g3_runs_dec(tok, (int32_t)tn, res, nl) != 0) { free(tok); free(res); return -2; }
    free(tok);
    int rc = g3_vol_inv(res, nl, dst, expected_n);
    free(res);
    return rc;
}
