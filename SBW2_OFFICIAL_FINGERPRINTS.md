# enshark (`.elp8` · Codename: EULNO) — Official `SBW2` / `PRV1` Reference Brain Fingerprints

This registry lists the officially released, cryptographically verified `SBW2 v4` (*Shark Brain Weights v2 · 3D Tetrahedron Pyramid*, `models/shark_brain_<FP16>.bin`) neural routing weight matrix for **enshark**.

Every official `models/shark_brain_<FP16>.bin` file is sealed with a **`PRV1` Counter-Proof Manifest & trailing 64-byte `SHA-512` signature** (`Magic = "SBW2"`, deterministic `Q16` integer 3D Tetrahedron Pyramid `36 → 64 ReLU → 162` across `KI_NEG`, `KI_POS`, `KI_NEU` + `KI_APEX`, `0 Float`, `0 VRAM`) and anchored in `commands/shark_config.py` (`OFFICIAL_SBW2_BRAIN_SHA512`) as well as on **GitHub**, **Hugging Face**, and **Zenodo (`DOI: 10.5281/zenodo.24521151`)**.

---

## Official Release Registry

| Release Version | Architecture Fingerprint (`FP16`) | Training Samples | `SBW2-IQ (V1)` | Official `SHA-512` File Fingerprint | Status |
| :--- | :---: | :---: | :---: | :--- | :--- |
| `v2.1.0-beta` | `ffac90e6a48ad1e2` | `2,153` | `154` | `e221e08eedee92e962db7fa025361b2bc3a5396dfff0b33af7dc33aee8309ac872b49e4c2397929e1d97775cf6aa8cd9409441d4c8b0268e5b5570a19af0955f` | `OFFICIAL` |

---

## Verification Rules (GNU AGPLv3 Section 7(b) & 7(c))

1. **Bit-Exact Archive Reproducibility:** Using an official `models/shark_brain_<FP16>.bin` matching `OFFICIAL_SBW2_BRAIN_SHA512` guarantees identical `SP20` pipeline routing and byte-exact `.elp8` archive sizes across all platforms.
2. **Custom / User-Trained Matrices (`-u` / `--use-binary`) & `.snap` History:** Users may train custom `SBW2 v4`-compliant weight files using `forge/shark_ai_train.py` (which automatically archives previous models as `models/shark_brain_<FP16>_<YYYYMMDD_HHMMSS>.snap`). Whenever `models/shark_brain_<FP16>.bin` does not match `OFFICIAL_SBW2_BRAIN_SHA512`, **enshark** explicitly requires `-u` (`--use-binary`) and flags the run as `SBW2 v4 [CUSTOM -u]`. Any loaded model's `PRV1` manifest, `SBW2-IQ (V1)`, and `SHA-512` signature can be inspected via `python forge/shark_ai_train.py -b` or `python forge/shark_ai_train.py -c`.
3. **Fork Differentiation:** In accordance with `NOTICE.md` (Section 4) and GNU AGPLv3 Section 7(c), modified weight formats altering the `SBW2` / `PRV1` binary layout or `36 → 64 → 162` `Q16` topology MUST use a distinct magic identifier and MUST NOT be distributed under the `"SBW2"` / `"PRV1"` tags.
