# enshark (.elp8) v2.1.0-beta — Kanonischer Mathematischer & Algorithmischer REF-Index (`REF_INDEX_DE.md`)

- **Projekt:** `enshark (.elp8)` — Deterministische Ganzzahl- & 3D-Tetraeder-Pyramiden-Kompression & Vault
- **Autor:** Robin Heilos (McCalm) `<mccalm@outlook.de>`
- **Standard:** `§ 16` Einheitliches Register (`UPPER_SNAKE_CASE` = Konstanten/Enums | `lower_snake_case` = C99/Python-Funktionen)
- **Invariante:** $\Phi^{-1}(\Phi(X)) = X \;\forall X \in \{0..255\}^L$ (`0 Float`, `0 Quadrate`, `0 Kuben`)

---

## REF_01 — Grundlagen, Identität, GF(2)-XOR & Restklassenringe $\mathbb{Z}/256\mathbb{Z}$

| ID | Kanonische Konstante (`UPPER_SNAKE_CASE`) | C99-Implementierung (`dll/shark_math.c`) | Mathematisches Prinzip |
| :--- | :--- | :--- | :--- |
| `OP_00` | `OP_00_RAW_IDENT_0D_RW00_REF_01_01_01` | `op_00_raw_ident_0d_rw00_ref_01_01_01_fwd` / `_inv` | Identitäts-Durchlauf $\Phi(X) = X$ (`0` Overhead) |
| `OP_07` | `OP_07_BINARY_XOR_S4_1D_RW11_REF_01_02_01` | `op_07_binary_xor_s4_1d_rw11_ref_01_02_01_fwd` / `_inv` | Bijektive $\text{GF}(2)$-XOR-Krümmung über Schrittweite $4$ Bytes |
| `OP_08` | `OP_08_BINARY_XOR_S8_1D_RW11_REF_01_02_02` | `op_08_binary_xor_s8_1d_rw11_ref_01_02_02_fwd` / `_inv` | Bijektive $\text{GF}(2)$-XOR-Krümmung über Schrittweite $8$ Bytes |
| `OP_18` | `OP_18_TEXT_AFFINE_Z256_1D_RW11_REF_01_03_01` | `op_18_text_affine_z256_1d_rw11_ref_01_03_01_fwd` / `_inv` | Affine Ring-Bijektion $(137x + 43) \bmod 256$, Inverse $(169(y - 43)) \bmod 256$ |

---

## REF_02 — Geodätische Krümmung ($\Delta^1, \Delta^2$), ZigZag, Haar-Wavelet & Phasenausrichtung

| ID | Kanonische Konstante (`UPPER_SNAKE_CASE`) | C99-Implementierung (`dll/shark_math.c`) | Mathematisches Prinzip |
| :--- | :--- | :--- | :--- |
| `OP_01` | `OP_01_STRUCT_CURV1_S1_1D_RW12_REF_02_01_01` | `op_01_struct_curv1_s1_1d_rw12_ref_02_01_01_fwd` / `_inv` | Geodätische Krümmung 1. Ordnung $(x_i - x_{i-1}) \bmod 256$ |
| `OP_02` | `OP_02_BINARY_CURV1_S4_1D_RW12_REF_02_01_02` | `op_02_binary_curv1_s4_1d_rw12_ref_02_01_02_fwd` / `_inv` | Geodätische Krümmung 1. Ordnung über Schrittweite $4$ Bytes (32-Bit) |
| `OP_03` | `OP_03_BINARY_CURV1_S8_1D_RW12_REF_02_01_03` | `op_03_binary_curv1_s8_1d_rw12_ref_02_01_03_fwd` / `_inv` | Geodätische Krümmung 1. Ordnung über Schrittweite $8$ Bytes (64-Bit) |
| `OP_04` | `OP_04_TENSOR_CURV2_S1_1D_RW13_REF_02_02_01` | `op_04_tensor_curv2_s1_1d_rw13_ref_02_02_01_fwd` / `_inv` | Krümmung 2. Ordnung $\Delta^2 x_i = (x_i - 2x_{i-1} + x_{i-2}) \bmod 256$ |
| `OP_05` | `OP_05_TENSOR_CURV2_S4_1D_RW13_REF_02_02_02` | `op_05_tensor_curv2_s4_1d_rw13_ref_02_02_02_fwd` / `_inv` | Krümmung 2. Ordnung über Schrittweite $4$ Bytes |
| `OP_06` | `OP_06_STRUCT_ZIGZAG_S1_1D_RW12_REF_02_03_01` | `op_06_struct_zigzag_s1_1d_rw12_ref_02_03_01_fwd` / `_inv` | Vorzeichenbehaftete ZigZag-Krümmungsfaltung $\pm\delta$ in $0..15$ |
| `OP_10` | `OP_10_TENSOR_HAAR_INT8_1D_RW11_REF_02_04_01` | `op_10_tensor_haar_int8_1d_rw11_ref_02_04_01_fwd` / `_inv` | Verlustfreies Ganzzahl-Haar-Lifting (S-Transformation) |
| `OP_21` | `OP_21_TENSOR_PHASE_S4_1D_RW12_REF_02_05_01` | `op_21_tensor_phase_s4_1d_rw12_ref_02_05_01_fwd` / `_inv` | Phasenausgerichtete 4-Byte-Schrittweiten-Krümmung ($\phi \in \{0, 1, 2, 3\}$) |

---

## REF_03 — Mehrdimensionale Geometrie (2D-Simplex, 3D-Tetraeder & Zylinder-Helix)

| ID | Kanonische Konstante (`UPPER_SNAKE_CASE`) | C99-Implementierung (`dll/shark_math.c`) | Mathematisches Prinzip |
| :--- | :--- | :--- | :--- |
| `OP_13` | `OP_13_TENSOR_SIMPLEX_TRI_2D_RW22_REF_03_01_01` | `op_13_tensor_simplex_tri_2d_rw22_ref_03_01_01_fwd` / `_inv` | 2D-Dreiecks-Simplex-Prädiktor auf $T_{22} = 253\text{ B}$ (`0` Quadrate) |
| `OP_14` | `OP_14_TENSOR_TETRA_GRAD_3D_RW33_REF_03_02_01` | `op_14_tensor_tetra_grad_3d_rw33_ref_03_02_01_fwd` / `_inv` | Kantengerichteter 3D-Tetraeder-Prädiktor ($Te_{14} = 560\text{ B}$, `0` Kuben) + MTF-16 |
| `OP_15` | `OP_15_STRUCT_HELIX_CYL_3D_RW22_REF_03_03_01` | `op_15_struct_helix_cyl_3d_rw22_ref_03_03_01_fwd` / `_inv` | Adaptiver Zylinder-Helix-Prädiktor $M \in \{3..64\}$ (`0` Quadrate) |

---

## REF_04 — Bitebenen- & Restklassen-Projektionen (Gray, IEEE-754, Bitplane $Q_8$ & Nibble $\mathbb{Z}/16\mathbb{Z}$)

| ID | Kanonische Konstante (`UPPER_SNAKE_CASE`) | C99-Implementierung (`dll/shark_math.c`) | Mathematisches Prinzip |
| :--- | :--- | :--- | :--- |
| `OP_09` | `OP_09_TENSOR_GRAY_ROT3_1D_RW11_REF_04_01_01` | `op_09_tensor_gray_rot3_1d_rw11_ref_04_01_01_fwd` / `_inv` | Gray-Code-Faltung $(x \oplus (x \gg 1))$ + zyklische 3-Bit-Linksrotation |
| `OP_12` | `OP_12_TENSOR_IEEE754_FOLD_1D_RW11_REF_04_02_01` | `op_12_tensor_ieee754_fold_1d_rw11_ref_04_02_01_fwd` / `_inv` | Selbstinverse Vorzeichen-Betrags-Faltung für FP32/BF16-Tensoren |
| `OP_16` | `OP_16_TENSOR_BITPLANE_Q8_8D_RW11_REF_04_03_01` | `op_16_tensor_bitplane_q8_8d_rw11_ref_04_03_01_fwd` / `_inv` | Orthogonale 8-Bitebenen-Projektion $Q_8$ ($b_7..b_0$) |
| `OP_17` | `OP_17_STRUCT_NIBBLE_Z16_1D_RW11_REF_04_04_01` | `op_17_struct_nibble_z16_1d_rw11_ref_04_04_01_fwd` / `_inv` | $\mathbb{Z}/16\mathbb{Z}$-High/Low-Nibble-Trennung mit $\bmod\;16$-Delta |

---

## REF_05 — Permutationen, x86-64-E8/E9-Ring, MTF-256 & Holospace-Transposition

| ID | Kanonische Konstante (`UPPER_SNAKE_CASE`) | C99-Implementierung (`dll/shark_math.c`) | Mathematisches Prinzip |
| :--- | :--- | :--- | :--- |
| `OP_11` | `OP_11_BINARY_E8E9_RING_1D_RW22_REF_05_01_01` | `op_11_binary_e8e9_ring_1d_rw22_ref_05_01_01_fwd` / `_inv` | Bijektiver x86-64-`CALL`/`JMP`-32-Bit-Relativadress-Ring |
| `OP_19` | `OP_19_TEXT_MTF_256_1D_RW33_REF_05_02_01` | `op_19_text_mtf_256_1d_rw33_ref_05_02_01_fwd` / `_inv` | Gleitende 256-Symbol-Move-To-Front-Rangtransformation |
| `OP_20` | `OP_20_STRUCT_COPRIME_PERM_1D_RW22_REF_05_03_01` | `op_20_struct_coprime_perm_1d_rw22_ref_05_03_01_fwd` / `_inv` | Teilerfremde Primzahl-Permutation auf $251$-Byte-Blöcken ($\gcd(73, 251) = 1$) |
| `OP_22` | `OP_22_STRUCT_HOLOSPLIT_MTF_2D_RW22_REF_05_04_01` | `op_22_struct_holosplit_mtf_2d_rw22_ref_05_04_01_fwd` / `_inv` | 4-Spur-Holospace-Transposition + spaltenweises MTF-256 |

---

## REF_06 — Fundamentale Entropie-Sammler & Wörterbuch-Worker (`dll/shark_worker.c` → `dll/shark_col_01.c` .. `dll/shark_col_06.c`)

| ID | Kanonische Konstante (`UPPER_SNAKE_CASE`) | C99-Einsprungpunkt & Quelldatei | Mathematisches Prinzip |
| :--- | :--- | :--- | :--- |
| `COL_00` | `COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01` | *(Zero-Byte-Raw-Bypass in `commands/shark_ai_brain.py`)* | Shannon-MDL-Bypass bei komprimierter Größe $\ge$ Originalgröße (`SHARK_ERR_MDL_BYPASS = -13`) |
| `COL_01` | `COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01` | `shark_worker_col_01_rans_ctx_fwd` / `_inv` (`dll/shark_col_01.c`) | 17-Experten-kontextadaptiver rANS-256-Bit-Mixer (`Scale 16/64`, bis `256-KiB` LZP) |
| `COL_02` | `COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01` | `shark_worker_col_02_binary_pyrlz_fwd` / `_inv` (`dll/shark_col_02.c`) | Mehrskaliger Pyramid-LZ-Wörterbuchsammler (`64-MiB`-Solid-Wörterbuchfenster) |
| `COL_03` | `COL_03_WORD_SONAR_1D_RW22_REF_06_03_01` | `shark_worker_col_03_word_sonar_fwd` / `_inv` (`dll/shark_col_03.c`) | Selbstlernender 16K-Wort-/XML-Tag-Vault, Implicit-Space, 64D-`FWHT` & 2D-Ziffern-Sonar |
| `COL_04` | `COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01` | `shark_worker_col_04_bwt_ctx_fwd` / `_inv` (`dll/shark_col_04.c`) | 32-KiB-Prefix-Doubling-BWT + MTF + 2-State-Markov-Kontext-rANS |
| `COL_05` | `COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01` | `shark_worker_col_05_vortex_wave_fwd` / `_inv` (`dll/shark_col_05.c`) | Auto-Stride (`1..4`), IEEE-754-`ROL1`, Helix-Involution & `1/4/16`-Wellen-Kaskade |
| `COL_06` | `COL_06_LDR22_MAX_1D_RW22_REF_06_06_01` | `shark_worker_col_06_ldr22_max_fwd` / `_inv` (`dll/shark_col_06.c`) | 22-Experten-Neural-Kontext-Mixer, 4-stufige Logit-APM & `Log-Depth Rank` (`--mode max`) |

---

## REF_07 — Phasenfreier Gear-Hash-CDC-Deduplizierer & Vault (`dll/shark_deduplicate.c`, `dll/shark_vault.c`)

| ID | Modul / Konstante | C99-Implementierung | Mathematisches Prinzip |
| :--- | :--- | :--- | :--- |
| `DEDUP_01` | `CDC_GEAR_HASH_32B_REF_07_01_01` | `shark_dedup_extract_dict` (`dll/shark_deduplicate.c`) | Phasenfreier 32-Byte-Rolling-Gear-Hash-CDC-Ankerscan + 64-Bit-Match-Expansion |
| `VAULT_01` | `AEAD_XCHACHA20_ARGON2ID_REF_07_02_01` | `shark_vault.c` (`dll/shark_vault.dll`) | Argon2id-KDF + XChaCha20-Poly1305-AEAD + HMAC-SHA512-Ursprungsauthentifizierung |


---

## REF_08 — Kombinatorischer Aktionsraum (`SBW2 v4`: `162` atomare Werkzeuge & Tiefe `D = 0..15`)

| Komponente | Formel | Anzahl | Rolle im `SBW2 v4`-Routing |
| :--- | :--- | :---: | :--- |
| Bypass-Aktion | `COL_00_RAW_BYPASS_0D` | `1` | Aktion `0`: Null-Overhead-Direktspeicherung auf inkompressiblen Segmenten |
| Operator × Sammler-Matrix | `23 Operatoren (OP_00..OP_22) × 7 Sammler-Konfigurationen` | `161` | Aktionen `1..161`: `COL_01 (Scale 16 & 64)`, `COL_02`, `COL_03`, `COL_04`, `COL_05`, `COL_06` |
| **Gesamter Aktionsraum** | `1 + (23 × 7)` | **`162`** | Exakte Anzahl der Ausgangsköpfe (`PYRAMID_ACTION_COUNT = 162`) pro Tetraeder-Experte |


