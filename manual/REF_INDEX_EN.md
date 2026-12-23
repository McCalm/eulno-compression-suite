
# enshark (.elp8) v2.1.0-beta — Canonical Mathematical & Algorithmic REF Index

- **Project:** `enshark (.elp8)` — Pure-Integer 3D-Tetrahedron Pyramid Compression & Vault
- **Author:** Robin Heilos (McCalm) `<mccalm@outlook.de>`
- **Standard:** `§ 16` Unified Registry (`UPPER_SNAKE_CASE` = Constants/Enums | `lower_snake_case` = C99/Python Functions)
- **Invariant:** $\Phi^{-1}(\Phi(X)) = X \;\forall X \in \{0..255\}^L$ (`0 float`, `0 squares`, `0 cubes`)

---

## REF_01 — Fundamentals, Identity, GF(2) XOR & Residue Rings $\mathbb{Z}/256\mathbb{Z}$

| ID | Canonical Constant (`UPPER_SNAKE_CASE`) | C99 Implementation (`dll/shark_math.c`) | Mathematical Principle |
| :--- | :--- | :--- | :--- |
| `OP_00` | `OP_00_RAW_IDENT_0D_RW00_REF_01_01_01` | `op_00_raw_ident_0d_rw00_ref_01_01_01_fwd` / `_inv` | Identity pass-through $\Phi(X) = X$ (`0` overhead) |
| `OP_07` | `OP_07_BINARY_XOR_S4_1D_RW11_REF_01_02_01` | `op_07_binary_xor_s4_1d_rw11_ref_01_02_01_fwd` / `_inv` | Bijective $\text{GF}(2)$ XOR curvature over stride $4$ bytes |
| `OP_08` | `OP_08_BINARY_XOR_S8_1D_RW11_REF_01_02_02` | `op_08_binary_xor_s8_1d_rw11_ref_01_02_02_fwd` / `_inv` | Bijective $\text{GF}(2)$ XOR curvature over stride $8$ bytes |
| `OP_18` | `OP_18_TEXT_AFFINE_Z256_1D_RW11_REF_01_03_01` | `op_18_text_affine_z256_1d_rw11_ref_01_03_01_fwd` / `_inv` | Affine ring bijection $(137x + 43) \bmod 256$, inverse $(169(y - 43)) \bmod 256$ |

---

## REF_02 — Geodesic Curvature ($\Delta^1, \Delta^2$), ZigZag, Haar Wavelet & Phase Alignment

| ID | Canonical Constant (`UPPER_SNAKE_CASE`) | C99 Implementation (`dll/shark_math.c`) | Mathematical Principle |
| :--- | :--- | :--- | :--- |
| `OP_01` | `OP_01_STRUCT_CURV1_S1_1D_RW12_REF_02_01_01` | `op_01_struct_curv1_s1_1d_rw12_ref_02_01_01_fwd` / `_inv` | First-order geodesic curvature $(x_i - x_{i-1}) \bmod 256$ |
| `OP_02` | `OP_02_BINARY_CURV1_S4_1D_RW12_REF_02_01_02` | `op_02_binary_curv1_s4_1d_rw12_ref_02_01_02_fwd` / `_inv` | First-order geodesic curvature over stride $4$ bytes (32-bit) |
| `OP_03` | `OP_03_BINARY_CURV1_S8_1D_RW12_REF_02_01_03` | `op_03_binary_curv1_s8_1d_rw12_ref_02_01_03_fwd` / `_inv` | First-order geodesic curvature over stride $8$ bytes (64-bit) |
| `OP_04` | `OP_04_TENSOR_CURV2_S1_1D_RW13_REF_02_02_01` | `op_04_tensor_curv2_s1_1d_rw13_ref_02_02_01_fwd` / `_inv` | Second-order curvature $\Delta^2 x_i = (x_i - 2x_{i-1} + x_{i-2}) \bmod 256$ |
| `OP_05` | `OP_05_TENSOR_CURV2_S4_1D_RW13_REF_02_02_02` | `op_05_tensor_curv2_s4_1d_rw13_ref_02_02_02_fwd` / `_inv` | Second-order curvature over stride $4$ bytes |
| `OP_06` | `OP_06_STRUCT_ZIGZAG_S1_1D_RW12_REF_02_03_01` | `op_06_struct_zigzag_s1_1d_rw12_ref_02_03_01_fwd` / `_inv` | Signed ZigZag curvature folding $\pm\delta$ into $0..15$ |
| `OP_10` | `OP_10_TENSOR_HAAR_INT8_1D_RW11_REF_02_04_01` | `op_10_tensor_haar_int8_1d_rw11_ref_02_04_01_fwd` / `_inv` | Lossless integer Haar lifting (S-transform) |
| `OP_21` | `OP_21_TENSOR_PHASE_S4_1D_RW12_REF_02_05_01` | `op_21_tensor_phase_s4_1d_rw12_ref_02_05_01_fwd` / `_inv` | Phase-aligned 4-byte stride curvature ($\phi \in \{0, 1, 2, 3\}$) |

---

## REF_03 — Multi-Dimensional Geometry (2D Simplex, 3D Tetrahedron & Cylinder Helix)

| ID | Canonical Constant (`UPPER_SNAKE_CASE`) | C99 Implementation (`dll/shark_math.c`) | Mathematical Principle |
| :--- | :--- | :--- | :--- |
| `OP_13` | `OP_13_TENSOR_SIMPLEX_TRI_2D_RW22_REF_03_01_01` | `op_13_tensor_simplex_tri_2d_rw22_ref_03_01_01_fwd` / `_inv` | 2D triangular simplex predictor on $T_{22} = 253\text{ B}$ (`0` squares) |
| `OP_14` | `OP_14_TENSOR_TETRA_GRAD_3D_RW33_REF_03_02_01` | `op_14_tensor_tetra_grad_3d_rw33_ref_03_02_01_fwd` / `_inv` | Edge-directed 3D-Tetrahedron predictor ($Te_{14} = 560\text{ B}$, `0` cubes) + MTF-16 |
| `OP_15` | `OP_15_STRUCT_HELIX_CYL_3D_RW22_REF_03_03_01` | `op_15_struct_helix_cyl_3d_rw22_ref_03_03_01_fwd` / `_inv` | Adaptive cylinder helix predictor $M \in \{3..64\}$ (`0` squares) |

---

## REF_04 — Bit-Plane & Residue Projections (Gray, IEEE-754, Bitplane $Q_8$ & Nibble $\mathbb{Z}/16\mathbb{Z}$)

| ID | Canonical Constant (`UPPER_SNAKE_CASE`) | C99 Implementation (`dll/shark_math.c`) | Mathematical Principle |
| :--- | :--- | :--- | :--- |
| `OP_09` | `OP_09_TENSOR_GRAY_ROT3_1D_RW11_REF_04_01_01` | `op_09_tensor_gray_rot3_1d_rw11_ref_04_01_01_fwd` / `_inv` | Gray-code folding $(x \oplus (x \gg 1))$ + cyclic 3-bit left rotation |
| `OP_12` | `OP_12_TENSOR_IEEE754_FOLD_1D_RW11_REF_04_02_01` | `op_12_tensor_ieee754_fold_1d_rw11_ref_04_02_01_fwd` / `_inv` | Self-inverse sign-magnitude folding for FP32/BF16 tensors |
| `OP_16` | `OP_16_TENSOR_BITPLANE_Q8_8D_RW11_REF_04_03_01` | `op_16_tensor_bitplane_q8_8d_rw11_ref_04_03_01_fwd` / `_inv` | Orthogonal 8-bit-plane projection $Q_8$ ($b_7..b_0$) |
| `OP_17` | `OP_17_STRUCT_NIBBLE_Z16_1D_RW11_REF_04_04_01` | `op_17_struct_nibble_z16_1d_rw11_ref_04_04_01_fwd` / `_inv` | $\mathbb{Z}/16\mathbb{Z}$ high/low nibble separation with $\bmod\;16$ delta |

---

## REF_05 — Permutations, x86-64 E8/E9 Ring, MTF-256 & Holospace Transposition

| ID | Canonical Constant (`UPPER_SNAKE_CASE`) | C99 Implementation (`dll/shark_math.c`) | Mathematical Principle |
| :--- | :--- | :--- | :--- |
| `OP_11` | `OP_11_BINARY_E8E9_RING_1D_RW22_REF_05_01_01` | `op_11_binary_e8e9_ring_1d_rw22_ref_05_01_01_fwd` / `_inv` | Bijective x86-64 `CALL`/`JMP` 32-bit relative offset ring |
| `OP_19` | `OP_19_TEXT_MTF_256_1D_RW33_REF_05_02_01` | `op_19_text_mtf_256_1d_rw33_ref_05_02_01_fwd` / `_inv` | Sliding 256-symbol Move-To-Front rank transform |
| `OP_20` | `OP_20_STRUCT_COPRIME_PERM_1D_RW22_REF_05_03_01` | `op_20_struct_coprime_perm_1d_rw22_ref_05_03_01_fwd` / `_inv` | Coprime prime-stride permutation on $251$-byte blocks ($\gcd(73, 251) = 1$) |
| `OP_22` | `OP_22_STRUCT_HOLOSPLIT_MTF_2D_RW22_REF_05_04_01` | `op_22_struct_holosplit_mtf_2d_rw22_ref_05_04_01_fwd` / `_inv` | 4-lane holospace transposition + per-column MTF-256 |

---

## REF_06 — Fundamental Entropy Collectors & Dictionary Workers (`dll/shark_col_01.c` .. `dll/shark_col_06.c`)

| ID | Canonical Constant (`UPPER_SNAKE_CASE`) | C99 Entry Point & Source Module | Mathematical Principle |
| :--- | :--- | :--- | :--- |
| `COL_00` | `COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01` | *(Zero-byte raw bypass in `commands/shark_ai_brain.py`)* | Shannon MDL bypass when compressed size $\ge$ original size (`SHARK_ERR_MDL_BYPASS = -13`) |
| `COL_01` | `COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01` | `shark_worker_col_01_rans_ctx_fwd` / `_inv` (`dll/shark_col_01.c`) | 17-expert context-adaptive rANS-256 bit-mixer (`Scale 16/64`, up to `256-KiB` LZP) |
| `COL_02` | `COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01` | `shark_worker_col_02_binary_pyrlz_fwd` / `_inv` (`dll/shark_col_02.c`) | Multi-scale Pyramid-LZ sliding dictionary collector (`64-MiB` solid window) |
| `COL_03` | `COL_03_WORD_SONAR_1D_RW22_REF_06_03_01` | `shark_worker_col_03_word_sonar_fwd` / `_inv` (`dll/shark_col_03.c`) | Self-learning 16K word/XML-tag vault, implicit space, 64D `FWHT` & 2D digit sonar |
| `COL_04` | `COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01` | `shark_worker_col_04_bwt_ctx_fwd` / `_inv` (`dll/shark_col_04.c`) | 32-KiB prefix-doubling BWT + MTF + 2-state Markov context-rANS |
| `COL_05` | `COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01` | `shark_worker_col_05_vortex_wave_fwd` / `_inv` (`dll/shark_col_05.c`) | Auto-stride (`1..4`) lane split, IEEE-754 `ROL1`, helix involution & `1/4/16`-wave cascade |
| `COL_06` | `COL_06_LDR22_MAX_1D_RW22_REF_06_06_01` | `shark_worker_col_06_ldr22_max_fwd` / `_inv` (`dll/shark_col_06.c`) | 22-expert neural context mixer, 4-stage logit APM & `Log-Depth Rank` (`--mode max`) |

---

## REF_07 — Phase-Free Gear-Hash CDC Deduplicator & Vault (`dll/shark_deduplicate.c`, `dll/shark_vault.c`)

| ID | Module / Constant | C99 Implementation | Mathematical Principle |
| :--- | :--- | :--- | :--- |
| `DEDUP_01` | `CDC_GEAR_HASH_32B_REF_07_01_01` | `shark_dedup_extract_dict` (`dll/shark_deduplicate.c`) | Phase-free 32-byte rolling Gear-Hash CDC anchor scan + 64-bit word match expansion |
| `VAULT_01` | `AEAD_XCHACHA20_ARGON2ID_REF_07_02_01` | `shark_vault.c` (`dll/shark_vault.dll`) | Argon2id KDF + XChaCha20-Poly1305 AEAD + HMAC-SHA512 origin authentication |

---

## REF_08 — Combinatorial Action Space (`SBW2 v4`: `162` Atomic Tools & Depth `D = 0..15`)

| Component | Formula | Count | Role in `SBW2 v4` Routing |
| :--- | :--- | :---: | :--- |
| Bypass Action | `COL_00_RAW_BYPASS_0D` | `1` | Action `0`: Zero-overhead verbatim storage on incompressible segments |
| Operator × Collector Matrix | `23 Operators (OP_00..OP_22) × 7 Collector Configs` | `161` | Actions `1..161`: `COL_01 (Scale 16 & 64)`, `COL_02`, `COL_03`, `COL_04`, `COL_05`, `COL_06` |
| **Total Atomic Action Space** | `1 + (23 × 7)` | **`162`** | Exact output head count (`PYRAMID_ACTION_COUNT = 162`) per Tetrahedron expert |




