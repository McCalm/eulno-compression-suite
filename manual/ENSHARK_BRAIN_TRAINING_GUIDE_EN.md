
# enshark (`v2.2.0-beta` · Legacy `SBW1`) — `shark_brain.bin` (`SBW1`) Training & Telemetry Guide

This guide documents the CLI options of `forge/brain_train.py` and explains every column of the real-time measurement and training telemetry tables for the deterministic pure-integer AI Brain (**`SBW1`**, `28 → 32 ReLU → 90`, `Q16`, `0 Float`, `0 VRAM`).

*(For the formal binary specification of the 128-byte `SHA-512` weight container, see [`ENSHARK_SPEC_AI_BRAIN_EN.md`](ENSHARK_SPEC_AI_BRAIN_EN.md).)*

---

## 1. CLI Parameters (`forge/brain_train.py`)

| Parameter | Default | Description & Usage |
| :--- | :---: | :--- |
| **`--roots <PATH1> <PATH2> ...`** | *(required on initial scan)* | Directories or drives scanned **strictly read-only** to sample representative files across all 13 data clusters. |
| **`--per-ext <N>`** | `8` | Maximum number of sampled files per file extension (including extensionless files `<noext>`) to ensure balanced cluster coverage. |
| **`--retrain-only`** | `Off` | Skips disk scanning and chunk benchmarking, loads all existing measurements from `forge/lab_measurements.jsonl`, and trains a freshly `SHA-512`-sealed `shark_brain.bin` in ~15–30 seconds. |
| **`--rescan`** | `Off` | Rebuilds the pending job schedule (`forge/corpus_jobs.json`) for the given `--roots` while preserving all previously recorded measurements in `forge/lab_measurements.jsonl`. |
| **`--workers <K>`** | `Physical Cores / 2` | Number of parallel worker processes used to measure ground-truth compression across all 30 `(Gear, Transform, Scale)` actions. |
| **`--epochs <E>`** | `400` | Maximum training epochs (typically stops earlier via automatic *Early Stopping* at optimal validation loss). |

### Typical Workflow (Pause & Resume Without Data Loss)
1. **Start corpus training:**
   ```cmd
   python forge/brain_train.py --roots C:\ D:\data\ --per-ext 8
   ```
2. **Pause cleanly (`Ctrl+C`):** Every completed job is immediately flushed to `forge/lab_measurements.jsonl`. Re-running the same command resumes automatically from the next pending job.
3. **Export a verified snapshot at any time:**
   ```cmd
   python forge/brain_train.py --retrain-only
   ```
   Immediately produces a valid, `SHA-512`-sealed `shark_brain.bin` in the root directory from all accumulated measurements.

---

## 2. Phase 1: Measurement Table Columns (`SHANNON H0->H*`)

During ground-truth measurement, `brain_train.py` reprints the table header every 10 output rows:

```text
PROGRESS       | CLUSTER            | EXT          |    SIZE | SHANNON H0->H* | WINNER ENGINE           | GAIN
```

| Column | Example | Meaning & Analytical Interpretation |
| :--- | :--- | :--- |
| **`PROGRESS`** | `[00350/23273]` / `[ALIVE HH:MM]` | Completed jobs / total scheduled jobs (or 10-second heartbeat showing overall `%` completion). |
| **`CLUSTER`** | `C01_MONOTONE` .. `C13_MIXED` | Detected physical data cluster of the chunk (e.g., text, executable code, Float32 tensor, 3D field, high-entropy stream). |
| **`EXT`** | `.xml`, `.dll`, `<noext>`, … | File extension of the measured source (`<noext>` = extensionless files such as `enwik8`/`enwik9`). |
| **`SIZE`** | `8.00M` | Size of the measured data chunk in MiB. |
| **`SHANNON H0->H*`** | `7.98 -> 5.12b` | **Order-0 Shannon entropy (H₀)** vs. **minimum causal directional/stride entropy (\(H^*\))** in bits/byte (`0.00` to `8.00b`). Shows immediately whether a chunk is incompressible (`8.00 -> 8.00b`) or contains exploitable structure. *(In `[ALIVE]` rows, displays aggregate throughput in `M/s`.)* |
| **`WINNER ENGINE`** | `G12_PYRAMID_RESONATOR`, `G0_RAW`, … | The action among all 30 `(Gear, Transform, Scale)` candidates achieving the highest measured net reduction. *(In `[ALIVE]` rows: active workers & longest runtime.)* |
| **`GAIN`** | `223pm` (or `1.4G` in `[ALIVE]`) | **MDL net compression gain in per-mille (`pm`)** (`223pm` = `22.3%` reduction; `0pm` = direct passthrough via `G0_RAW`). In `[ALIVE]` rows: cumulative measured data volume in GiB. |

---

## 3. Phase 2: Training Table Columns & Overfitting Safeguards

After measurement completes (or immediately under `--retrain-only`), `brain_train.py` trains the compact `28 → 32 ReLU → 90` MLP:

```text
EPOCH      | TRAIN-LOSS (MSE) | VAL-LOSS (MSE) | TOP-1 ACC | MDL REGRET | STATUS
```

| Column | Example | Meaning & Convergence Indicator |
| :--- | :--- | :--- |
| **`EPOCH`** | `[208/400]` | Current training pass over the training split. |
| **`TRAIN-LOSS (MSE)`** | `0.4791` | Mean Squared Error across the training split (85%). Should decrease steadily. |
| **`VAL-LOSS (MSE)`** | `0.4548` | Prediction error across **unseen validation chunks** (15% holdout split). Primary safeguard against overfitting. |
| **`TOP-1 ACC`** | `36.9%` | Percentage of validation chunks where the top-1 predicted action matches the single highest-scoring action. |
| **`MDL REGRET`** | `0.50%` | **Actual compression loss** of the neural decision compared to an exhaustive oracle. Values below `1.00%` indicate the model captures over **99%** of the theoretical maximum reduction. |
| **`STATUS`** | `BEST MODEL *` / `patience 22/30` | Flags new validation-loss records or counts epochs without improvement toward automatic *Early Stopping* (`30/30`). |

### Four-Layer Overfitting Protection
1. **Strict 85% / 15% Train-Validation Split:** 15% of measured chunks never update weights and govern automatic *Early Stopping* (restoring the best validation epoch).
2. **Compact Parameter Budget (`3,866` Parameters):** With only `32` hidden neurons, the network cannot memorize individual files and must generalize physical entropy invariants.
3. **Inverse-Frequency Cluster Weighting:** Rare data clusters are automatically up-weighted relative to frequent ones so no single file type dominates training.
4. **Deterministic Seed Initialization (`0x45554C4E4F534231`):** Every `--retrain-only` run trains cleanly from the fixed seed across the full accumulated dataset (`forge/lab_measurements.jsonl`), preventing catastrophic forgetting.
