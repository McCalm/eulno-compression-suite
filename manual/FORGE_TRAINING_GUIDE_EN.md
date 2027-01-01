# enshark (.esk) — AI Forge & Training Telemetry Guide

**Project:** enshark (`v2.2.0-beta`) — Deterministic Integer & Neural Compression Engine  
**Author:** Robin Heilos (McCalm)  
**License:** GNU AGPLv3 / Commercial Enterprise  

This guide explains every section of the console telemetry output produced by the `enshark` AI training pipeline (`forge/shark_job_builder.py` and `forge/shark_ai_train.py`) in clear, accessible language — written for developers, researchers, and system auditors alike.

---

## 1. Corpus Builder & Startup Header

Before training begins, `shark_job_builder.py` scans the configured storage drives (`C:\` and `D:\`) to assemble variable-length 4-step baton chains (`shark_jobs.json`). When `shark_ai_train.py` starts, it renders a 78-column configuration and hardware governance header:

    ==============================================================================
     enshark v2.2.0-beta | SBW2 v4 AI TRAINING FORGE (FP=ffac90e6a48ad1e2)
    ==============================================================================
     Architecture      : 36 Sensors -> 64 ReLU -> 162 Actions (3 Experts + APEX)
     Corpus Catalog    : 22,000 Jobs across 12,916 Variable-Length Baton Chains
     Worker Allocation : 16 Active Workers (>= 50% Cores reserved for User)
     Priority Class    : Windows IDLE_PRIORITY_CLASS (Background Safe)
     Target Brain      : models/shark_brain_ffac90e6a48ad1e2.bin
     Training Policy   : 150 Epochs | Pure-Integer Q16 | Gold Anchor Weight c_w=8
    ==============================================================================

### Field Reference

| Field | Description |
| :--- | :--- |
| **`Architecture`** | Neural topology of the 3D-Tetrahedron Pyramid AI: `36` pure-integer stream sensors (`0 float`), `64` hidden Singing-Bowl ReLU neurons, and `162` composed actions evaluated across three specialist heads (`KI_NEG`, `KI_POS`, `KI_NEU`) fused by `KI_APEX`. |
| **`Corpus Catalog`** | Total number of training slices (`22,000 Jobs`) organized into contiguous multi-chunk sequences (`Baton Chains`) plus synthetic cross-file `MIXED` transitions. |
| **`Worker Allocation`** | Number of parallel C99 measurement threads (`-w`). Defaults to 50% of logical CPU threads so the workstation remains responsive during long runs. |
| **`Priority Class`** | OS process scheduling priority (`IDLE_PRIORITY_CLASS` on Windows) ensuring foreground applications always take precedence over background training. |
| **`Target Brain`** | Output path of the sealed `PRV1` binary weights file paired via its 16-hex SHA-512 architecture fingerprint (`FP=ffac90e6a48ad1e2`). |
| **`Training Policy`** | Number of Q16 training epochs (`150`), deterministic fixed-point math mode, and the retention weight (`c_w = 8`) applied to the 8-Domain Gold reference anchors. |

---

## 2. Live Measurement Rollout Output (`[RUN]` & `[JOB]`)

During corpus measurement, each job prints a `[RUN]` dispatch line followed by a `[JOB]` telemetry summary and its step-by-step operator rollout:

    [RUN  01374/22000] +01374/22000 | J01393 | .txt     ( 131072 B) -> Measuring 6 C99 Collectors...
    [JOB  01374/22000] +01374/22000 | J01393 (Ch 3/3 | BatonE= 347) | TEXT -> C02_SOURCE_CODE | .txt ( 131072 B) | H0=632 H1=805 | D=1 | BestSave=958pm | LA=PASS | 9262ms | ETA 4480:48
     └─ Step 01/01 : IDENT+RANS64                                 | Save=958pm
        └─ Stop-Reason: DirectCollector (IDENT optimal)

### 2.1 Job Header & Baton Chain Telemetry

| Field | Description |
| :--- | :--- |
| **`01374/22000`** | Overall corpus progress (`completed / total jobs`), followed by `+01374/22000` (jobs processed in the current session). |
| **`J01393`** | Unique anonymized job identifier from `shark_jobs.json`. |
| **`(Ch 3/3)`** | Position within the current **Baton Chain** (`chain_pos / chain_len`). `Ch 1/y` starts cold without prior dictionary context; `Ch 2..4/y` inherits the trailing context buffer (`dict_buf`) and Sensor #33 (`dictionary_overlap_permille`) from preceding chunks in the same file. |
| **`BatonE= 347`** | Carried **Baton Energy** (`carried_energy` in permille `0..1000‰`) passed from the previous chunk (`Ch 2/3`) into the current chunk (`Ch 3/3`). `500` = neutral cold start; `< 400` (e.g. `347`) = highly predictable, smooth predecessor stream; `> 700` = turbulent or high-entropy predecessor stream. |
| **`TEXT -> C02_SOURCE_CODE`** | Detected structural domain (`TEXT`, `BINARY`, `TENSOR`, `STRUCT`, `MIXED`, or `RAW_BYPASS`) and target benchmark cluster (`C01..C08`). |
| **`.txt ( 131072 B)`** | Source file extension and exact slice size in bytes (`4 KiB` to `2 MiB`; chain follow-ups `Ch 2..4` start at `64 KiB`). |

### 2.2 Entropy, Depth & Lookahead Metrics

| Metric | Range | Description |
| :--- | :--- | :--- |
| **`H0=632`** | `0..1000‰` | **0th-Order Shannon Entropy** in permille. Measures byte symbol frequency distribution (`0` = constant single byte; `1000` = uniform incompressible noise). Lower values indicate strong symbol skew (such as ASCII text). |
| **`H1=805`** | `0..1000‰` | **1st-Order Conditional Entropy** in permille. Measures how strongly each byte depends on its immediately preceding byte (digram/context predictability). |
| **`D=1`** | `1..16` | **Rollout Pipeline Depth** (`Depth`). Number of sequential bijective C99 operators chained together before reaching Minimum Description Length (`MDL`) saturation. |
| **`BestSave=958pm`** | `0..1000‰` | **Net Compression Gain** in permille (`958pm` = `95.8%` size reduction after container framing overhead). `0pm` indicates an incompressible block (`RAW_BYPASS`). |
| **`LA=PASS` / `SKIP`** | `PASS` / `SKIP` | **32-KiB Lookahead Verification**: `PASS` confirms that the operator chain selected on the first 32 KiB also achieves net savings across the full slice; `SKIP` discards speculative chains that fail full-slice MDL verification. |
| **`9262ms` \| `ETA`** | Time | Wall-clock measurement duration for all 6 C99 collectors across all rollout depths, followed by estimated remaining session time (`MM:SS`). |

### 2.3 Rollout Step Tree (`Step 01/01` & `Stop-Reason`)
* **`Step 01/01 : IDENT+RANS64 | Save=958pm`**: Lists the winning bijective operator (`OP_00..OP_22`, e.g. `IDENT`, `CURV1_4`, `E8E9`, `GRAY3`) paired with its optimal entropy collector (`RANS16`, `RANS64`, `PYRLZ`, `SONAR`, `BWT`, `VORTEX`, `LDR22`) and cumulative permille savings at that depth.
* **`Stop-Reason`**: Explains why the rollout terminated at depth `D`:
  * `DirectCollector (IDENT optimal)`: No pre-filter beat raw collector encoding at depth 0.
  * `MDL Saturation (< min_gain)`: Further operator chaining yielded fewer than 2 net bytes of improvement.
  * `Incompressible (RAW_BYPASS)`: No action beat raw storage (`BestSave=0pm`); resets `BatonE` and clears `active_dict_buf`.

---

## 3. Epoch Training & Periodic Checkpoint Summary

Every 25 jobs (and upon completion or `Ctrl+C` pause), `shark_ai_train.py` runs the Q16 neural training loop across all accumulated measurements and prints a checkpoint report:

    [EPOCH 150/150] TrainLoss= 142 | HardReplay= 1842 | ValHit= 941pm | Gold8= PASS
    [SAVED] models/shark_brain_ffac90e6a48ad1e2.bin (416,636 B | SBW2-IQ: 159)

* **`TrainLoss`**: Pure-integer Q16 prediction error across all 3 experts (`KI_NEG`, `KI_POS`, `KI_NEU`).
* **`HardReplay`**: Number of high-regret samples (`regret >= 40pm`) replayed with elevated weight to sharpen routing boundaries.
* **`ValHit`**: Out-of-sample validation accuracy in permille (`941pm` = `94.1%` within `35pm` of the brute-force C99 oracle¹).
* **`Gold8`**: Confirms that all 8 canonical reference domains (`C01_TEXT` through `C08_RAW`) passed non-regression verification (`PASS`).

> **¹ Footnote — What is the "C99 Oracle"?**  
> During offline training, the native C99 engine (`shark_worker.dll`) exhaustively tests all 162 operator/collector combinations on each slice to determine the exact mathematical best-case compression ratio ("the oracle"). At runtime, however, the AI inspects a chunk only once via its 36 sensors (in < 1 ms) without brute-forcing all 162 candidates. A **`ValHit` of `941pm` (`94.1%`)** means that on completely unseen validation files, the AI's single-shot prediction achieves a compression ratio within `3.5%` (`35pm`) of the theoretical brute-force optimum in over 9 out of 10 cases.

---

## 4. CLI Inspection & Promotion Gate Commands (`-b`, `-c`, `-v`)

After training completes, three read-only diagnostic flags inspect and validate the generated binary model:

| Command | Purpose |
| :--- | :--- |
| **`python forge\shark_ai_train.py -b`** | Displays the compact `PRV1` binary header, SHA-512 fingerprints, `SBW2-IQ` score, trained sample count, `KI_APEX` Q10 fusion weights, and Singing-Bowl saturation health. |
| **`python forge\shark_ai_train.py -c`** | Runs the **SBW2-IQ Promotion Gate** against the previous `.snap` backup (`Singing-Bowl Symmetry Check` + `8-Domain Gold Non-Regression Check`). Outputs `Promotion Verdict : APPROVED` and the exact `OFFICIAL_SBW2_BRAIN_SHA512` constant for `commands/shark_config.py`. |
| **`python forge\shark_ai_train.py -v`** | Prints the full embedded cryptographic counter-proof manifest, including per-domain savings across all 8 Gold benchmarks and operator utilization statistics. |

