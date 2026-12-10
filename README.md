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


# EULNO Shark (`.elp8`) — Deterministic 13-Gear + Vortex Integer & Neural Compression Engine (`v1.4.2-beta`)

**Quick Links:** [🌐 Project Website (eulno.org)](https://eulno.org) · [📖 User Guide & Functional Reference (DE)](docs/manual/EULNO_Funktionsreferenz_DE.md) · [📄 IETF RFC Draft (`draft-heilos-eulno-elp8-00`)](docs/rfc/draft-heilos-eulno-elp8-00.xml) · [🏛️ Zenodo DOI (`10.5281/zenodo.24521151`)](https://doi.org)

**Release Notice (`v1.4.2-beta` — Gear 12 Pyramid Mixer, 16B-Aligned ELND v3 Directory Bundler & Thread-Safe Multi-Core Engine):** This release expands the deterministic Minimum Description Length (`MDL`) transmission to **13 specialized mathematical & neural gears (`G0..G12`) plus `B1_SHARK_VORTEX`**, introducing **`G12_EZF2_RESONATOR` (`dll/eulno_shark_pyramid_mixer.c` / `.dll`)** — a pure-integer **Triple-Pyramid VIP-Shadow & 14-Bit L3-Cached 2-Context Bit-Mixer** with 16-byte aligned 21-bit Long-Term Memory and State-12 entropy coding — alongside the **16-Byte Aligned ELND v3 Directory Bundler** (deterministic `SHA-512` duplicate deduplication `ENTRY_REF`, embedded sub-file slicing `ENTRY_SLICE`, and bijective 2nd-order PCM prediction `ENTRY_WAV_D2`). In real-world directory benchmarks (**15.0 GB / 7,392 mixed documents, DLLs, and libraries**), `v1.4.2-beta` in default `--mode balanced` reduces the corpus by **`+51.82%` (`16,110,080,922 B` -> `7,761,702,827 B` / `7.22 GiB`)** at **`32.15 MB/s`** pack and **`53.99 MB/s`** extract with bit-identical `SHA-512` verification.

Every `.elp8` container enforces **bit-exact data integrity** via an RFC-compliant tiered master header (**88 bytes** with SHA-512, or **152 bytes** with Bit-3 Origin Authentication Tag) where the cryptographic Anchor Hash simultaneously seeds deterministic wheel alignment (`S₀ = uint64(H₀[0..7]) mod 8`) and verifies reconstruction in constant time.


---


## Key Features (`v1.4.2-beta`)

* **Centralized C99 Native Core (`dll/`) + Thread-Safe Multi-Core Extraction (`0 VRAM`, `0 Float`):**
  * All compression gears (`G1`–`G12`) and booster `B1_SHARK_VORTEX` ship as standalone C99 source modules (`.c`), canonical headers (`eulno_rans.h`, `eulno_shark_gears.h`), and prebuilt Windows `.dll` binaries — directly linkable from C/C++ or external GUIs without starting Python.
  * On Linux, macOS, and Hugging Face Spaces, `load_canonical_c99_lib()` automatically compiles missing shared libraries via `gcc` on first run, while retaining a **100% bit-identical Pure-Python fallback** if no C compiler is present.
  * **Thread-Safe Multi-Core Encode & Decode:** `enwik9` (1,000,000,000 B) compresses in `--mode balanced` at **`9.75 MB/s`** (`97.79 s` -> `209,552,561 B`) and in `--mode max` at **`6.68 MB/s`** (`142.84 s` -> `203,619,692 B`), restoring bit-identically with full `SHA-512` verification across parallel C99 worker arenas.
* **16-Byte Aligned ELND v3 Streaming Directory Bundler (`eulno_pack.py`):**
  * Bundles arbitrary directory trees recursively with **content-aware scouting** (`DDS` GPU textures, `RIFF/WAVE` PCM audio, 3D meshes, markup/text, binary executables).
  * Eliminates redundant files via **deterministic `SHA-512` reference pointers (`ENTRY_REF`)**, detects embedded sub-files (`ENTRY_SLICE`), applies **bijective 2nd-order PCM delta prediction (`ENTRY_WAV_D2`)**, and enforces **strict 16-byte payload alignment** so downstream SIMD and stride predictors (`G12`, `B1`) lock onto natural structural boundaries.
  * Live `[PREPARE ]` and `[RESTORE ]` progress telemetry with `O_NOFOLLOW`, path-traversal protection (`os.path.commonpath`), and symlink-escape guards.
* **13-Gear MDL Automatic Transmission (`G0..G12`) + `B1_SHARK_VORTEX`:**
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
  * **Gear 12 (`G11_SHARK_RESONATOR` + `SHARK_SONAR`, C99):** Thread-safe 32,796-entry multilingual word/markup vault, adaptive 1-bit space switch, 256-slot local page cache, 2-slot 8-KiB LZP, 64D Fast Walsh-Hadamard Transform (`FWHT`) state resonator, and dynamic C-ABI coupling with **`SHARK_SONAR`** (2D column × digit-position numeric raster predictor).
  * **Gear 13 (`G12_EZF2_RESONATOR` — `eulno_shark_pyramid_mixer.dll`, C99):** Pure-integer Triple-Pyramid LZ/Context resonator combining a **512-slot VIP-LFU shadow cache**, near-window hash chain, **21-bit 16B-aligned Long-Term Memory**, a **156-entry universal x64/PE/DLL & XML world dictionary**, **State-12 bit coding**, and a **14-bit L3-cached 2-context integer bit-mixer** (spatial neighborhood + 2D stride upper row).
  * **Booster (`B1_SHARK_VORTEX`, C99):** Auto-stride 4-lane helix & multi-order wave predictor (`S ∈ {1, 2, 3, 4}` covering 1-byte waveforms, `FP16`, `RGB24`, and `FP32` neural network tensors) with integer stride ranking and Order-0 + Delta-1 coincidence IDLE guard.
* **Unified Operating Profiles (`fast`, `balanced`, `max`):**
  * **`fast` (`-m fast`):** Ultra-fast native C99 multi-core routing across `G0..G7` (`58.16 MB/s` on `enwik8`).
  * **`balanced` (`-m balanced`, default):** Full multi-core MDL routing across `G0..G8 + G12 Pyramid Mixer` (`Scale 16x`) with dynamic RAM/CPU scaling.
  * **`max` (`-m max`):** Maximum-depth MDL routing across `G0..G8 + G11 Resonator + G12 Pyramid Mixer + 2D-Sonar + B1_SHARK_VORTEX` at up to `64x` table scale with L3-cache & adaptive 75% RAM guard.
* **RFC-Compliant Streaming Container (`draft-heilos-eulno-elp8-00`) & Vault Security:**
  * Optional post-quantum-safe encryption (`-e / --encrypt`) using **Argon2id** key derivation (with BSI Password Policy enforcement) and **`O(1)`-RAM `XChaCha20-Poly1305` secretstream** (`Compress-then-Encrypt`).
  * Optional **64-byte HMAC-SHA512 Origin Authentication Tag** (`--key-file`, Flag Bit 3).
  * Full-lifecycle hardening: `O_NOFOLLOW` descriptor locking, bounded decompression (`64 MiB` chunk ceiling), path-traversal & symlink-escape protection, overwrite protection (requires `-f`), and atomic quarantine promotion (`os.replace`).


---


## Installation & Quick Start

    pip install -r requirements.txt
    python eulno_pack.py --self-test --debug


### CLI Usage Examples

    # Compress a file using the default C99 multi-core MDL engine (balanced: G0..G8 + G12 Pyramid Mixer)
    python eulno_pack.py -c document.xml

    # Compress at maximum depth (-m max: G0..G8 + G11 Resonator + G12 Pyramid Mixer + B1 Vortex)
    python eulno_pack.py -c enwik9 -m max -f

    # Compress and encrypt an archive with Argon2id + XChaCha20-Poly1305 (BSI Password Policy)
    python eulno_pack.py -c confidential.csv -e

    # Compress using Ultra-Fast Mode (-m fast: C99 Gears G0..G7)
    python eulno_pack.py -c sensor_stream.dat -m fast

    # Compress an entire directory tree with 16B-aligned ELND v3 deduplication & slicing
    python eulno_pack.py -c ./my_project_folder -o project_backup.elp8

    # Extract and SHA-512 verify an .elp8 archive bit-exact (Multi-Thread C99)
    python eulno_pack.py -x archive.elp8


---


## Verified Multi-Domain Performance (`v1.4.2-beta` — Native C99 Engine)

All benchmarks below were executed directly via the standard multi-core CLI (`python eulno_pack.py -c <source>`) on a 16-core/32-thread desktop workstation at default OS process priority without pre-training, GPU VRAM, or floating-point arithmetic. Unlike single-algorithm archivers that apply one fixed model to every file, **EULNO Shark** evaluates each chunk across **13 specialized mathematical & neural gears (`G0..G12`) plus `B1_SHARK_VORTEX`** and selects the exact Minimum Description Length (`MDL`) winner with bit-identical `SHA-512` verification:


### Reproducible Multi-Core Benchmark Matrix (`v1.4.2-beta` C99)

| Dataset / Workload | Original Size | Profile & Winning Engine(s) | ELP8 Output Size | Ratio (Saved) | Pack Time (Speed) | Extract Time (Speed) | Integrity |
| :--- | :---: | :--- | :---: | :---: | :---: | :---: | :---: |
| **15.0 GB Mixed Office, DLL & Library Corpus** *(7,392 files, 326 dirs)* | 16,110,080,922 B *(ELND: 13.52 GB)* | `--mode balanced` (`G12_EZF2_RESONATOR` x154 + `G0_RAW` x48) | **7,761,702,827 B** *(7.22 GiB)* | **48.18% of raw** (+51.82% saved) | **401.24 s** (32.15 MB/s) | **238.88 s** (53.99 MB/s) | SHA-512 PASS |
| **2.75 GB Mixed Binary & Media Corpus** *(3,663 files)* | 2,754,441,248 B | `--mode balanced` (`G12_EZF2_RESONATOR` + `G0_RAW`) | **1,470,324,683 B** | **53.38%** (+46.62%) | **100.28 s** (26.19 MB/s) | **28.91 s** (90.86 MB/s) | SHA-512 PASS |
| **2.75 GB Mixed Binary & Media Corpus** *(3,663 files)* | 2,754,441,248 B | `--mode max` (`G11_SHARK_RESONATOR` + `G12` + `B1` + `G0`) | **1,455,353,180 B** | **52.84%** (+47.16%) | **1,218.59 s** (2.16 MB/s) | **382.57 s** (6.87 MB/s) | SHA-512 PASS |
| **`enwik9` (Official 1 GB Multilingual XML)** | 1,000,000,000 B | `--mode balanced` (`G8_POCKET_AI_V63` x16) | **209,552,561 B** | **20.96%** (+79.04%) | **97.79 s** (9.75 MB/s) | **154.19 s** (6.19 MB/s) | SHA-512 PASS |
| **`enwik9` (Official 1 GB Multilingual XML)** | 1,000,000,000 B | `--mode max` (`G11_SHARK_RESONATOR` x15) | **203,619,692 B** | **20.36%** (+79.64%) | **142.84 s** (6.68 MB/s) | **221.96 s** (4.30 MB/s) | SHA-512 PASS |
| **`enwik8` (Official 100 MB Multilingual XML)** | 100,000,000 B | `--mode fast` (`G7_BWT_CONTEXT` x16) | **38,914,426 B** | **38.91%** (+61.09%) | **1.64 s** (58.16 MB/s) | — | SHA-512 PASS |
| **`enwik8` (Official 100 MB Multilingual XML)** | 100,000,000 B | `--mode balanced` (`G8_POCKET_AI_V63` x16) | **25,568,985 B** | **25.57%** (+74.43%) | **11.41 s** (8.36 MB/s) | **8.97 s** (10.64 MB/s) | SHA-512 PASS |
| **`enwik8` (Official 100 MB Multilingual XML)** | 100,000,000 B | `--mode max` (`G11_SHARK_RESONATOR` x2) | **23,445,076 B** | **23.45%** (+76.55%) | **72.61 s** (1.31 MB/s) | **58.00 s** (1.64 MB/s) | SHA-512 PASS |
| **`AI Weights (.safetensors)` (FP32 Tensors)** | 66,857,836 B | `--mode max` (`B1_SHARK_VORTEX` `S=4` Helix) | **55,773,315 B** | **83.42%** (+16.58%) | **282.86 s** (0.23 MB/s) | — | SHA-512 PASS |


---


## Repository Structure

* `dll/` — Centralized native C99 engine (`eulno_rans.h`, `eulno_shark_gears.h`), standalone C99 cores (`G1`–`G11`, `2D-Sonar`, `G12` `eulno_shark_pyramid_mixer.c`, and `B1_SHARK_VORTEX`), and prebuilt Windows `.dll` binaries.
* `eulno_pack.py` — Hardened CLI packer/extractor, calibrated ETA estimator, 16B-aligned ELND v3 directory bundler (`ENTRY_REF`, `ENTRY_SLICE`, `ENTRY_WAV_D2`), and 5-stage `--self-test` suite.
* `eulno_beta_engine.py` — RFC-compliant `ELP8` streaming container engine, hardware auto-scaler, thread-safe multi-thread decoder, and 13-gear + Vortex MDL router.
* `eulno_shark_gears/` — Cross-platform `ctypes` loader (`rans_codec.py` with automatic `gcc` compilation + silent Python fallback) and modular gear wrappers (`g1_shark_turbo_zigzag.py` through `g12_ezf2_resonator.py` & `b1_shark_vortex.py`).
* `verify_elp8_hardened.py` — Standalone cryptographic & container integrity verifier for `.elp8` archives.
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


