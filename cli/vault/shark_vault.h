/* ==============================================================================
 * FILE:         cli/vault/shark_vault.h
 * AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
 * LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
 * CODENAME:     EULNO
 * PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
 * MODULE:       Standalone Audit-Grade C99 Cryptographic Vault DLL Interface
 * VERSION:      v0.1.0
 * DATE:         2026-12-19 21:49
 *
 * DESCRIPTION:  Unified, dependency-free C99 DLL interface combining FIPS 180-4
 *               SHA-512, RFC 2104 HMAC-SHA512, RFC 9106 Argon2id (64B-aligned),
 *               RFC 7539 / libsodium-compatible XChaCha20-Poly1305 secretstream,
 *               BSI ORP.4.A8 password policy, and 4-KB VirtualLock key arena.
 * ============================================================================== */

#ifndef SHARK_VAULT_H
#define SHARK_VAULT_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _WIN32
  #ifdef SHARK_VAULT_EXPORTS
    #define SHARK_VAULT_API __declspec(dllexport)
  #else
    #define SHARK_VAULT_API __declspec(dllimport)
  #endif
#else
  #define SHARK_VAULT_API __attribute__((visibility("default")))
#endif

#define SHARK_SHA512_LEN           64U
#define SHARK_VAULT_KEY_LEN        32U
#define SHARK_VAULT_SALT_LEN       16U
#define SHARK_VAULT_STREAM_HDR_LEN 24U
#define SHARK_VAULT_ABYTES         17U /* 1B tag + 16B Poly1305 MAC */

#define SHARK_TAG_MESSAGE          0x00U
#define SHARK_TAG_PUSH             0x01U
#define SHARK_TAG_REKEY            0x02U
#define SHARK_TAG_FINAL            0x03U

/* Interactive Argon2id parameters matching ELP8 RFC specification (§ 10) */
#define SHARK_ARGON2ID_OPSLIMIT    2U
#define SHARK_ARGON2ID_MEMLIMIT_KB 65536U /* 64 MiB */

typedef struct {
    uint64_t state[8];
    uint64_t total_lo;
    uint64_t total_hi;
    uint8_t  buffer[128];
    size_t   buf_len;
} SharkVaultSha512Ctx;

typedef struct {
    uint8_t  key[32];
    uint8_t  nonce[12];
    uint8_t  _pad[8];
} SharkVaultStreamState;

/* --- 1. Constant-Time Guards & Page-Locked 4-KB Key Arena (§ 9) --- */
SHARK_VAULT_API bool     shark_vault_ct_memcmp(const void *a, const void *b, size_t len);
SHARK_VAULT_API void     shark_vault_secure_zero(void *ptr, size_t len);
SHARK_VAULT_API uint8_t *shark_vault_alloc_locked_page(void);
SHARK_VAULT_API void     shark_vault_free_locked_page(uint8_t *page_4k);
SHARK_VAULT_API bool     shark_vault_random_bytes(void *buf, size_t len);

/* --- 2. FIPS 180-4 SHA-512 & RFC 2104 HMAC-SHA512 --- */
SHARK_VAULT_API void shark_vault_sha512_init(SharkVaultSha512Ctx *ctx);
SHARK_VAULT_API void shark_vault_sha512_update(SharkVaultSha512Ctx *ctx, const void *data, size_t len);
SHARK_VAULT_API void shark_vault_sha512_final(SharkVaultSha512Ctx *ctx, uint8_t out[64]);
SHARK_VAULT_API void shark_vault_sha512_oneshot(const void *data, size_t len, uint8_t out[64]);
SHARK_VAULT_API void shark_vault_hmac_sha512(const void *key, size_t key_len, const void *data, size_t data_len, uint8_t out[64]);

/* --- 3. BSI ORP.4.A8 Password Policy & RFC 9106 Argon2id --- */
SHARK_VAULT_API int32_t shark_vault_validate_password(const char *pw, bool enforce_bsi);
SHARK_VAULT_API int32_t shark_vault_argon2id_derive(
    const char *pw, size_t pw_len, const uint8_t salt[16],
    uint32_t t_cost, uint32_t m_cost_kib, uint8_t out_key[32]);

/* --- 4. XChaCha20-Poly1305 SecretStream AEAD (ELP8 RFC Compatible) --- */
SHARK_VAULT_API int32_t shark_vault_stream_init_push(SharkVaultStreamState *st, uint8_t out_hdr[24], const uint8_t key[32]);
SHARK_VAULT_API int32_t shark_vault_stream_push(
    SharkVaultStreamState *st, uint8_t *out_ct, size_t *out_ct_len,
    const uint8_t *msg, size_t msg_len, const uint8_t *aad, size_t aad_len, uint8_t tag);
SHARK_VAULT_API int32_t shark_vault_stream_init_pull(SharkVaultStreamState *st, const uint8_t in_hdr[24], const uint8_t key[32]);
SHARK_VAULT_API int32_t shark_vault_stream_pull(
    SharkVaultStreamState *st, uint8_t *out_msg, size_t *out_msg_len, uint8_t *out_tag,
    const uint8_t *ct, size_t ct_len, const uint8_t *aad, size_t aad_len);

/* --- 5. Full Cryptographic Self-Audit (NIST FIPS 180-4 + RFC 9106 + RFC 7539) --- */
SHARK_VAULT_API int32_t shark_vault_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* SHARK_VAULT_H */
