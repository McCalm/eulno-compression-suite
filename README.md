---
license: agpl-3.0
license_link: LICENSE

tags:
  # Core Domain & Architecture
  - lossless-compression
  - data-compression
  - neural-compression
  - deterministic-ai
  - minimum-description-length
  - context-mixing
  - entropy-coding

  # Pure-Integer Math & Algorithms
  - integer-arithmetic
  - zero-float
  - zero-vram
  - quantized-mlp
  - rans
  - fwht
  - burrows-wheeler
  - deduplication

  # Workloads & Formats
  - tensor-compression
  - safetensors
  - text-compression
  - binary-compression
  - enwik8
  - enwik9

  # Engine, Security & Standards
  - c99
  - authenticated-encryption
  - xchacha20-poly1305
  - argon2id
  - ietf-rfc
---


<p align="left">
  <img src="enshark_square.png" alt="enshark — Codename: EULNO" width="180">
</p>

# Release v2.1.0-beta: enshark — Smart AI-powered lossless file archiver & compressor (.elp8)

**Quick Links:** [🌐 Project Website (eulno.org)](https://eulno.org) · [🔑 Official `SBW1` Fingerprints](SBW1_OFFICIAL_FINGERPRINTS.md) · [🧠 AI Brain Spec (EN)](docs/manual/ENSHARK_SPEC_AI_BRAIN_EN.md) · [🧠 KI-Gehirn Spezifikation (DE)](docs/manual/ENSHARK_SPEC_AI_BRAIN_DE.md) · [📖 User Guide (EN)](docs/manual/ENSHARK_FUNCTIONAL_REFERENCE_EN.md) · [📖 Funktionsreferenz (DE)](docs/manual/ENSHARK_FUNKTIONSREFERENZ_DE.md) · [📄 IETF RFC Draft (`draft-heilos-eulno-elp8-00`)](docs/rfc/draft-heilos-eulno-elp8-00.xml) · [![DOI](https://zenodo.org/badge/github/1471133604.svg)](https://doi.org/10.5281/zenodo.24521150)

**Overview (`v2.1.0-beta` — 3D Tetrahedron Pyramid AI, 23 Bijective 32-KiB L1 Operators & 7 Native C99 Collectors):** **enshark** (*Codename: `EULNO`*) is a lossless file archiver and deterministic compression engine built on **pure integer arithmetic ($\mathbb{Z}$, zero floating-point math, zero GPU VRAM required)**. Designed to pack individual files as well as complete directory trees into self-verifying `.elp8` archives, **enshark** aims for high storage density on structured data while leaving incompressible streams untouched. Instead of applying one single algorithm to every block, it pairs a **phase-free Gear-Hash CDC deduplication scout (`shark_deduplicate.dll`)** and an **autonomous 3D Tetrahedron Pyramid AI Brain (`PRV1`-sealed)** with **23 bijective 32-KiB L1-cache operators (`OP_00..OP_22`)** and **7 fundamental C99 entropy collectors (`COL_00..COL_06`)**, dynamically composing multi-step pipelines (`SP20` framing) per chunk.


---

## Multi-Domain Architecture & Deterministic Routing Matrix

Unlike conventional archivers that apply a single fixed compression method across an entire archive, **enshark** inspects structural physics in pure integer space ($\mathbb{Z}$) via **36 geometry & signal-physics sensors (`S00..S35`)** and routes each chunk through its mathematically optimal 32-KiB L1 pipeline (`OP_00..OP_22`) and C99 entropy collector (`COL_00..COL_06`):

| Data Domain & Structure | 32-KiB Bijective L1 Operators (`shark_math.dll`) | Primary C99 Entropy Collector (`shark_worker.dll`) | Core Mathematical Principle ($\mathbb{Z}$) |
| :--- | :--- | :--- | :--- |
| **Multilingual Text, XML, JSON & Source Code** | `IDENT`, `E8E9`, `AFFINE`, `GRAY3`, `MTF256`, `HOLOSPLIT` | **`COL_01_TEXT_RANS_CTX`** + **`COL_04_BWT_CONTEXT`** | 17-expert context-adaptive `rANS-256` bit-mixer (up to **256-KiB LZP** horizon) & 32-KiB prefix-doubling BWT/MTF 2-state Markov `rANS` |
| **Tabular Records, CSV, Logs & Numeric Grids** | `IDENT`, `CURV1`, `ZIGZAG`, `NIBBLE` | **`COL_03_WORD_SONAR`** + **`COL_06_LDR22_MAX`** | Self-learning 16,384-entry word/tag vault, 1-bit implicit space switch, 64D `FWHT` (*Fast Walsh-Hadamard Transform*) & 2D column × digit-position sonar |
| **Native Executables, DLLs & Mixed Archives** | `E8E9`, `CURV1_4`, `CURV1_8`, `XOR4`, `XOR8` | **`COL_02_BINARY_PYRLZ`** + `shark_deduplicate.dll` | Phase-free 32B Gear-Hash CDC macro-deduplication, multi-scale Pyramid-LZ sliding dictionary & `PE` `0xE8/0xE9` ring normalization |
| **AI Model Weights (`.safetensors`, `FP32` / `FP16`)** | `FP32`, `CURV2`, `CURV2_4`, `PHASE4`, `HAAR`, `SIMPLEX2D` | **`COL_05_VORTEX_WAVE`** + `COL_01` | Auto-stride (`1..4`) lane splitting, IEEE-754 `ROL1` exponent alignment, helix involution & `1/4/16`-wave cascade in $\mathbb{Z}/256\mathbb{Z}$ |
| **3D Meshes, Sensor Fields & Waveforms** | `TETRA3D`, `HELIX3D`, `BITPLANE`, `NIBBLE`, `PRIME251` | `COL_01` / `COL_02` / `COL_05` | Causal `32×32×Z` tetrahedron volume gradients in $\mathbb{Z}/16\mathbb{Z}$ & Wheel-8 cylindrical helix phase coding |
| **Sparse Bitmasks & Struct-Aligned Records** | `BITPLANE`, `NIBBLE`, `CURV1`, `ZIGZAG` | `COL_01` / `COL_02` | 8-layer orthogonal bit-plane slicing & nibble transposition |
| **Encrypted, Compressed or High-Entropy Streams** | Early-Exit Entropy Gate ($H_0, H_1$, `Lempel-Ziv` Limit) | **`COL_00_RAW_BYPASS`** | Direct passthrough (`COL_00`) to avoid wasting CPU/RAM on incompressible streams |


---

## Operating Profiles (`fast`, `balanced`, `max`, `competition`)

| Profile Flag | Active Pipeline & Lookahead Scope | Neural Table Scale | Concurrency & Memory Policy | Intended Use Case |
| :--- | :--- | :---: | :--- | :--- |
| **`-m fast`** | `Depth 1` · `Top-1` AI Routing (`COL_00..COL_05`, `Scale <= 16`) | `1x` | Multi-Core (`O(1)` Shared Pool) | High-throughput ingestion, logs, sensor streams & rapid staging |
| **`-m balanced`** *(default)* | `Depth 1..2` · `Top-2` Diverse Collector `16-KiB` Lookahead | Up to `16x` | Multi-Core + 15% OS RAM Reserve Guard | Everyday workstation & server compression across mixed workloads |
| **`-m max`** | `Depth 1..8` · `Top-3` Diverse Collector `32-KiB` Lookahead + `COL_06_LDR22` + `256-KiB LZP` | Up to `64x` | Multi-Core + L3-Cache & Adaptive RAM Guard | Deep archival storage of codebases, datasets, documents & weights |
| **`-m competition`** | Full Engine + Exhaustive Rollout Verification | `64x` | Deterministic Single-Core (`--single-core`) | Reference reproducibility & single-thread benchmark runs |

---


## Multi-Domain Architecture & Deterministic Routing Matrix

Unlike conventional archivers that apply a single fixed compression method across an entire archive, **enshark** inspects structural physics in pure integer space ($\mathbb{Z}$) via **36 geometry & signal-physics sensors (`S00..S35`)** and routes each chunk through its mathematically optimal 32-KiB L1 pipeline (`OP_00..OP_22`) and C99 entropy collector (`COL_00..COL_06`):

| Data Domain & Structure | 32-KiB Bijective L1 Operators (`shark_math.dll`) | Primary C99 Entropy Collector (`shark_worker.dll`) | Core Mathematical Principle ($\mathbb{Z}$) |
| :--- | :--- | :--- | :--- |
| **Multilingual Text, XML, JSON & Source Code** | `IDENT`, `E8E9`, `AFFINE`, `GRAY3`, `MTF256`, `HOLOSPLIT` | **`COL_01_TEXT_RANS_CTX`** + **`COL_04_BWT_CONTEXT`** | 17-expert context-adaptive `rANS-256` bit-mixer (up to **256-KiB LZP** horizon) & 32-KiB prefix-doubling BWT/MTF 2-state Markov `rANS` |
| **Tabular Records, CSV, Logs & Numeric Grids** | `IDENT`, `CURV1`, `ZIGZAG`, `NIBBLE` | **`COL_03_WORD_SONAR`** + **`COL_06_LDR22_MAX`** | Self-learning 16,384-entry word/tag vault, 1-bit implicit space switch, 64D `FWHT` (*Fast Walsh-Hadamard Transform*) & 2D column × digit-position sonar |
| **Native Executables, DLLs & Mixed Archives** | `E8E9`, `CURV1_4`, `CURV1_8`, `XOR4`, `XOR8` | **`COL_02_BINARY_PYRLZ`** + `shark_deduplicate.dll` | Phase-free 32B Gear-Hash CDC macro-deduplication, multi-scale Pyramid-LZ sliding dictionary & `PE` `0xE8/0xE9` ring normalization |
| **AI Model Weights (`.safetensors`, `FP32` / `FP16`)** | `FP32`, `CURV2`, `CURV2_4`, `PHASE4`, `HAAR`, `SIMPLEX2D` | **`COL_05_VORTEX_WAVE`** + `COL_01` | Auto-stride (`1..4`) lane splitting, IEEE-754 `ROL1` exponent alignment, helix involution & `1/4/16`-wave cascade in $\mathbb{Z}/256\mathbb{Z}$ |
| **3D Meshes, Sensor Fields & Waveforms** | `TETRA3D`, `HELIX3D`, `BITPLANE`, `NIBBLE`, `PRIME251` | `COL_01` / `COL_02` / `COL_05` | Causal `32×32×Z` tetrahedron volume gradients in $\mathbb{Z}/16\mathbb{Z}$ & Wheel-8 cylindrical helix phase coding |
| **Sparse Bitmasks & Struct-Aligned Records** | `BITPLANE`, `NIBBLE`, `CURV1`, `ZIGZAG` | `COL_01` / `COL_02` | 8-layer orthogonal bit-plane slicing & nibble transposition |
| **Encrypted, Compressed or High-Entropy Streams** | Early-Exit Entropy Gate ($H_0, H_1$, `Lempel-Ziv` Limit) | **`COL_00_RAW_BYPASS`** | Direct passthrough (`COL_00`) to avoid wasting CPU/RAM on incompressible streams |

---

## Operating Profiles (`fast`, `balanced`, `max`, `competition`)

| Profile Flag | Active Pipeline & Lookahead Scope | Neural Table Scale | Concurrency & Memory Policy | Intended Use Case |
| :--- | :--- | :---: | :--- | :--- |
| **`-m fast`** | `Depth 1` · `Top-1` AI Routing (`COL_00..COL_05`, `Scale <= 16`) | `1x` | Multi-Core (`O(1)` Shared Pool) | High-throughput ingestion, logs, sensor streams & rapid staging |
| **`-m balanced`** *(default)* | `Depth 1..2` · `Top-2` Diverse Collector `16-KiB` Lookahead | Up to `16x` | Multi-Core + 15% OS RAM Reserve Guard | Everyday workstation & server compression across mixed workloads |
| **`-m max`** | `Depth 1..8` · `Top-3` Diverse Collector `32-KiB` Lookahead + `COL_06_LDR22` + `256-KiB LZP` | Up to `64x` | Multi-Core + L3-Cache & Adaptive RAM Guard | Deep archival storage of codebases, datasets, documents & weights |
| **`-m competition`** | Full Engine + Exhaustive Rollout Verification | `64x` | Deterministic Single-Core (`--single-core`) | Reference reproducibility & single-thread benchmark runs |

---

## Key Architectural Pillars (`v2.1.0-beta`)

* **Autonomous 3D Tetrahedron Pyramid AI Controller (`commands/shark_ai_brain.py`, `SBW2 v4` / `PRV1`):**
  * **Zero File-Extension Rules (`S00..S35` Signal Physics):** Instead of hardcoded extension heuristics (`if .txt ... else if .dll ...`), the C99 sensor engine extracts a **36-feature pure-integer geometry & signal-physics vector (`S00..S35`)** ($H_0..H_8$ entropy, 2nd-order curvature, `IEEE-754` float lane structure, `E8/E9` call density, dominant stride, and a 4-element causal `Z4` cross-chunk baton memory) to perceive data structure directly.
  * **4-Instance Tetrahedron Pyramid (`KI_NEG`, `KI_POS`, `KI_NEU` + `KI_APEX`):** Three specialized `Q16` integer `MLP` experts (`36 → 64 ReLU → 162`, `407 KB` L2-cache resident) evaluate negative-curvature waves/tensors (`KI_NEG`), positive-structure text/code/binaries (`KI_POS`), and mixed boundary streams (`KI_NEU`), while the **`KI_APEX` conductor** synthesizes a deterministic ranking across all **162 canonical `(CoreClass, Collector, Operator, Scale)` actions**.
  * **Autonomous Pipeline Composition (`SP20` Rollout Depth `1..8` & Diverse Lookahead):** Evaluates the Top-2 (`-m balanced`, `16 KiB`) or Top-3 (`-m max`, `32 KiB`) **distinct entropy collectors (`COL_00..COL_06`)**, autonomously chains up to 8 bijective 32-KiB L1 operators (`OP_00..OP_22`) when residual structure remains, encodes the exact recipe inside self-describing **`SP20` frames**, and enforces a strict MDL veto (`COL_00_RAW_BYPASS` whenever size cannot shrink).
  * **Cryptographic `PRV1` Seal:** Every weight matrix (`commands/shark_brain_ffac90e6a48ad1e2.bin`) is authenticated by a **`PRV1` Counter-Proof Manifest & `SHA-512` signature** (`enshark_cli.exe -bi`).
* **32-KiB L1-Cache Bijective Pipeline & 7 Native C99 Entropy Collectors (`dll/shark_math.c`, `dll/shark_worker.c`):**
  * **`shark_math.dll`:** Executes **23 bijective pure-integer operators (`OP_00..OP_22`)** inside L1-cache-sized 32-KiB tiles (`CURV1/2`, `E8E9`, `FP32`, `GRAY3`, `HAAR`, `SIMPLEX2D`, `TETRA3D`, `HELIX3D`, `BITPLANE`, `NIBBLE`, `AFFINE`, `MTF256`, `PRIME251`, `PHASE4`, `HOLOSPLIT`), guaranteeing bit-exact invertibility ($\Phi^{-1}(\Phi(X)) = X$).
  * **`shark_worker.dll`:** Hosts all **7 self-contained C99 entropy collectors (`COL_00..COL_06`)**: `COL_00` Raw Bypass, `COL_01` 17-Expert Context-`rANS` (up to `256-KiB` LZP), `COL_02` Pyramid-LZ, `COL_03` `G11` Word/XML-Tag & 2D-Digit Sonar, `COL_04` `G7` 32-KiB Prefix-Doubling BWT+MTF+Ctx2-`rANS`, `COL_05` `B1` Vortex Wave-Cascade (`IEEE-754` `ROL1`), and `COL_06` `G10` 22-Expert `LDR22` Mixer (`--mode max`).
* **Phase-Free Gear-Hash CDC Deduplicator & Native Win32 Console TUI (`dll/shark_deduplicate.c`, `cli/enshark_cli.c`):**
  * **`shark_deduplicate.dll`:** Scans incoming streams using a 32-byte phase-free rolling Gear-Hash with an 8-way linear-probing hash table (`HtSlot`) and 64-bit word bidirectional match expansion (`60+ MB/s` throughput).
  * **`cli/enshark_cli.exe`:** Dedicated 78-column Win32 `ScreenBuffer` TUI host (`WriteConsoleOutputCharacterA` over Named Shared Memory) preventing scroll/wrap corruption during live multi-core progress and memory telemetry.
* **16-Byte Aligned `ELND` / `ENSH v1` Directory Bundler & Post-Quantum-Safe Vault (`dll/shark_vault.c`):**
  * Recursive directory bundling with `SHA-512` integrity verification, optional **Argon2id + `XChaCha20-Poly1305` `AEAD`** (*Authenticated Encryption with Associated Data*, `-e`, BSI Password Policy), and **64-byte `HMAC-SHA512`** origin authentication (`--key-file`).

---


## Installation & Quick Start

```bash
pip install -r requirements.txt
python commands/shark_pack.py --self-test
```

### CLI Usage Examples

```bash
# Compress a file using the default C99 multi-core engine (balanced)
enshark_cli.exe -c document.xml

# Compress at maximum depth (-m max: 64x scale, 256-KiB LZP & LDR22)
enshark_cli.exe -c enwik9 -m max -u -f

# Compress and encrypt an archive with Argon2id + XChaCha20-Poly1305 (BSI Password Policy)
enshark_cli.exe -c confidential.csv -e

# Compress using Ultra-Fast Mode (-m fast: 60+ MB/s throughput)
enshark_cli.exe -c sensor_stream.dat -m fast

# Compress an entire directory tree into a verified .elp8 archive
enshark_cli.exe -c ./my_project_folder -o project_backup.elp8

# Extract and SHA-512 verify an .elp8 archive bit-exact
enshark_cli.exe -x archive.elp8

# Inspect the sealed PRV1 Counter-Proof & SHA-512 signature of the loaded AI Brain
enshark_cli.exe -bi
```
---


## Repository Structure

* **Root Directory** — Sealed 7-collector neural weight matrix (`shark_brain_ffac90e6a48ad1e2.bin`), `REF_INDEX.md`, `SBW1_OFFICIAL_FINGERPRINTS.md`, `LICENSE`, `NOTICE.md`, `NOTICE_DE.md`, `CONTRIBUTING.md`, `DEDICATION.md`, and `requirements.txt`.
* `cli/` — Native Win32 Console ScreenBuffer TUI host (`enshark_cli.c`, `enshark_cli.exe`, `build_cli.bat`).
* `commands/` — Core Python engine & CLI (`shark_pack.py`, `shark_engine.py`, `shark_ai_brain.py`, `shark_config.py`, `shark_telemetry.py`, `shark_controlling.py`, `shark_logger.py`, `shark_errors.py`, `shark_format_radar.py`).
* `dll/` — Centralized self-contained C99 native sources (`.c`), headers (`shark_rans.h`), and prebuilt Windows `.dll` binaries (`shark_math.dll`, `shark_worker.dll`, `shark_deduplicate.dll`, `shark_vault.dll`).
* `forge/` — Offline corpus job builder, pure-integer math rules, 8-domain GoldGate validator & deterministic `Q16` `MLP` trainer (`shark_ai_config.py`, `shark_ai_math_rules.py`, `shark_ai_train_engine.py`, `shark_job_builder.py`).
* `gui/` — Desktop GUI frontend (`enshark_gui.py`, `shark_ui.py`).
* `lang/` — Modular UTF-8 localization packs (`de.lng`, `en.lng`).
* `docs/rfc/draft-heilos-eulno-elp8-00.xml` — Official IETF Internet-Draft specification (`RFCXML v3`) for the `.elp8` container format.
* `docs/manual/` — Bilingual Functional Reference (`ENSHARK_FUNCTIONAL_REFERENCE_EN.md`, `ENSHARK_FUNKTIONSREFERENZ_DE.md`), AI Brain Specifications (`ENSHARK_SPEC_AI_BRAIN_EN.md`, `ENSHARK_SPEC_AI_BRAIN_DE.md`), and visual diagrams (`images/`).

---


## Glossary & Key Abbreviations

| Term / Acronym | Full Name | Role in **enshark** (`v2.1.0-beta`) |
| :--- | :--- | :--- |
| **`ELP8`** | *8-Partition Binary Container* | Big-Endian binary archive format (`.elp8`) with 88B / 152B master header and `SHA-512` anchor. |
| **`ELND` / `ENSH v1`** | *Enshark Directory Stream* | 16-byte aligned streaming directory format supporting `SHA-512` integrity verification and multi-file bundling. |
| **`SP20`** | *Stream Pipeline v2.0 Frame* | Self-describing chunk frame header (`b"SP20" + n_ops + col_id + ops`) enabling multi-step bijective chains. |
| **`PRV1`** | *Pyramid Proof Verification v1* | Sealed `SHA-512`-authenticated binary weight & 8-Domain GoldGate certificate (`shark_brain_ffac90e6a48ad1e2.bin`). |
| **`OP_00`–`OP_22`** | *Bijective 32-KiB L1 Operators* | 23 invertible pure-integer ($\mathbb{Z}$) transformations (`CURV1/2`, `E8E9`, `FP32`, `GRAY3`, `TETRA3D`, `BITPLANE`, `MTF256`, `HOLOSPLIT`, etc.). |
| **`COL_00`–`COL_06`** | *Fundamental Entropy Collectors* | 7 native C99 backends (`RAW_BYPASS`, `TEXT_RANS_CTX`, `BINARY_PYRLZ`, `WORD_SONAR`, `BWT_CONTEXT`, `VORTEX_WAVE`, `LDR22_MAX`). |
| **`CDC` Deduplicator** | *Gear-Hash Anchor Scanner* | Phase-free 32-byte rolling-hash deduplication scout (`dll/shark_deduplicate.dll`) with 64-bit word match expansion. |
| **`MDL`** | *Minimum Description Length* | Deterministic selection rule choosing the candidate representation with the lowest exact encoded byte cost. |
| **`rANS-256`** | *range Asymmetric Numeral Systems* | Patent-free 256-symbol integer entropy coder ($M=4096, L=65536$) with canonical frequency normalization. |
| **`FWHT`** | *Fast Walsh-Hadamard Transform* | Orthogonal integer transform ($\pm 1$ additions/subtractions only, zero floats) used in `COL_03_WORD_SONAR`. |
| **`LDR`** | *Log-Depth Rank* | Compact bit-depth rank encoding (`5/8/10-bit`) paired with the 22-expert neural mixer in `COL_06_LDR22_MAX`. |
| **`AEAD`** | *Authenticated Encryption with Associated Data* | `Argon2id` + `XChaCha20-Poly1305` `secretstream` encryption (`-e`) guaranteeing confidentiality and tamper detection. |

---


## Citation & Official Identifiers

* **Zenodo Archive DOI:** [`10.5281/zenodo.24521151`](https://doi.org/10.5281/zenodo.24521151)
* **IETF Specification Draft:** `draft-heilos-eulno-elp8-00` (*The ELP8 Container Format for Geometric Wheel-8 Compression, Hash-Anchored Self-Alignment, and Multi-Gear Streaming*)
* **Project Website:** [https://eulno.org](https://eulno.org)

---


## Author, Support & Licensing

* **Author:** Robin Heilos (`McCalm`) — [Hugging Face](https://huggingface.co/mccalm/eulno-compression-suite) | [GitHub](https://github.com/mccalm/eulno-compression-suite) | [eulno.org](https://eulno.org)
* **Technical Support & Bug Reports:** Please use the **Community Tab (Discussions)** on [Hugging Face](https://huggingface.co/mccalm/eulno-compression-suite/discussions) or **Issues** on [GitHub](https://github.com/mccalm/eulno-compression-suite/issues). *No individual email support is provided for community releases.*
* **Open-Source License:** **GNU Affero General Public License v3.0 (GNU AGPLv3)** — Free to use, study, modify, and distribute under strict copyleft terms, including network/cloud/SaaS source disclosure (Section 13). See `LICENSE` and `NOTICE.md`.
* **Commercial Enterprise Licensing (Proprietary / Closed-Source Use):** `mccalm@outlook.de`

