
# enshark (.esk) — CLI Telemetry & Status Output Guide

**Project:** enshark (`v2.2.0-beta`) — Deterministic Integer & Neural Compression Engine  
**Author:** Robin Heilos (McCalm)  
**License:** GNU AGPLv3 / Commercial Enterprise  

This guide explains every section of the console and TUI telemetry output produced by `enshark` (`enshark_cli.exe` and `shark_pack.py`) in clear, accessible language — written for end users, developers, and system auditors alike.

---

## 1. Startup Header (System & Resource Overview)

At the start of every compression or extraction task, `enshark` renders a strict 78-column status block displaying all active hardware, security, and AI parameters:

    ==============================================================================
     enshark v2.2.0-beta (.esk)  | License: GNU AGPLv3 / Commercial Enterprise
    ==============================================================================
     Timestamp         : Thu 2026-12-31 11:21:30
     Task              : Compress Directory
     Engine/Cores      : BALANCED (16x) | 16/16 Phys (32 Thr)
     CPU Cache         : L1: 32 KB/core | L2: 1.0 MB/core | L3: 128.0 MB
     AI-Binary         : SBW2 v4 [OFFICIAL] | b21688e3.. | 20,334 Samples
     Memory Pool       : 15.73/26.45 GB (59%) | Cores: 1/16 | OS: 4.7 GB
     Source            : d:\test\Testing
     Output            : d:\test\Testing.esk
     Current File      : (7372/7388) TaxOffice/TaxOffice2026/wstyle_base26.rcc 😉
    ==============================================================================


### Field Reference

| Field | Description |
| :--- | :--- |
| **`Timestamp`** | Exact start date and time of the operation (weekday, date, time). |
| **`Task`** | Active operation mode: `Compress File` (single file), `Compress Directory` (recursive directory bundling & compression), or `Extract & Verify Archive` (decompression with SHA-512 verification). |
| **`Engine/Cores`** | Displays the selected compression profile (`FAST`, `BALANCED`, `MAX`, `COMPETITION`), internal search/parallelism scale `(16x)`, utilized physical CPU cores (`16/16 Phys`), and available logical threads (`32 Thr`). |
| **`CPU Cache`** | Detected L1, L2, and L3 processor cache sizes. `enshark` automatically aligns block and dictionary sizes to keep hot working sets inside fast CPU caches. |
| **`AI-Binary`** | Status of the neural routing weights (**S**hark **B**rain **W**eights v2): `[OFFICIAL]` = officially signed, SHA-512 verified model (`[CUSTOM -u]` for user-trained weights); `b21688e3..` = truncated SHA-512 tamper-detection fingerprint; `20,334 Samples` = number of training patterns embedded in the model. |
| **`Memory Pool`** | Real-time RAM governor: `15.73/26.45 GB (59%)` = currently allocated RAM vs. enshark pool limit; `Cores: 1/16` = actively computing C99 worker cores; `OS: 4.7 GB` = reserved safety headroom for the operating system to prevent paging. |
| **`Source` / `Output`** | Input and output paths. Long directory paths are abbreviated (`Folder...\filename.ext`) while always preserving the complete filename. |
| **`Current File` / `Current Plan`** | In live TUI mode (`enshark_cli.exe`), shows the file currently being processed. In plain console mode (`python shark_pack.py`), displays `Current Plan` describing the active execution phase. |

---

## 2. Live Progress Line (Ticker)

During execution, the bottom status line refreshes every 0.5 seconds in a fixed-column 78-character layout (preventing column jitter or truncation):

    [COMPRESS]  26.9% (36...35/830) | 887.3s |  17.32 MB/s | 16/16c | C5:Mix-32K

* **`[COMPRESS]` / `[EXTRACT]`**: Indicates whether the engine is compressing or extracting.
* **`26.9%`**: Weighted overall progress across all stages (accounting for both directory preparation and varying per-chunk compute weights).
* **`(36...35/830)`**: `36` = chunk index currently being processed; `...` = 4-beat activity indicator (` ` → `.` → `..` → `...`); `35/830` = completed chunks out of 830 total chunks. *(During directory bundling, displays e.g. `6401f...` or `scanning...` in a fixed 11-character field.)*
* **`887.3s`**: Elapsed wall-clock time in seconds.
* **`17.32 MB/s`**: Real measured end-to-end throughput (processed uncompressed bytes divided by elapsed time).
* **`16/16c`**: Active C99 worker cores vs. allocated core budget.
* **`C5:Mix-32K` / `Prepare File` / `Restore File`**: Compact tag of the currently dominant compression specialist (`C0:RawBypass` .. `C5:Mix-32K`) or active processing stage.

---

## 3. Completion Telemetry (Results & AI Summary)

Upon completion, `enshark` outputs the full compression, performance, and AI routing report:

    Status            : Archive created successfully : PASS
    Original size     : 16,110,049,969 Bytes
    ESK size          : 7,438,718,485 Bytes (46.17% | Saved: +53.83%)
    Total time        : 1734.92 s (8.86 MB/s)
    Total time        : 1734.92 s (8.86 MB/s)
    Winning Cores     : [RawBypass] CORE_00_RAW_ENTROPY    x361 (RAW_BYPASS)
                        [Bin-PyrLZ] CORE_02_BINARY         x157 (IDENT+PYRLZ)
                        [Mix-32K  ] CORE_05_MIXDATA        x120 (IDENT+RANS)
                        [Text-rANS] CORE_01_TEXT           x106 (IDENT+RANS)
                        [Mix-32K  ] CORE_05_MIXDATA        x39 (IDENT+LDR22)
                        [Helix-Str] CORE_04_STRUCT         x22 (IDENT+PYRLZ)
                        [Mix-32K  ] CORE_05_MIXDATA        x11 (E8E9+LDR22)
                        [Mix-32K  ] CORE_05_MIXDATA        x4 (E8E9+E8E9+LDR22)
                        [Tensor-3D] CORE_03_TENSOR         x3 (IDENT+PYRLZ)
                        [Mix-32K  ] CORE_05_MIXDATA        x3 (E8E9+RANS)
                        [Tensor-3D] CORE_03_TENSOR         x1 (GRAY3+PYRLZ)
                        [Bin-PyrLZ] CORE_02_BINARY         x1 (E8E9+PYRLZ)
                        [Text-rANS] CORE_01_TEXT           x1 (E8E9+RANS)
                        [Mix-32K  ] CORE_05_MIXDATA        x1 (HELIX3D+RANS)
    AI Brain Cortex   : S=56.5% | L=100.0% | R=0.0% | 469/830 | Anchor: 0
    Wheel-8 Anchor    : S0 = Sector 2 | Chunks: 830 | SHA-512 Verified


### 3.1 Size and Timing Metrics
* **`Original size`**: Exact byte size of the uncompressed input data.
* **`ESK size`**: Resulting `.esk` archive size in bytes, followed by remaining size percentage (`46.17%`) and net space saved (`Saved: +53.83%`).
* **`Total time`**: Total wall-clock duration from start to verified completion, including average end-to-end throughput (`8.86 MB/s`).

### 3.2 `Winning Cores` / `Champion Core` (The 6 Core Classes & Pipelines)
Without `-p` (`--protocol`), `Champion Core` displays the most frequent pipeline; with `-p`, `Winning Cores` lists every selected pipeline ordered by chunk count (`x361`, `x157`, etc.):

| Core Class | Short Tag | Specialization |
| :--- | :--- | :--- |
| **`CORE_00_RAW_ENTROPY`** | `[RawBypass]` | Already compressed or encrypted payloads (e.g. ZIP, JPG, MP4). Passed through verbatim without wasting CPU cycles (`RAW_BYPASS`). |
| **`CORE_01_TEXT`** | `[Text-rANS]` | Source code, JSON, XML, logs, HTML, and natural language text. |
| **`CORE_02_BINARY`** | `[Bin-PyrLZ]` | Executables (`.exe`, `.dll`), databases, and general binary streams. |
| **`CORE_03_TENSOR`** | `[Tensor-3D]` | Audio waveforms (`.wav`), raw imagery, 3D geometries, and multidimensional sensor/AI data. |
| **`CORE_04_STRUCT`** | `[Helix-Str]` | Tables, CSV files, and fixed-stride structured records. |
| **`CORE_05_MIXDATA`** | `[Mix-32K]` | Mixed containers and heterogeneous data chunks. |

#### Pipeline Notation in Parentheses, e.g. `(E8E9+LDR22)`
1. **Pre-Filter / Operator (before `+`):** Transforms data into a more compressible representation: `IDENT` = Identity (unmodified), `E8E9` = x86/x64 relative branch-address filter for `.exe`/`.dll`, `GRAY3` = color-channel decorrelation for 24-bit images, `HELIX3D` = multidimensional delta/geometry filter for tensor and audio streams.
2. **Entropy Coder / Collector (after `+`):** Losslessly compresses the conditioned stream: `PYRLZ` = multi-stage dictionary LZ coder, `RANS` = context-modeled Asymmetric Numeral Systems (`rANS`), `LDR22` = deep-context range coder.

### 3.3 `AI Brain Cortex` & `Wheel-8 Anchor`
* **`S` (Steer / Autonomy Rate):** Percentage of chunks routed directly by the AI (`469/830` chunks; the remaining 361 were incompressible `RAW_BYPASS` chunks).
* **`L` (Learn / Accuracy Rate):** Prediction hit rate of the AI (`100.0%` means every AI-selected pipeline achieved optimal compression).
* **`R` (Reset / Fallback Rate):** Percentage of chunks requiring classical trial search (`0.0%` = zero fallbacks needed).
* **`Anchor`:** Number of safety anchor resets triggered during execution (`0` = fully stable run).
* **`Wheel-8 Anchor`**: Starting sector (`S0`) of the deterministic 8-sector rotation anchor, total chunk count (`Chunks: 830`), and cryptographic container integrity confirmation (`SHA-512 Verified`).

---

## 4. 5-Point Integrity Verification (`[1/5]` to `[5/5]`)

    [1/5] RFC 88B Container & Big-Endian Framing     : PASS
    [2/5] Vault & Cryptographic Integrity            : PASS (RFC Standard Plain)
    [3/5] --mode balanced (Scale 16x | 16 Cores)     : PASS (14 active pipelines)
    [4/5] Boundary & Size Invariant                  : PASS (16,110,049,969 B | 0B)
    [5/5] Directory ENSH v1 Archive (7398 entries)   : PASS

1. **`[1/5]` Container & Framing:** Verifies the 88-byte (or 152-byte) RFC header and big-endian chunk framing.
2. **`[2/5]` Vault & Cryptographic Integrity:** Confirms the active protection mode (`RFC Standard Plain`, `HMAC-SHA512`, or `XChaCha20-Poly1305` with `Argon2id` key derivation).
3. **`[3/5]` Mode & Parallelism:** Confirms adherence to the requested `--mode`, core scaling, and active pipeline count (`14 active pipelines`).
4. **`[4/5]` Boundary & Size Invariant:** Guarantees exact byte-length preservation (`Original size == Restored size`, including `0-byte` files).
5. **`[5/5]` Stream / Directory Invariant:** Confirms single-file atomic SHA-512 streaming (`Single-File Atomic Stream + SHA-512`) or complete restoration of all directory entries, subdirectories, and timestamps (`Directory ENSH v1 Archive`).

