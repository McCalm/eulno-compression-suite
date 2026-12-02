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
  - ai
  - enwik8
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


# EULNO Shark (`.elp8`) — Deterministic 12-Gear Integer & Neural Compression Engine (`v1.3.1`)

**Quick Links:** [🌐 Project Website (eulno.org)](https://eulno.org) · [📖 User Guide & Functional Reference (DE)](docs/manual/EULNO_Funktionsreferenz_DE.md) · [📄 IETF RFC Draft (`draft-heilos-eulno-elp8-00`)](docs/rfc/draft-heilos-eulno-elp8-00.xml) · [🏛️ Zenodo DOI (`10.5281/zenodo.24521151`)](https://doi.org)

**Release Notice (`v1.3.1` — EULNO Shark):** This release implements the RFC-compliant `.elp8` streaming container (`draft-heilos-eulno-elp8-00`), full-lifecycle TOCTOU/symlink/quarantine hardening, BSI-compliant Argon2id + XChaCha20-Poly1305 encryption (`-e`), adaptive **75% free system-RAM budgeting & L3-cache scaling** (`SHARK_RAM_GUARD`) for multi-GB streams, OS process priority scheduling (`--hardcore` / `--priority`), and the **12-Gear Minimum Description Length (MDL) Automatic Transmission (`G0..G11`)** featuring the native C99 **`G11_SHARK_RESONATOR` (`v7.8.0`)** coupled with **`SHARK_SONAR` (`v1.0.0`, 2D Numeric Raster Predictor)** — running with **0 VRAM and 0 floating-point operations** in the critical prediction and entropy path.

Every `.elp8` container enforces **bit-exact data integrity** via an RFC-compliant tiered master header (**88 bytes** with SHA-512, or **152 bytes** with Bit-3 Origin Authentication Tag) where the cryptographic Anchor Hash simultaneously seeds deterministic wheel alignment (`S₀ = uint64(H₀[0..7]) mod 8`) and verifies reconstruction in constant time.

---

## Key Features (`v1.3.1`)

* **100% Deterministic Integer & C99 Architecture (0 VRAM, 0 Float Drift):**
  * All prediction, transform, and entropy coding stages execute in deterministic integer arithmetic (`0 VRAM`, `0 Float` in the data path), guaranteeing bit-identical cross-platform decompression.
  * Native C99 shared libraries (`eulno_shark_resonator.c` & `eulno_shark_sonar.c`) compile automatically via `gcc` (`-static` on Windows) on first run if prebuilt binaries are not present.
* **12-Gear MDL Automatic Transmission (`G0..G11`):**
  * **Gear  1 (`G0_RAW`):** Dual-entropy pre-filter (`H(X)` and `H(ΔX)`) detects incompressible random/encrypted data with zero payload expansion.
  * **Gear  2 (`G1_TURBO_ZIGZAG`):** Multi-stride difference operator `(Xᵢ − k·Xᵢ₋ₛ + (k−1)·Xᵢ₋₂ₛ) mod 256` with ZigZag sign folding and rANS-256.
  * **Gear  3 (`G2_NIBBLE_TRANSPOSE`):** 4-bit nibble decomposition and 16×64 column matrix transposition with rANS-256.
  * **Gear  4 (`G3_TETRA3D`):** Causal 3D-tetrahedron gradient predictor with hierarchical macro-zero runs (`32`, `512`, `4096`, `32768`) and 20-symbol sparse rANS.
  * **Gear  5 (`G4_BITPLANE_PASCAL`):** 8-layer bit-plane slicing + bitwise XOR edge detection + CTZ-accelerated Pascal `C(64, k)` enumerative coding.
  * **Gear  6 (`G5_MTF_TETRA`):** Move-To-Front recency ranking coupled with 3D-tetrahedron gradient coding.
  * **Gear  7 (`G6_WHEEL8_SPIRAL`):** Counter-rotating modulo-8 wheel phase transform with inward-mirror split anchored at sector `S₀`.
  * **Gear  8 (`G7_BWT_CONTEXT`):** Static `O(1)`-arena 32-KiB Prefix-Doubling Burrows-Wheeler Transform (`BWT`) + `MTF` with 2-state context-rANS.
  * **Gear  9 (`G8_POCKET_AI_V63`):** 17-expert deterministic integer bit-mixer with 4-stage Adaptive Probability Map (APM) cascade.
  * **Gear 10 (`G9_VRAM_CARAVAN`):** Optional 1024-lane GPU VRAM parallel caravan backend (`--use-vram`, strictly opt-in).
  * **Gear 11 (`G10_LOG_DEPTH_COMP`):** Order-12 log-depth context cascade for competition workloads (`-m competition`).
  * **Gear 12 (`G11_SHARK_RESONATOR` + `SHARK_SONAR`):** 32,796-entry multilingual word/markup vault, adaptive 1-bit space switch, 256-slot local page cache, 2-slot 8-KiB LZP, 64D Fast Walsh-Hadamard Transform (`FWHT`) state resonator, and dynamic C-ABI coupling with **`SHARK_SONAR`** (2D column × digit-position numeric raster predictor).
* **Unified Operating Profiles (`fast`, `balanced`, `max`):**
  * **`fast` (`-m fast`):** Ultra-fast multi-core routing across `G0..G7`.
  * **`balanced` (`-m balanced`, default):** Full multi-core MDL routing across `G0..G8` (`Scale 16x`) with dynamic RAM/CPU scaling.
  * **`max` (`-m max`):** Maximum-depth MDL routing across `G0..G8 + G11 Shark + 2D-Sonar` at up to `64x` table scale with L3-cache & adaptive 75% RAM guard.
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
```

### CLI Usage Examples

```bash
# Compress a file using the default multi-core MDL engine (balanced: G0..G8, Scale 16x)
python eulno_pack.py -c document.xml

# Compress at maximum depth (-m max) with elevated OS worker priority (--hardcore)
python eulno_pack.py -c corpus.txt -m max --hardcore -f

# Compress and encrypt an archive with Argon2id + XChaCha20-Poly1305 (BSI Password Policy)
python eulno_pack.py -c confidential.csv -e

# Compress using Ultra-Fast Mode (-m fast: Gears G0..G7)
python eulno_pack.py -c sensor_stream.dat -m fast

# Compress an entire directory tree including empty subdirectories (O(1) RAM)
python eulno_pack.py -c ./my_project_folder -o project_backup.elp8

# Extract and SHA-512 verify an .elp8 archive bit-exact
python eulno_pack.py -x archive.elp8
```

---

## Verified Multi-Domain Performance (`v1.3.1` — Standard Multi-Core CLI Engine)

All benchmarks below were executed directly via the standard multi-core CLI (`python eulno_pack.py -c <file>`) without pre-training, GPU VRAM, or floating-point arithmetic. Unlike single-algorithm archivers that apply one fixed model to every file, **EULNO Shark** evaluates each chunk across **12 specialized mathematical & neural gears (`G0..G11`)** and selects the exact Minimum Description Length (`MDL`) winner with bit-identical `SHA-512` verification:

### Domain & Structural Benchmarks

| Workload & Data Domain | Winning Gear(s) | Verified Result (`SHA-512: PASS`) | Architectural Advantage over Classic Archivers |
| :--- | :--- | :--- | :--- |
| **Full 1 GB Multilingual XML Stream (`enwik9`, `1,000,000,000 B`)** | `G11_SHARK_RESONATOR` | **`19.39%`** (`193,949,364 B`, `1.5516 bpb`, `+80.61%` saved) | Beats standard `.zip` (`322.6 MB`) by **>128 MB** on a 1 GB stream with `0 VRAM`, `0 Float`, and bounded system-RAM footprint |
| **Mixed XML & Multilingual Text (`100 MiB`)** | `G11_SHARK_RESONATOR` | **`22.36%`** (`22,363,875 B`, `+77.64%` saved) | 32,796-entry vault + 64D FWHT resonator + 4-stage APM beats traditional sliding-window archivers (`~32–35%`) by >10 percentage points |
| **Extended Text & Markup Corpus (`300 MiB`)** | `G11_SHARK_RESONATOR` | **`21.59%`** (`67,901,011 B`, `1.7268 bpb`) | Long-range 2-slot LZP + adaptive 1-bit space modeling scales beyond 32-KiB sliding windows |
| **Financial & Accounting CSV (`3,500 rows`)** | `G11` + `SHARK_SONAR` | **`72.1%` 2D digit hits** (`0 B` header overhead) | 2D column × digit-position raster exploits vertical table correlations invisible to 1D byte streams |
| **Structured 3D Voxel & Telemetry Frames** | `G3_TETRA3D` / `G1` | **`>99%` reduction** (`437 B` / `182 B` on `50 KB`) | Causal 3D-gradient & multi-stride `(Xᵢ − k·Xᵢ₋ₛ + (k−1)·Xᵢ₋₂ₛ)` operators capture spatial geometry |
| **Uncompressed PCM Audio (`67.75 MB` WAV)** | `G2_NIBBLE` / `G1` | **`+10.22%` saved** (`842 ms` / `76.7 MB/s` decode) | 4-bit nibble transposition + stride deltas model 16/24-bit sample waveforms natively |
| **Random / Pre-Encrypted Streams** | `G0_RAW` | **`0 B` payload expansion** (`< 0.25 ms` filter) | Dual-entropy pre-filter (`H(X)` & `H(ΔX)`) bypasses incompressible data immediately |

### Reproducible `enwik8` & `enwik9` Multi-Core & Scale Matrix

| Dataset | Original Size | Mode & Scale | Active Cores | ELP8 Output Size | Ratio (Saved) | Time (Speed) | RAM Budget | Integrity |
| :--- | :---: | :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **`enwik8`** | 100,000,000 B | `--mode balanced` (`Scale 16x`) | 16 Cores | 25,244,315 B | **25.24%** (+74.76%) | 20.81 s (4.58 MB/s) | ~5.81 GB | SHA-512 PASS |
| **`enwik8`** | 100,000,000 B | `--mode max` (`Scale 64x`) | 2 Cores | 22,412,604 B | **22.41%** (+77.59%) | 125.50 s (0.76 MB/s) | ~17.28 GB | SHA-512 PASS |
| **`enwik9`** | 1,000,000,000 B | `--mode balanced` (`Scale 16x`) | 16 Cores | 213,061,653 B | **21.31%** (+78.69%) | 206.22 s (4.62 MB/s) | ~5.81 GB | SHA-512 PASS |
| **`enwik9`** | 1,000,000,000 B | `--mode max` (`Scale 4x`, Auto) | 15 Cores | 203,619,692 B | **20.36%** (+79.64%) | 235.44 s (4.05 MB/s) | ~10.96 GB | SHA-512 PASS |
| **`enwik9`** | 1,000,000,000 B | `--mode max` (`Scale 64x`) | 2 Cores | 193,949,364 B | **19.39%** (+80.61%) | 1308.15 s (0.73 MB/s) | ~17.28 GB | SHA-512 PASS |

---

## Repository Structure

* `commands/eulno_pack.py` — Hardened CLI packer/extractor, `O(1)`-RAM directory bundler, and 5-stage `--self-test` suite.
* `commands/eulno_beta_engine.py` — RFC-compliant `ELP8` streaming container engine, hardware auto-scaler, and 12-gear MDL router.
* `commands/eulno_shark_fast_core.c` — Native C99 17-expert bit-mixer core (`v6.3.1`, Gear 8).
* `commands/eulno_shark_resonator.c` — Native C99 Alpha Resonator core (`v7.8.0`: 32,796 vault, 64D FWHT, 4-stage APM, segmented rANS).
* `commands/eulno_shark_sonar.c` — Native C99 2D Numeric & Tabular Raster predictor (`v1.0.0`, 0-byte header causal engine).
* `commands/eulno_shark_gears/` — Modular gear registry (`__init__.py`, `rans_codec.py`, and `g1_shark_turbo_zigzag.py` through `g11_shark_resonator.py`).
* `docs/rfc/draft-heilos-eulno-elp8-00.xml` — Official IETF Internet-Draft specification (RFCXML v3) for the `.elp8` container format.
* `docs/manual/` — Functional Reference & User Guide (`EULNO_Funktionsreferenz_DE.md` & `.pdf` + visual diagrams).
* `LICENSE` — GNU Affero General Public License v3.0 (GNU AGPLv3).
* `NOTICE.md` — Dual-licensing terms, commercial enterprise option, and user safety notices.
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
