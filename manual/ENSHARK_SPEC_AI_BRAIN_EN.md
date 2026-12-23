# ==============================================================================
# FILE:         docs/manual/ENSHARK_SPEC_AI_BRAIN_EN.md
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     EULNO
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       Normative Binary & Mathematical Specification (SBW2 v4 & PRV1)
# VERSION:      v2.1.0-beta
# DATE:         2026-12-23
# ==============================================================================

# Normative Specification: `models/shark_brain_<FP16>.bin` (`SBW2 v4` / `PRV1`)

## 1. Scope, Normative Conventions & Core Principles

This document specifies the binary container format, pure-integer ($\mathbb{Z}$) 3D-Tetrahedron Pyramid neural inference equations, 36-sensor feature extraction, deterministic `SBW2-IQ-BENCH-V1` evaluation standard, cryptographic integrity verification, and `models/` governance protocol for **enshark (`.elp8`)**.

The key words **"MUST"**, **"MUST NOT"**, **"REQUIRED"**, **"SHALL"**, **"SHALL NOT"**, **"SHOULD"**, and **"OPTIONAL"** in this document are to be interpreted as described in IETF RFC 2119 and RFC 8174.

### 1.1 Foundational Invariants
1. **Zero-Float Determinism ($\mathbb{Z}$-Only Runtime Inference):** All 36 sensor extractions, 3D-Tetrahedron neural forward passes, utility arbitrations, and Minimum Description Length (MDL) cut decisions during runtime execution **MUST** use pure signed/unsigned integer arithmetic (`int32` / `int64` / `uint32` / `uint64`). IEEE-754 floating-point instructions (`float` / `double`) **MUST NOT** be used during inference, guaranteeing bit-identical routing across x86-64, ARM64, and RISC-V CPUs.
2. **Strict Bijectivity:** Every mathematical operator (`OP_00..OP_22`) and entropy collector (`COL_00..COL_06`) **MUST** satisfy $\Phi^{-1}(\Phi(X)) = X$ for every byte sequence $X \in \{0,\dots,255\}^*$. Standalone decompression (`-x`) **MUST** rely exclusively on self-describing `SP20` chunk headers and **MUST NOT** depend on the presence of any `.bin` weight model.
3. **Zero-Trust Binary Loading & Governance:** Every weight file (`models/shark_brain_<FP16>.bin`) **MUST** pass symlink/path-traversal checks, exact byte-length bounds checks, `Q10` apex sum validation, architecture fingerprint matching (`FP16`), `PRV1` manifest verification, and `SHA-512` cryptographic verification before a single inference step is executed.

---

## 2. Binary Format Specification: `SBW2 v4` (`PRV1`-Sealed Container)

All multi-byte integer fields in `SBW2 v4` **MUST** be encoded in **Big-Endian (BE)** network byte order (`>4sHIIIQI3i`).

### 2.1 42-Byte Big-Endian Header (`Bytes 0..41`)

| Offset | Size | Type | Field Name | Normative Rule / Value |
| :--- | :--- | :--- | :--- | :--- |
| `0` | `4 B` | `char[4]` | `magic` | **MUST** be ASCII `"SBW2"` (`0x53 0x42 0x57 0x32`). |
| `4` | `2 B` | `uint16` | `format_version` | **MUST** equal `4` (`SBW2 v4`). |
| `6` | `4 B` | `uint32` | `sensor_count` | **MUST** equal `36` (`SBW2_INPUT_SENSOR_COUNT`). |
| `10` | `4 B` | `uint32` | `hidden_count` | **MUST** equal `64` (`SBW2_HIDDEN_NEURON_COUNT`). |
| `14` | `4 B` | `uint32` | `num_actions` | **MUST** satisfy `1 <= num_actions <= 162` (`PYRAMID_ACTION_COUNT`). |
| `18` | `8 B` | `uint64` | `timestamp_unix` | Build/seal UNIX epoch timestamp (seconds). |
| `26` | `4 B` | `uint32` | `sample_count` | Number of verified training samples sealed in this model. |
| `30` | `4 B` | `int32` | `apex_neg_q10` | `KI_APEX` weight for `KI_NEG` pole ($\ge 0$). |
| `34` | `4 B` | `int32` | `apex_pos_q10` | `KI_APEX` weight for `KI_POS` pole ($\ge 0$). |
| `38` | `4 B` | `int32` | `apex_neu_q10` | `KI_APEX` weight for `KI_NEU` pole ($\ge 0$; `neg + pos + neu == 1024`). |

### 2.2 Three-Expert `Q16` Tensor Payload (`406,656 Bytes` for `num_actions = 162`)
Immediately following byte `41`, the three Tetrahedron base experts — **`KI_NEG`**, **`KI_POS`**, and **`KI_NEU`** — are serialized contiguously in Big-Endian `int32` row-major order (`out_dim = num_actions * 3 = 486`):
1. **`W1` (`[64][36]` `int32` = `2,304` values = `9,216 Bytes`):** Clamped to $[-32{,}767, +32{,}767]$.
2. **`W2` (`[486][64]` `int32` = `31,104` values = `124,416 Bytes`):** Clamped to $[-131{,}072{,}000, +131{,}072{,}000]$.
3. **`B2` (`[486]` `int32` = `486` values = `1,944 Bytes`):** Clamped to $[-131{,}072{,}000, +131{,}072{,}000]$.

Per expert: $9{,}216 + 124{,}416 + 1{,}944 = 135{,}576\text{ Bytes}$. Across all 3 experts: $3 \times 135{,}576 = 406{,}656\text{ Bytes}$. Loaders **MUST** verify `len(payload) >= 42 + expected_matrix_bytes` prior to unpacking.

### 2.3 Optional `PRV1` Counter-Proof Block & Trailing 64-Byte `SHA-512` Seal
* **`PRV1` Manifest Block (Optional):** If present at offset `42 + expected_matrix_bytes`, it **MUST** begin with `b"PRV1"` (`4 B`) + `manifest_len` (`uint32` BE) followed by `manifest_len` UTF-8 bytes containing the embedded `ARCHITECTURE_FINGERPRINT_16` (`FP16`) and 8-Domain GoldGate audit log.
* **Trailing `SHA-512` Integrity Seal (`raw[-64:]`):** The final 64 bytes of the file **MUST** equal `SHA-512(raw[:-64])`. Any single-bit corruption or truncation **MUST** immediately reject the file.

---

## 3. Mathematical Definition of the 36-Sensor Vector ($\vec{x} \in [0, 1000]^{36}$)

Every input stream window is mapped deterministically in pure integer arithmetic ($\mathbb{Z}$, `0 float`) to $\vec{x} = (x_0, x_1, \dots, x_{35})^\top$ on a permille scale $[0, 1000]$:
* **$x_0 \dots x_{31}$ (32 Stream Geometry & Physics Invariants):** Log-scaled chunk size, Order-0 Shannon entropy $H_0$, Order-1 conditional entropy $H_1$, min-entropy $H_\infty$, Rényi entropy $H_2$, unique symbol density, column-stride smoothness ($s \in \{1,2,4,8\}$), printable ASCII ratio, zero-byte density, RLE run density, high-bit density, quarter-block stationarity drift, bit-plane correlation, nibble-skew index, x86-64 `E8/E9` call-opcode density, UTF-8 multi-byte ratio, IEEE-754 exponent regularity, and pipeline depth encoding.
* **$x_{32} \dots x_{35}$ (4 Causal $\mathbb{Z}^4$ Stream-Baton Features):** $(h_{0,\text{prev}}, h_{1,\text{prev}}, E_{\text{carried}}, \text{op}_{\text{prev}})$ propagated bijectively across contiguous chunks and reset deterministically at mixed-data or wave boundaries.

---

## 4. 4-Node 3D-Tetrahedron Pyramid Forward Pass (`Q16` / `Q10`)

For each expert $e \in \{\text{KI\_NEG}, \text{KI\_POS}, \text{KI\_NEU}\}$:
1. **Hidden Layer (`36 -> 64 ReLU`):**
   $$a^{(e)}_h = \max\!\left(0,\; \left(\sum_{j=0}^{35} W^{(1,e)}_{h,j} \cdot x_j\right) \gg 4\right), \qquad h \in \{0,\dots,63\}.$$
2. **Output Layer (`64 -> 486` Action Heads):** For each action $k \in \{0,\dots,161\}$ and head $m \in \{0,1,2\}$ ($o = 3k + m$):
   $$y^{(e)}_o = \left(b^{(2,e)}_o + \sum_{h=0}^{63} W^{(2,e)}_{o,h} \cdot a^{(e)}_h\right) \gg 16.$$
3. **`KI_APEX` `Q10` Meta-Fusion (`wn + wp + wm == 1024`):**
   $$\widehat{y}_o = \left(w_{\text{neg}} \cdot y^{(\text{NEG})}_o + w_{\text{pos}} \cdot y^{(\text{POS})}_o + w_{\text{neu}} \cdot y^{(\text{NEU})}_o\right) \gg 10,$$
   yielding predicted permille space saving $\widehat{s}_k = \min(1000, \max(0, \widehat{y}_{3k}))$, encode latency $\widehat{t}^{\text{enc}}_k = \max(1, \widehat{y}_{3k+1})$, and decode latency $\widehat{t}^{\text{dec}}_k = \max(1, \widehat{y}_{3k+2})$, which are arbitrated against execution mode profiles (`fast`, `balanced`, `max`, `competition`).

---

## 5. Deterministic Benchmark Standard: `SBW2-IQ-BENCH-V1`

To evaluate and compare candidate `.bin` weight matrices objectively across all platforms without floating-point variance or benchmark overfitting, **enshark** defines the deterministic pure-integer **`SBW2-IQ` (Compression Resonance Quotient)** on a 20-vector C99 test bench:
* **20 Deterministic Test Vectors:** 8 canonical Gold domains (`G01..G08`), 8 independent structural holdout vectors (`H09..H16`), and 4 anti-overfitting PRNG vectors seeded from the first 64 bits of the candidate's `SHA-512` digest (`A17..A20`).
* **Four Permille Pillars (`[0..1000]`):**
  1. `OracleEff_pm` (`40%`): Ratio of predicted C99 net byte savings to exhaustive C99 oracle savings across all collectors.
  2. `RealSave_pm` (`30%`): Actual compressed byte reduction achieved through `dll/shark_math.dll` and `dll/shark_worker.dll`.
  3. `GateAcc_pm` (`15%`): Classification accuracy distinguishing compressible streams from incompressible high-entropy streams (`COL_00 RAW_BYPASS`).
  4. `Vitality_pm` (`15%`): Active non-zero hidden unit ratio across all 64 neurons in `KI_NEG`, `KI_POS`, and `KI_NEU` (with saturation penalty above `850 pm`).
* **Integer Formula ($\mathbb{Z}$, `0 float`):**
  $$\text{SBW2-IQ} = 70 + \left\lfloor \frac{40 \cdot \text{OracleEff}_{\text{pm}} + 30 \cdot \text{RealSave}_{\text{pm}} + 15 \cdot \text{GateAcc}_{\text{pm}} + 15 \cdot \text{Vitality}_{\text{pm}}}{1000} \right\rfloor \in [70, 170].$$

---

## 6. Canonical `models/` Governance & `GNU AGPLv3 § 7(b) & § 7(c)` Protection

1. **Canonical Storage & `.snap` History:** Active weights **MUST** reside exclusively at `models/shark_brain_<FP16>.bin`. When `forge/shark_ai_train.py` seals an updated model, any prior `.bin` is atomically rotated to `models/shark_brain_<FP16>_<YYYYMMDD_HHMMSS>.snap`.
2. **Single Release Anchor & `-u` (`--use-binary`) Lock:** `commands/shark_config.py` anchors the single official community release digest (`OFFICIAL_SBW2_BRAIN_SHA512`). Any model whose full-file `SHA-512` differs from `OFFICIAL_SBW2_BRAIN_SHA512` **MUST** be rejected unless the user explicitly passes `-u` (`--use-binary`).
3. **Community Promotion Gate (`python forge/shark_ai_train.py -c`):** A community-submitted candidate model qualifies as a new official standard only if it passes Singing-Bowl symmetry verification, achieves strict non-regression across all 8 Gold domains against the previous snapshot, and improves `SBW2-IQ` ($\Delta\text{IQ} \ge +1$).
4. **Fork Differentiation (`GNU AGPLv3 § 7(b) & § 7(c)`):** Derivative works that preserve the exact `SBW2 v4` / `PRV1` binary layout and `36 -> 64 -> 162` topology remain interoperable. Any modified format altering headers, sensor ordering, quantization shifts, or network topology **MUST** use a distinct binary magic identifier and **MUST NOT** be distributed under `"SBW2"` or `"PRV1"`.




