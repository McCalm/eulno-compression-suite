/* ==============================================================================
 * FILE:         cli/vault/shark_vault_sha512.c
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * CODENAME:     ENSHARK
 * PROJECT:      enshark (.esk) — Deterministic Integer & Neural Compression Engine
 * MODULE:       FIPS 180-4 SHA-512, RFC 2104 HMAC-SHA512 & Locked Key Arena
 * VERSION:      v0.2.0
 * DATE:         2026-12-31
 *
 * DESCRIPTION:  Self-contained C99 SHA-512 & HMAC-SHA512 implementation with
 *               branchless constant-time comparison, SecureZeroMemory, strict
 *               VirtualLock/mlock verification, and 32-bit length guard (§ 9).
 * ============================================================================== */

#define SHARK_VAULT_EXPORTS
#include "shark_vault.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>
#if defined(__linux__)
#include <sys/random.h>
#endif
#endif
#include <string.h>


static const uint64_t K512[80] = {
    0x428a2f98d728ae22ULL, 0x7137449123ef65cdULL, 0xb5c0fbcfec4d3b2fULL, 0xe9b5dba58189dbbcULL,
    0x3956c25bf348b538ULL, 0x59f111f1b605d019ULL, 0x923f82a4af194f9bULL, 0xab1c5ed5da6d8118ULL,
    0xd807aa98a3030242ULL, 0x12835b0145706fbeULL, 0x243185be4ee4b28cULL, 0x550c7dc3d5ffb4e2ULL,
    0x72be5d74f27b896fULL, 0x80deb1fe3b1696b1ULL, 0x9bdc06a725c71235ULL, 0xc19bf174cf692694ULL,
    0xe49b69c19ef14ad2ULL, 0xefbe4786384f25e3ULL, 0x0fc19dc68b8cd5b5ULL, 0x240ca1cc77ac9c65ULL,
    0x2de92c6f592b0275ULL, 0x4a7484aa6ea6e483ULL, 0x5cb0a9dcbd41fbd4ULL, 0x76f988da831153b5ULL,
    0x983e5152ee66dfabULL, 0xa831c66d2db43210ULL, 0xb00327c898fb213fULL, 0xbf597fc7beef0ee4ULL,
    0xc6e00bf33da88fc2ULL, 0xd5a79147930aa725ULL, 0x06ca6351e003826fULL, 0x142929670a0e6e70ULL,
    0x27b70a8546d22ffcULL, 0x2e1b21385c26c926ULL, 0x4d2c6dfc5ac42aedULL, 0x53380d139d95b3dfULL,
    0x650a73548baf63deULL, 0x766a0abb3c77b2a8ULL, 0x81c2c92e47edaee6ULL, 0x92722c851482353bULL,
    0xa2bfe8a14cf10364ULL, 0xa81a664bbc423001ULL, 0xc24b8b70d0f89791ULL, 0xc76c51a30654be30ULL,
    0xd192e819d6ef5218ULL, 0xd69906245565a910ULL, 0xf40e35855771202aULL, 0x106aa07032bbd1b8ULL,
    0x19a4c116b8d2d0c8ULL, 0x1e376c085141ab53ULL, 0x2748774cdf8eeb99ULL, 0x34b0bcb5e19b48a8ULL,
    0x391c0cb3c5c95a63ULL, 0x4ed8aa4ae3418acbULL, 0x5b9cca4f7763e373ULL, 0x682e6ff3d6b2b8a3ULL,
    0x748f82ee5defb2fcULL, 0x78a5636f43172f60ULL, 0x84c87814a1f0ab72ULL, 0x8cc702081a6439ecULL,
    0x90befffa23631e28ULL, 0xa4506cebde82bde9ULL, 0xbef9a3f7b2c67915ULL, 0xc67178f2e372532bULL,
    0xca273eceea26619cULL, 0xd186b8c721c0c207ULL, 0xeada7dd6cde0eb1eULL, 0xf57d4f7fee6ed178ULL,
    0x06f067aa72176fbaULL, 0x0a637dc5a2c898a6ULL, 0x113f9804bef90daeULL, 0x1b710b35131c471bULL,
    0x28db77f523047d84ULL, 0x32caab7b40c72493ULL, 0x3c9ebe0a15c9bebcULL, 0x431d67c49c100d4cULL,
    0x4cc5d4becb3e42b6ULL, 0x597f299cfc657e2aULL, 0x5fcb6fab3ad6faecULL, 0x6c44198c4a475817ULL
};

#define ROR64(x, n) (((x) >> (n)) | ((x) << (64U - (n))))
#define CH64(x, y, z)  (((x) & (y)) ^ (~(x) & (z)))
#define MAJ64(x, y, z) (((x) & (y)) ^ ((x) & (z)) ^ ((y) & (z)))
#define BSIG0(x) (ROR64((x), 28U) ^ ROR64((x), 34U) ^ ROR64((x), 39U))
#define BSIG1(x) (ROR64((x), 14U) ^ ROR64((x), 18U) ^ ROR64((x), 41U))
#define SSIG0(x) (ROR64((x),  1U) ^ ROR64((x),  8U) ^ ((x) >> 7U))
#define SSIG1(x) (ROR64((x), 19U) ^ ROR64((x), 61U) ^ ((x) >> 6U))

static uint64_t rd_be64(const uint8_t *p) {
    return ((uint64_t)p[0] << 56U) | ((uint64_t)p[1] << 48U)

         | ((uint64_t)p[2] << 40U) | ((uint64_t)p[3] << 32U)
         | ((uint64_t)p[4] << 24U) | ((uint64_t)p[5] << 16U)
         | ((uint64_t)p[6] <<  8U) |  (uint64_t)p[7];
}

static void wr_be64(uint8_t *p, uint64_t v) {
    p[0] = (uint8_t)(v >> 56U); p[1] = (uint8_t)(v >> 48U);
    p[2] = (uint8_t)(v >> 40U); p[3] = (uint8_t)(v >> 32U);
    p[4] = (uint8_t)(v >> 24U); p[5] = (uint8_t)(v >> 16U);
    p[6] = (uint8_t)(v >>  8U); p[7] = (uint8_t)(v);
}

static void sha512_compress(uint64_t state[8], const uint8_t block[128]) {
    uint64_t w[80];
    for (size_t i = 0; i < 16U; ++i) w[i] = rd_be64(block + i * 8U);
    for (size_t i = 16U; i < 80U; ++i) {
        w[i] = SSIG1(w[i - 2U]) + w[i - 7U] + SSIG0(w[i - 15U]) + w[i - 16U];
    }
    uint64_t a = state[0], b = state[1], c = state[2], d = state[3];
    uint64_t e = state[4], f = state[5], g = state[6], h = state[7];
    for (size_t i = 0; i < 80U; ++i) {
        uint64_t t1 = h + BSIG1(e) + CH64(e, f, g) + K512[i] + w[i];
        uint64_t t2 = BSIG0(a) + MAJ64(a, b, c);
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    state[0] += a; state[1] += b; state[2] += c; state[3] += d;
    state[4] += e; state[5] += f; state[6] += g; state[7] += h;
    shark_vault_secure_zero(w, sizeof(w));
}

SHARK_VAULT_API bool shark_vault_ct_memcmp(const void *a, const void *b, size_t len) {
    if (a == NULL || b == NULL) return false;
    const volatile uint8_t *pa = (const volatile uint8_t *)a;
    const volatile uint8_t *pb = (const volatile uint8_t *)b;
    uint32_t acc = 0U;
    for (size_t i = 0; i < len; ++i) {
        acc |= (uint32_t)(pa[i] ^ pb[i]);
    }
    return (bool)(((acc - 1U) >> 31U) & 1U);
}

SHARK_VAULT_API void shark_vault_secure_zero(void *ptr, size_t len) {
    if (ptr == NULL || len == 0U) return;
#ifdef _WIN32
    SecureZeroMemory(ptr, len);
#else
    volatile uint8_t *vp = (volatile uint8_t *)ptr;
    for (size_t i = 0; i < len; ++i) vp[i] = 0U;
#endif
}

SHARK_VAULT_API uint8_t *shark_vault_alloc_locked_page(void) {
#ifdef _WIN32
    uint8_t *p = (uint8_t *)VirtualAlloc(NULL, 4096U, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (p == NULL) return NULL;
    if (!VirtualLock(p, 4096U)) {
        (void)VirtualFree(p, 0U, MEM_RELEASE);
        return NULL;
    }
    shark_vault_secure_zero(p, 4096U);
    return p;
#else
    void *raw = NULL;
    if (posix_memalign(&raw, 4096U, 4096U) != 0 || raw == NULL) return NULL;
    uint8_t *p = (uint8_t *)raw;
    shark_vault_secure_zero(p, 4096U);
    if (mlock(p, 4096U) != 0) {
        free(p);
        return NULL;
    }
#if defined(MADV_DONTDUMP)
    (void)madvise(p, 4096U, MADV_DONTDUMP);
#endif
    return p;
#endif
}

SHARK_VAULT_API void shark_vault_free_locked_page(uint8_t *page_4k) {
    if (page_4k == NULL) return;
    shark_vault_secure_zero(page_4k, 4096U);
#ifdef _WIN32
    (void)VirtualUnlock(page_4k, 4096U);
    (void)VirtualFree(page_4k, 0U, MEM_RELEASE);
#else
    (void)munlock(page_4k, 4096U);
    free(page_4k);
#endif
}

SHARK_VAULT_API bool shark_vault_random_bytes(void *buf, size_t len) {
    if (buf == NULL || len == 0U || len > 0xFFFFFFFFULL) return false;
#ifdef _WIN32
    HMODULE hAdv = LoadLibraryExA("advapi32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (hAdv == NULL) return false;
    typedef BOOLEAN (WINAPI *fn_rtl_gen_rand_t)(PVOID, ULONG);
    union { FARPROC p; fn_rtl_gen_rand_t f; } u = { GetProcAddress(hAdv, "SystemFunction036") };
    bool ok = (u.f != NULL && u.f(buf, (ULONG)len) != FALSE);
    FreeLibrary(hAdv);
    return ok;
#else
    uint8_t *dst = (uint8_t *)buf;
    size_t off = 0U;
#if defined(__linux__)
    while (off < len) {
        ssize_t r = getrandom(dst + off, len - off, 0U);
        if (r > 0) { off += (size_t)r; continue; }
        break;
    }
    if (off == len) return true;
#endif
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) return false;
    while (off < len) {
        ssize_t r = read(fd, dst + off, len - off);
        if (r <= 0) { close(fd); return false; }
        off += (size_t)r;
    }
    close(fd);
    return true;
#endif
}

SHARK_VAULT_API void shark_vault_sha512_init(SharkVaultSha512Ctx *ctx) {
    if (ctx == NULL) return;
    ctx->state[0] = 0x6a09e667f3bcc908ULL; ctx->state[1] = 0xbb67ae8584caa73bULL;
    ctx->state[2] = 0x3c6ef372fe94f82bULL; ctx->state[3] = 0xa54ff53a5f1d36f1ULL;
    ctx->state[4] = 0x510e527fade682d1ULL; ctx->state[5] = 0x9b05688c2b3e6c1fULL;
    ctx->state[6] = 0x1f83d9abfb41bd6bULL; ctx->state[7] = 0x5be0cd19137e2179ULL;
    ctx->total_lo = 0ULL; ctx->total_hi = 0ULL; ctx->buf_len = 0U;
}

SHARK_VAULT_API void shark_vault_sha512_update(SharkVaultSha512Ctx *ctx, const void *data, size_t len) {
    if (ctx == NULL || data == NULL || len == 0U) return;
    const uint8_t *p = (const uint8_t *)data;
    uint64_t add_bits = (uint64_t)len << 3U;
    ctx->total_lo += add_bits;
    if (ctx->total_lo < add_bits) ctx->total_hi += 1ULL;
    ctx->total_hi += (uint64_t)len >> 61U;

    if (ctx->buf_len > 0U) {
        size_t fill = 128U - ctx->buf_len;
        if (len < fill) { memcpy(ctx->buffer + ctx->buf_len, p, len); ctx->buf_len += len; return; }
        memcpy(ctx->buffer + ctx->buf_len, p, fill);
        sha512_compress(ctx->state, ctx->buffer);
        p += fill; len -= fill; ctx->buf_len = 0U;
    }
    while (len >= 128U) { sha512_compress(ctx->state, p); p += 128U; len -= 128U; }
    if (len > 0U) { memcpy(ctx->buffer, p, len); ctx->buf_len = len; }
}

SHARK_VAULT_API void shark_vault_sha512_final(SharkVaultSha512Ctx *ctx, uint8_t out[64]) {
    if (ctx == NULL || out == NULL) return;
    uint8_t pad[128], len_be[16];
    memset(pad, 0, sizeof(pad));
    pad[0] = 0x80U;
    wr_be64(len_be + 0U, ctx->total_hi);
    wr_be64(len_be + 8U, ctx->total_lo);

    size_t pad_len = (ctx->buf_len < 112U) ? (112U - ctx->buf_len) : (240U - ctx->buf_len);
    uint64_t s_lo = ctx->total_lo, s_hi = ctx->total_hi;
    shark_vault_sha512_update(ctx, pad, pad_len);
    ctx->total_lo = s_lo; ctx->total_hi = s_hi;
    shark_vault_sha512_update(ctx, len_be, 16U);

    for (size_t i = 0; i < 8U; ++i) wr_be64(out + i * 8U, ctx->state[i]);
    shark_vault_secure_zero(ctx, sizeof(*ctx));
}

SHARK_VAULT_API void shark_vault_sha512_oneshot(const void *data, size_t len, uint8_t out[64]) {
    SharkVaultSha512Ctx ctx;
    shark_vault_sha512_init(&ctx);
    shark_vault_sha512_update(&ctx, data, len);
    shark_vault_sha512_final(&ctx, out);
}

SHARK_VAULT_API void shark_vault_hmac_sha512(const void *key, size_t key_len, const void *data, size_t data_len, uint8_t out[64]) {
    uint8_t k_block[128], ipad[128], opad[128], inner[64];
    memset(k_block, 0, sizeof(k_block));
    if (key != NULL && key_len > 128U) {
        shark_vault_sha512_oneshot(key, key_len, k_block);
    } else if (key != NULL && key_len > 0U) {
        memcpy(k_block, key, key_len);
    }
    for (size_t i = 0; i < 128U; ++i) {
        ipad[i] = (uint8_t)(k_block[i] ^ 0x36U);
        opad[i] = (uint8_t)(k_block[i] ^ 0x5CU);
    }
    SharkVaultSha512Ctx ctx;
    shark_vault_sha512_init(&ctx);
    shark_vault_sha512_update(&ctx, ipad, 128U);
    if (data != NULL && data_len > 0U) shark_vault_sha512_update(&ctx, data, data_len);
    shark_vault_sha512_final(&ctx, inner);

    shark_vault_sha512_init(&ctx);
    shark_vault_sha512_update(&ctx, opad, 128U);
    shark_vault_sha512_update(&ctx, inner, 64U);
    shark_vault_sha512_final(&ctx, out);

    shark_vault_secure_zero(k_block, sizeof(k_block));
    shark_vault_secure_zero(ipad, sizeof(ipad));
    shark_vault_secure_zero(opad, sizeof(opad));
    shark_vault_secure_zero(inner, sizeof(inner));
}
