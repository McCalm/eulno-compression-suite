---
license: agpl-3.0
license_link: LICENSE

tags:
  - neural-compression
  - lossless-compression
  - data-compression
  - context-mixing
  - entropy-coding
  - text-compression
  - safetensors
  - ai
  - enwik9
  - rans
  - fwht
  - integer-arithmetic
  - c99
  - zero-vram

---

<p align="left">
  <img src="eulno_shark_square.png" alt="EULNO Shark" width="180">
</p>


# EULNO Shark (`.elp8`) — Deterministic 12-Gear + Vortex Integer & Neural Compression Engine (`v1.3.2-beta`)

**Quick Links:** [🌐 Project Website (eulno.org)](https://eulno.org) · [📖 User Guide & Functional Reference (DE)](docs/manual/EULNO_Funktionsreferenz_DE.md) · [📄 IETF RFC Draft (`draft-heilos-eulno-elp8-00`)](docs/rfc/draft-heilos-eulno-elp8-00.xml) · [🏛️ Zenodo DOI (`10.5281/zenodo.24521151`)](https://doi.org)

**Release Notice (`v1.3.2-beta` — EULNO Shark Full C99 Native, Zero-Spawn Extract & Desktop Suite):** This release migrates the entire 12-Gear Minimum Description Length (`MDL`) transmission (`G0..G11`) and the **`B1_SHARK_VORTEX` (`v1.2.0-beta`)** neural/wave booster into a centralized, standalone **C99 native shared-library core (`dll\`)** with a clean C/C++-ABI (`eulno_shark_gears.h`), cross-platform `gcc` auto-build, **zero-spawn multi-threaded GIL-free C99 extraction** (`7.22 MB/s` on 1 GB `enwik9`, `7.68 MB/s` on `enwik8`), and a **100% bit-identical Pure-Python fallback**. Combined with the RFC-compliant `.elp8` streaming container (`draft-heilos-eulno-elp8-00`), BSI-compliant Argon2id + XChaCha20-Poly1305 encryption (`-e`), adaptive 75% free system-RAM budgeting (`SHARK_RAM_GUARD`), and the **Windows Desktop Explorer GUI (`gui\eulno_shark_gui.py`)**, EULNO Shark executes all prediction, transform, and entropy stages in **100% deterministic integer arithmetic (`0 VRAM`, `0 Float` in the core data path)**.

Every `.elp8` container enforces **bit-exact data integrity** via an RFC-compliant tiered master header (**88 bytes** with SHA-512, or **152 bytes** with Bit-3 Origin Authentication Tag) where the cryptographic Anchor Hash simultaneously seeds deterministic wheel alignment (`S₀ = uint64(H₀[0..7]) mod 8`) and verifies reconstruction in constant time.

---


## Key Features (`v1.3.2-beta`)

* **Centralized C99 Native Core (`dll\`) + Zero-Spawn Multi-Thread Extraction (`0 VRAM`, `0 Float`):**
  * All compression gears (`G1`–`G11`) and booster `B1_SHARK_VORTEX` ship as standalone C99 source modules (`.c`), canonical headers (`eulno_rans.h`, `eulno_shark_gears.h`), and prebuilt Windows `.dll` binaries — directly linkable from C/C++ or external GUIs without starting Python.
  * On Linux, macOS, and Hugging Face Spaces, `load_shark_c_gear()` automatically compiles missing shared libraries via `gcc` on first run, while retaining a **100% bit-identical Pure-Python fallback** if no C compiler is present.
  * **Symmetric Multi-Core Encode & Decode:** `enwik9` (1,000,000,000 B) compresses at **`8.70 MB/s`** (`109.60 s`) and extracts with full SHA-512 verification at **`7.22 MB/s`** (`132.04 s`) via GIL-free multi-threaded C99 decoding (`7.68 MB/s` on `enwik8`).
* **Windows Desktop GUI & Explorer Integration (`gui\eulno_shark_gui.py`):**
  * Dark-mode dual-pane file explorer with real-time 12-Gear telemetry (`G0..G11 + B1 Vortex + 2D-Sonar`), entropy bitrate readout (`bit/B`), unprivileged Windows Explorer (`HKCU`) context-menu integration, compact progress window, and automatic discovery of downloadable language packs (`lang\*.lng` from [eulno.org](https://eulno.org)).
* **12-Gear MDL Automatic Transmission (`G0..G11`) + `B1_SHARK_VORTEX` (`v1.2.0-beta`):**
  * **Gear  1 (`G0_RAW`):** Dual-entropy pre-filter (`H(X)` and `H(ΔX)`) detects incompressible random/encrypted data with zero payload expansion.
  * **Gear  2 (`G1_TURBO_ZIGZAG`, C99):** Multi-stride difference operator `(Xᵢ − k·Xᵢ₋ₛ + (k−1)·Xᵢ₋₂ₛ) mod 256` with ZigZag sign folding and canonical `rANS-256`.
  * **Gear  3 (`G2_NIBBLE_TRANSPOSE`, C99):** 4-bit nibble decomposition and 16×64 column matrix transposition with `rANS-256`.
  * **Gear  4 (`G3_TETRA3D`, C99):** Causal 3D-tetrahedron gradient predictor with hierarchical macro-zero runs (`32`, `512`, `4096`, `32768`) and 20-symbol sparse `rANS`.
  * **Gear  5 (`G4_BITPLANE_PASCAL`, C99):** 8-layer bit-plane slicing + bitwise XOR edge detection + CTZ-accelerated Pascal `C(64, k)` enumerative coding.
  * **Gear  6 (`G5_MTF_TETRA`, C99):** Move-To-Front recency ranking coupled with 3D-tetrahedron gradient coding.
  * **Gear  7 (`G6_WHEEL8_SPIRAL`, C99):** Counter-rotating modulo-8 wheel phase transform with inward-mirror split anchored at sector `S₀`.
  * **Gear  8 (`G7_BWT_CONTEXT`, C99):** Static `O(1)`-arena 32-KiB Prefix-Doubling Burrows-Wheeler Transform (`BWT`) + `MTF` with 2-state context-`rANS`.
  * **Gear  9 (`G8_POCKET_AI_V63`, C99):** 17-expert deterministic integer bit-mixer with 4-stage Adaptive Probability Map (APM) cascade.
  * **Gear 10 (`G9_VRAM_CARAVAN`):** Optional 1024-lane GPU VRAM parallel caravan backend (`--use-vram`, strictly opt-in).
  * **Gear 11 (`G10_LOG_DEPTH_COMP`, C99):** Order-12 log-depth context cascade for competition workloads (`-m competition`).
  * **Gear 12 (`G11_SHARK_RESONATOR` + `SHARK_SONAR`, C99):** 32,796-entry multilingual word/markup vault, adaptive 1-bit space switch, 256-slot local page cache, 2-slot 8-KiB LZP, 64D Fast Walsh-Hadamard Transform (`FWHT`) state resonator, and dynamic C-ABI coupling with **`SHARK_SONAR`** (2D column × digit-position numeric raster predictor).
  * **Booster (`B1_SHARK_VORTEX` `v1.2.0-beta`, C99):** Auto-stride 4-lane helix & multi-order wave predictor (`S ∈ {1, 2, 3, 4}` covering 1-byte waveforms, `FP16`, `RGB24`, and `FP32` neural network tensors) with integer stride ranking, Order-0 + Delta-1 coincidence IDLE guard, and C99 overflow hardening.
* **Unified Operating Profiles (`fast`, `balanced`, `max`):**
  * **`fast` (`-m fast`):** Ultra-fast native C99 multi-core routing across `G0..G7`.
  * **`balanced` (`-m balanced`, default):** Full multi-core MDL routing across `G0..G8` (`Scale 16x`) with dynamic RAM/CPU scaling.
  * **`max` (`-m max`):** Maximum-depth MDL routing across `G0..G8 + G11 Shark + 2D-Sonar + B1_SHARK_VORTEX` at up to `64x` table scale with L3-cache & adaptive 75% RAM guard.
* **RFC-Compliant Streaming Container (`draft-heilos-eulno-elp8-00`) & Vault Security:**
  * Optional post-quantum-safe encryption (`-e / --encrypt`) using **Argon2id** key derivation (with BSI Password Policy enforcement) and **`O(1)`-RAM `XChaCha20-Poly1305` secretstream** (`Compress-then-Encrypt`).
  * Optional **64-byte HMAC-SHA512 Origin Authentication Tag** (`--key-file`, Flag Bit 3).
  * Full-lifecycle hardening: `O_NOFOLLOW` descriptor locking, bounded decompression (`64 MiB` chunk ceiling), path-traversal & symlink-escape protection, overwrite protection (requires `-f`), and atomic quarantine promotion (`os.replace`).

---


## Installation & Quick Start

```bash
pip install -r requirements.txt
cd commands
python eulno_pack.py --self-test


### CLI Usage Examples

```bash
# Compress a file using the default C99 multi-core MDL engine (balanced: G0..G8, Scale 16x)
python eulno_pack.py -c document.xml

# Compress at maximum depth (-m max: G0..G8 + G11 Resonator + B1 Vortex) with elevated OS priority
python eulno_pack.py -c model_weights.safetensors -m max --hardcore -f

# Compress and encrypt an archive with Argon2id + XChaCha20-Poly1305 (BSI Password Policy)
python eulno_pack.py -c confidential.csv -e

# Compress using Ultra-Fast Mode (-m fast: C99 Gears G0..G7)
python eulno_pack.py -c sensor_stream.dat -m fast

# Compress an entire directory tree including empty subdirectories (O(1) RAM)
python eulno_pack.py -c ./my_project_folder -o project_backup.elp8

# Extract and SHA-512 verify an .elp8 archive bit-exact (Zero-Spawn Multi-Thread C99)
python eulno_pack.py -x archive.elp8
```

---

## Verified Multi-Domain Performance (`v1.3.2-beta` — Native C99 Engine)

All benchmarks below were executed directly via the standard multi-core CLI (`python eulno_pack.py -c <file>`) at default OS process priority without pre-training, GPU VRAM, or floating-point arithmetic. Unlike single-algorithm archivers that apply one fixed model to every file, **EULNO Shark** evaluates each chunk across **12 specialized mathematical & neural gears (`G0..G11`) plus `B1_SHARK_VORTEX`** and selects the exact Minimum Description Length (`MDL`) winner with bit-identical `SHA-512` verification:

### Domain & Structural Benchmarks

| Workload & Data Domain | Winning Gear(s) | Verified Result (`SHA-512: PASS`) | Architectural Advantage over Classic Archivers |
| :--- | :--- | :--- | :--- |
| **Full 1 GB Multilingual XML Stream (`enwik9`, `1,000,000,000 B`) — Max** | `G11_SHARK_RESONATOR` | **`20.36%`** (`203,619,692 B`, `1.6290 bpb`, **`130.98 s` / `7.28 MB/s`**) | Beats standard `.zip` (`322.6 MB`) by **>119 MB** on a 1 GB stream with `0 VRAM`, `0 Float`, and bounded RAM |
| **Full 1 GB Multilingual XML Stream (`enwik9`, `1,000,000,000 B`) — Balanced** | `G8_POCKET_AI_V63` | **`21.31%`** (`213,061,653 B`, `1.7045 bpb`, **`109.60 s` / `8.70 MB/s` pack**, **`132.04 s` / `7.22 MB/s` extract**) | Native C99 17-expert mixer compresses a full 1 GB stream at **`8.70 MB/s`** and restores bit-identically at **`7.22 MB/s`** (`+78.69%` saved) |
| **100 MB Multilingual XML Stream (`enwik8`, `100,000,000 B`) — Balanced** | `G8_POCKET_AI_V63` | **`25.24%`** (`25,244,315 B`, `2.0195 bpb`, **`11.72 s` / `8.13 MB/s` pack**, **`12.42 s` / `7.68 MB/s` extract**) | Symmetric multi-core C99 encode & zero-spawn decode (`+74.76%` saved) |
| **FP32 AI Model Weights (`.safetensors`, `66,857,836 B`) — Max** | `B1_SHARK_VORTEX` | **`83.42%`** (`55,773,315 B`, **`+16.58%` saved**) | Auto-stride `S=4` 4-lane helix + wave boost exploits IEEE-754 exponent/mantissa lane structure lossless (`+11.08 MB` saved) |
| **FP32 AI Model Weights (`.safetensors`, `66,857,836 B`) — Balanced** | `G8_POCKET_AI_V63` | **`90.53%`** (`60,524,811 B`, **`+9.47%` saved**, **`18.03 s` / `3.54 MB/s`**) | 17-expert integer bit-mixer compresses raw floating-point tensors at **`3.54 MB/s`** without domain pre-training |
| **Extended Text & Markup Corpus (`300 MiB`)** | `G11_SHARK_RESONATOR` | **`21.59%`** (`67,901,011 B`, `1.7268 bpb`) | Long-range 2-slot LZP + adaptive 1-bit space modeling scales beyond 32-KiB sliding windows |
| **Financial & Accounting CSV (`3,500 rows`)** | `G11` + `SHARK_SONAR` | **`72.1%` 2D digit hits** (`0 B` header overhead) | 2D column × digit-position raster exploits vertical table correlations invisible to 1D byte streams |
| **Structured 3D Voxel & Telemetry Frames** | `G3_TETRA3D` / `G1` | **`>99%` reduction** (`437 B` / `182 B` on `50 KB`) | Causal 3D-gradient & multi-stride `(Xᵢ − k·Xᵢ₋ₛ + (k−1)·Xᵢ₋₂ₛ)` operators capture spatial geometry |
| **Uncompressed PCM Audio (`67.75 MB` WAV)** | `G2_NIBBLE` / `G1` | **`+10.22%` saved** (`842 ms` / `76.7 MB/s` decode) | 4-bit nibble transposition + stride deltas model 16/24-bit sample waveforms natively |
| **Random / Pre-Encrypted Streams** | `G0_RAW` | **`0 B` payload expansion** (`< 0.25 ms` filter) | Dual-entropy pre-filter (`H(X)` & `H(ΔX)`) bypasses incompressible data immediately |

---

### Reproducible `enwik8`, `enwik9` & `.safetensors` Multi-Core Matrix (`v1.3.2-beta` C99)

| Dataset / Workload | Original Size | Mode & Engine | Active Cores | ELP8 Output Size | Ratio (Saved) | Pack Time (Speed) | Extract Time (Speed) | Integrity |
| :--- | :---: | :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **`enwik8` (Official 100 MB)** | 100,000,000 B | `--mode balanced` (C99 `Scale 16x`) | 16 Cores | 25,244,315 B | **25.24%** (+74.76%) | **11.72 s** (8.13 MB/s) | **12.42 s** (7.68 MB/s) | SHA-512 PASS |
| **`enwik9` (Official 1 GB)** | 1,000,000,000 B | `--mode balanced` (C99 `Scale 16x`) | 16 Cores | 213,061,653 B | **21.31%** (+78.69%) | **109.60 s** (8.70 MB/s) | **132.04 s** (7.22 MB/s) | SHA-512 PASS |
| **`enwik9` (Official 1 GB)** | 1,000,000,000 B | `--mode max` (C99 `G11 Resonator`) | 15 Cores | 203,619,692 B | **20.36%** (+79.64%) | **130.98 s** (7.28 MB/s) | — | SHA-512 PASS |
| **`AI Weights (.safetensors)`** | 66,857,836 B | `--mode balanced` (C99 `G8 Mixer`) | 11 Cores | 60,524,811 B | **90.53%** (+9.47%) | **18.03 s** (3.54 MB/s) | — | SHA-512 PASS |
| **`AI Weights (.safetensors)`** | 66,857,836 B | `--mode max` (C99 `B1_SHARK_VORTEX`) | 2 Cores | 55,773,315 B | **83.42%** (+16.58%) | **282.86 s** (0.23 MB/s) | — | SHA-512 PASS |

---

## Repository Structure

* `dll/` — Centralized native C99 engine (`eulno_rans.h`, `eulno_shark_gears.h`), standalone C99 cores (`G1`–`G11`, `2D-Sonar`, and `B1_SHARK_VORTEX`), and prebuilt Windows `.dll` binaries.
* `commands/eulno_pack.py` — Hardened CLI packer/extractor, calibrated ETA estimator, `O(1)`-RAM directory bundler, and 5-stage `--self-test` suite.
* `commands/eulno_beta_engine.py` — RFC-compliant `ELP8` streaming container engine, hardware auto-scaler, zero-spawn multi-thread decoder, and 12-gear + Vortex MDL router.
* `commands/eulno_shark_gears/` — Cross-platform `ctypes` loader (`rans_codec.py` with automatic `gcc` compilation + silent Python fallback) and modular gear wrappers (`g1_shark_turbo_zigzag.py` through `g11_shark_resonator.py` & `b1_shark_vortex.py`).
* `gui/` — Windows Desktop Explorer GUI (`eulno_shark_gui.py`), stateless engine bridge (`eulno_shark_api.py`, `eulno_shark_bridge/`), embedded assets (`eulno_shark_assets.py`), and 10-stage integrity audit (`test_gui_integrity.py`).
* `lang/` — Modular UTF-8 localization packs (`de.lng`, `en.lng`; additional language packs available on [eulno.org](https://eulno.org)).
* `docs/rfc/draft-heilos-eulno-elp8-00.xml` — Official IETF Internet-Draft specification (RFCXML v3) for the `.elp8` container format.
* `docs/manual/` — Functional Reference & User Guide (`EULNO_Funktionsreferenz_DE.md` & `.pdf` + visual diagrams).
* `LICENSE` — GNU Affero General Public License v3.0 (GNU AGPLv3) for the Open-Source Core Engine.
* `NOTICE.md` — Dual-licensing terms (AGPLv3 Core Engine / Proprietary Desktop GUI), commercial enterprise option, and user safety notices.
* `CONTRIBUTING.md` — Contributor License Agreement (CLA) for pull requests.
* `requirements.txt` — Minimal Python dependency list (`numpy`, `pynacl`).
* `DEDICATION.md` — Dedication to Leonhard Euler & Emmy Noether.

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


