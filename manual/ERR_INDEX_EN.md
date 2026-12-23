# enshark (.elp8) v2.1.0-beta — Canonical Error Code Registry (`ERR_INDEX_EN.md`)

- **Project:** `enshark (.elp8)` — Pure-Integer 3D-Tetrahedron Pyramid Compression & Vault
- **Author:** Robin Heilos (McCalm) `<mccalm@outlook.de>`
- **C99 Header:** `dll/shark_worker_internal.h` (`enum SHARK_ERR_*`)
- **Convention:** Return value `0` (`SHARK_OK`) denotes exact lossless execution; any negative return value `rc < 0` uniquely identifies the failing subsystem and root cause without domain collisions.

---

## Overview of 100-Range Error Code Domains

| Code Range | Module / Layer | Example Identifiers (`SHARK_ERR_*`) |
| :---: | :--- | :--- |
| `0` | All Modules | `SHARK_OK = 0` (Success / exact bit-identical reconstruction) |
| `-10 .. -99` | General Parameters, Memory & MDL | `SHARK_ERR_NULL_OR_BOUNDS = -10`, `SHARK_ERR_OOM = -11`, `SHARK_ERR_DST_CAP = -12`, `SHARK_ERR_MDL_BYPASS = -13` |
| `-100 .. -199` | `COL_01` (`dll/shark_col_01.c` — Context-rANS) | `SHARK_ERR_COL01_HDR = -101`, `SHARK_ERR_COL01_STREAM_TRUNC = -102`, `SHARK_ERR_COL01_RANS_END = -103` |
| `-200 .. -299` | `COL_02` (`dll/shark_col_02.c` — Pyramid-LZ) | `SHARK_ERR_COL02_MAGIC = -201`, `SHARK_ERR_COL02_DICT_MISMATCH = -202`, `SHARK_ERR_COL02_MATCH_OOB = -203`, `SHARK_ERR_COL02_EOF = -204`, `SHARK_ERR_COL02_MODE = -205` |
| `-300 .. -399` | `COL_03` (`dll/shark_col_03.c` — Word-Sonar) | `SHARK_ERR_COL03_MAGIC = -301`, `SHARK_ERR_COL03_VOCAB_EMPTY = -302`, `SHARK_ERR_COL03_VOCAB_CORRUPT = -303`, `SHARK_ERR_COL03_RANS_INV = -304`, `SHARK_ERR_COL03_TOK_OOB = -305`, `SHARK_ERR_COL03_LEN_MISMATCH = -306` |
| `-400 .. -499` | `COL_04` (`dll/shark_col_04.c` — 32K BWT) | `SHARK_ERR_COL04_HDR = -401`, `SHARK_ERR_COL04_CTX2_INV = -402`, `SHARK_ERR_COL04_BWT_INV = -403` |
| `-500 .. -599` | `COL_05` (`dll/shark_col_05.c` — Vortex Wave) | `SHARK_ERR_COL05_SUBHDR = -501`, `SHARK_ERR_COL05_STRIDE_FLAGS = -502`, `SHARK_ERR_COL05_RANS_DEC = -503`, `SHARK_ERR_COL05_ORDER1_ACC = -504` |
| `-600 .. -699` | `COL_06` (`dll/shark_col_06.c` — LDR22 Max) | `SHARK_ERR_COL06_HDR = -601`, `SHARK_ERR_COL06_BIT_TRUNC = -602`, `SHARK_ERR_COL06_RANK_OOB = -603`, `SHARK_ERR_COL06_RANS_END = -604` |
| `-700 .. -999` | Other DLLs (`shark_math`, `shark_vault`, `shark_deduplicate`, `shark_preinflate`) | `SHARK_ERR_MATH_*` (`-700..-799`), `SHARK_ERR_VAULT_*` (`-800..-899`), `SHARK_ERR_DEDUP_PREINF_*` (`-900..-999`) |

---

## 0. Success & General Parameter / Memory / MDL Domain (`0`, `-10` .. `-99`)

| Code | Canonical Enum (`C99` / `Python`) | Module | Diagnostic Meaning & Trigger Condition |
| :---: | :--- | :--- | :--- |
| `0` | `SHARK_OK` | All | Operation succeeded; exact bijection $\Phi^{-1}(\Phi(X)) = X$ verified |
| `-10` | `SHARK_ERR_NULL_OR_BOUNDS` | All | `NULL` pointer, negative size, or `n > COL01_MAX_SAFE_N` / `SHARK_MAX_CHUNK` |
| `-11` | `SHARK_ERR_OOM` | All | Heap arena or lookup-table allocation returned `NULL` |
| `-12` | `SHARK_ERR_DST_CAP` | All | Destination output buffer capacity `dst_cap` too small |
| `-13` | `SHARK_ERR_MDL_BYPASS` | All | Shannon MDL bypass: compressed payload $\ge$ original length (`COL_00`) |
| `-14` | `SHARK_ERR_INVALID_SCALE` | `COL_01`, `COL_03` | Unsupported `table_scale` (must be in `{1, 2, 4, 16, 32, 64}`) |

---

## 1. `COL_01` — Context-Adaptive rANS-256 Bit-Mixer (`-100` .. `-199`, `dll/shark_col_01.c`)

| Code | Canonical Enum | Function | Diagnostic Meaning & Trigger Condition |
| :---: | :--- | :--- | :--- |
| `-101` | `SHARK_ERR_COL01_HDR` | `col_01_..._inv` | Invalid active symbol count (`n_act`), pair count (`n_pairs`), or truncated header |
| `-102` | `SHARK_ERR_COL01_STREAM_TRUNC` | `col_01_..._inv` | Backward 16-bit rANS renormalization underflow (`pos < hdr_len + 2`) |
| `-103` | `SHARK_ERR_COL01_RANS_END` | `col_01_..._inv` | Final rANS state `!= COL01_RANS_L` (`65536`) or unread trailing bytes |

---

## 2. `COL_02` — Multi-Scale Pyramid-LZ & 64-MiB Solid Dictionary (`-200` .. `-299`, `dll/shark_col_02.c`)

| Code | Canonical Enum | Function | Diagnostic Meaning & Trigger Condition |
| :---: | :--- | :--- | :--- |
| `-201` | `SHARK_ERR_COL02_MAGIC` | `col_02_..._inv` | Missing `"EZF2"` magic header or `orig_len != expected_n` |
| `-202` | `SHARK_ERR_COL02_DICT_MISMATCH` | `col_02_..._inv` | Cross-chunk solid dictionary length mismatch (`dict_len != d_len` in mode `21`) |
| `-203` | `SHARK_ERR_COL02_MATCH_OOB` | `col_02_..._inv` | Match length, repeat-offset, VIP slot, or back-distance exceeds decoded bounds |
| `-204` | `SHARK_ERR_COL02_EOF` | `col_02_..._inv` | Range decoder read past end of compressed stream (`eof_reads > 24`) |
| `-205` | `SHARK_ERR_COL02_MODE` | `col_02_..._inv` | Unsupported `EZF2` sub-mode byte (expected `0`, `20`, `21`, or `255`) |
| `-206` | `SHARK_ERR_COL02_LEN_OVERFLOW` | `col02_brc_decode_len` | Decoded match length exceeds `COL02_MAX_MATCH` (`16,777,216`) |
| `-207` | `SHARK_ERR_COL02_ARENA_FAIL` | `col02_acquire_slot` | Bounded 16-slot arena pool failed to allocate bitmodel or hash tables |

---

## 3. `COL_03` — Word/XML-Tag Vault & 2D-Digit-Sonar (`-300` .. `-399`, `dll/shark_col_03.c`)

| Code | Canonical Enum | Function | Diagnostic Meaning & Trigger Condition |
| :---: | :--- | :--- | :--- |
| `-301` | `SHARK_ERR_COL03_MAGIC` | `col_03_..._inv` | Missing `"EWS3"` magic header, length mismatch, or framing overflow |
| `-302` | `SHARK_ERR_COL03_VOCAB_EMPTY` | `col_03_..._fwd` | No recurring words/tags met minimum MDL gain threshold |
| `-303` | `SHARK_ERR_COL03_VOCAB_CORRUPT` | `col03_unpack_vocab` | Malformed front-coded vocabulary table (`vlen > 16384` or prefix overrun) |
| `-304` | `SHARK_ERR_COL03_RANS_INV` | `col_03_..._inv` | Inner `COL_01` rANS token-stream decompression failed |
| `-305` | `SHARK_ERR_COL03_TOK_OOB` | `col_03_..._inv` | Token stream truncated, invalid 15-bit code `r >= vlen`, or output overrun |
| `-306` | `SHARK_ERR_COL03_LEN_MISMATCH` | `col_03_..._inv` | Final decoded byte count `dpos != orig_n` |

---

## 4. `COL_04` — 32-KiB Prefix-Doubling BWT + MTF + 2-State rANS (`-400` .. `-499`, `dll/shark_col_04.c`)

| Code | Canonical Enum | Function | Diagnostic Meaning & Trigger Condition |
| :---: | :--- | :--- | :--- |
| `-401` | `SHARK_ERR_COL04_HDR` | `shark_worker_col_04_..._inv` | Tile header bounds invalid (`sub_n > 32768`, `i0 >= sub_n`, or length mismatch) |
| `-402` | `SHARK_ERR_COL04_CTX2_INV` | `col04_ctx2_dec` | 2-state Markov rANS stream underflow or invalid final renormalization state |
| `-403` | `SHARK_ERR_COL04_BWT_INV` | `col04_bwt_mtf_inv` | Invalid primary BWT index `i0` during Last-to-First (LF) inversion |
| `-404` | `SHARK_ERR_COL04_TABLE_CORRUPT` | `col04_unpack_table` | Bitmask frequency table corrupted or normalized sum `!= 4096` |

---

## 5. `COL_05` — Stitched-Stride, IEEE-754 ROL1 & Wave Cascade (`-500` .. `-599`, `dll/shark_col_05.c`)

| Code | Canonical Enum | Function | Diagnostic Meaning & Trigger Condition |
| :---: | :--- | :--- | :--- |
| `-501` | `SHARK_ERR_COL05_SUBHDR` | `shark_worker_col_05_..._inv` | Subblock count, mode byte (`0`/`1`), or lane payload length invalid |
| `-502` | `SHARK_ERR_COL05_STRIDE_FLAGS` | `shark_worker_col_05_..._inv` | Invalid stride (`not in 1..4`), reserved flag bits (`0xE0`), or tail length |
| `-503` | `SHARK_ERR_COL05_RANS_DEC` | `shark_worker_col_05_..._inv` | Static `shark_rans256_dec` lane decompression failed |
| `-504` | `SHARK_ERR_COL05_ORDER1_ACC` | `col05_order1_bwd` | Order-1 cumulative sum check-byte mismatch (`buf[n - 1] != final_acc`) |
| `-505` | `SHARK_ERR_COL05_TRAIL_MISMATCH` | `shark_worker_col_05_..._inv` | Unread trailing subblock bytes or `dst_pos != expected_n` |

---

## 6. `COL_06` — 22-Expert Log-Depth-Rank & 4x APM Mixer (`-600` .. `-699`, `dll/shark_col_06.c`)

| Code | Canonical Enum | Function | Diagnostic Meaning & Trigger Condition |
| :---: | :--- | :--- | :--- |
| `-601` | `SHARK_ERR_COL06_HDR` | `shark_worker_col_06_..._inv` | Invalid active alphabet (`n_act`), pair table (`n_pairs`), or truncated header |
| `-602` | `SHARK_ERR_COL06_BIT_TRUNC` | `shark_worker_col_06_..._inv` | Backward rANS renormalization underflow while decoding Log-Depth Rank bits |
| `-603` | `SHARK_ERR_COL06_RANK_OOB` | `shark_worker_col_06_..._inv` | Reconstructed Log-Depth Rank `rec_r >= n_act` |
| `-604` | `SHARK_ERR_COL06_RANS_END` | `shark_worker_col_06_..._inv` | Final rANS state `!= COL01_RANS_L` (`65536`) or unread stream bytes |

---

## 7. Reserved Native Library Domains (`-700` .. `-999`)

| Code Range | Domain | Native Library | Status |
| :---: | :--- | :--- | :--- |
| `-700` .. `-799` | Bijective Operators (`OP_00..OP_22`) & Physics Sensors | `dll/shark_math.c` (`shark_math.dll`) | Reserved for `OP_*` audit sync |
| `-800` .. `-899` | Argon2id KDF & XChaCha20-Poly1305 AEAD Vault | `dll/shark_vault.c` (`shark_vault.dll`) | Reserved for `VAULT_*` audit sync |
| `-900` .. `-999` | Gear-Hash CDC Deduplicator & Pre-Inflate | `dll/shark_deduplicate.c`, `dll/shark_preinflate.c` | Reserved for `DEDUP`/`PREINF` sync |

---

## REF_06 — Fundamental Entropy Collectors & Dictionary Workers (`dll/shark_worker.c`)

| ID | Canonical Constant (`UPPER_SNAKE_CASE`) | C99 Implementation (`dll/shark_worker.c`) | Mathematical Principle |
| :--- | :--- | :--- | :--- |
| `COL_00` | `COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01` | *(Zero-byte raw bypass in `shark_ai_brain.py`)* | Shannon MDL bypass when compressed size $\ge$ original size |
| `COL_01` | `COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01` | `shark_worker_col_01_rans_ctx_fwd` / `_inv` | 17-expert context-adaptive rANS-256 bit-mixer (`Scale 16/64`, up to `256-KiB` LZP) |
| `COL_02` | `COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01` | `shark_worker_col_02_binary_pyrlz_fwd` / `_inv` | Multi-scale Pyramid-LZ sliding dictionary collector (`128 MiB` wave window) |
| `COL_03` | `COL_03_WORD_SONAR_1D_RW22_REF_06_03_01` | `shark_worker_col_03_word_sonar_fwd` / `_inv` | Self-learning 16K word/XML-tag vault, implicit space, 64D `FWHT` & 2D digit sonar |
| `COL_04` | `COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01` | `shark_worker_col_04_bwt_ctx_fwd` / `_inv` | 32-KiB prefix-doubling BWT + MTF + 2-state Markov context-rANS |
| `COL_05` | `COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01` | `shark_worker_col_05_vortex_wave_fwd` / `_inv` | Auto-stride (`1..4`) lane split, IEEE-754 `ROL1`, helix involution & `1/4/16`-wave cascade |
| `COL_06` | `COL_06_LDR22_MAX_1D_RW22_REF_06_06_01` | `shark_worker_col_06_ldr22_max_fwd` / `_inv` | 22-expert neural context mixer, 4-stage logit APM & `Log-Depth Rank` (`--mode max`) |

---

## REF_06 — Fundamental Entropy Collectors & Dictionary Workers (`dll/shark_worker.c` → `dll/shark_col_01.c` .. `dll/shark_col_06.c`)

| ID | Canonical Constant (`UPPER_SNAKE_CASE`) | C99 Entry Point & Source Module | Mathematical Principle |
| :--- | :--- | :--- | :--- |
| `COL_00` | `COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01` | *(Zero-byte raw bypass in `commands/shark_ai_brain.py`)* | Shannon MDL bypass when compressed size $\ge$ original size (`SHARK_ERR_MDL_BYPASS = -13`) |
| `COL_01` | `COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01` | `shark_worker_col_01_rans_ctx_fwd` / `_inv` (`dll/shark_col_01.c`) | 17-expert context-adaptive rANS-256 bit-mixer (`Scale 16/64`, up to `256-KiB` LZP) |
| `COL_02` | `COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01` | `shark_worker_col_02_binary_pyrlz_fwd` / `_inv` (`dll/shark_col_02.c`) | Multi-scale Pyramid-LZ sliding dictionary collector (`64-MiB` solid window) |
| `COL_03` | `COL_03_WORD_SONAR_1D_RW22_REF_06_03_01` | `shark_worker_col_03_word_sonar_fwd` / `_inv` (`dll/shark_col_03.c`) | Self-learning 16K word/XML-tag vault, implicit space, 64D `FWHT` & 2D digit sonar |
| `COL_04` | `COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01` | `shark_worker_col_04_bwt_ctx_fwd` / `_inv` (`dll/shark_col_04.c`) | 32-KiB prefix-doubling BWT + MTF + 2-state Markov context-rANS |
| `COL_05` | `COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01` | `shark_worker_col_05_vortex_wave_fwd` / `_inv` (`dll/shark_col_05.c`) | Auto-stride (`1..4`) lane split, IEEE-754 `ROL1`, helix involution & `1/4/16`-wave cascade |
| `COL_06` | `COL_06_LDR22_MAX_1D_RW22_REF_06_06_01` | `shark_worker_col_06_ldr22_max_fwd` / `_inv` (`dll/shark_col_06.c`) | 22-expert neural context mixer, 4-stage logit APM & `Log-Depth Rank` (`--mode max`) |
