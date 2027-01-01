
# enshark (`.esk`) — Legal Notices, Commercial Licensing & Operational Safety

## 1. Open-Source License (GNU AGPLv3) & Commercial Dual-Licensing
**enshark** (including `cli/*`, `commands/*`, `dll/*`, `forge/*`, `gui/*`, `lang/*`, `models/shark_brain_<FP16>.bin`, and related source files) is licensed under the **GNU Affero General Public License v3.0 (GNU AGPLv3)** — see the `LICENSE` file for the full binding text.

Under the GNU AGPLv3, you are free to use, study, modify, and distribute this software, provided that any distributed derivative works and any network/cloud/SaaS services offering functionality based on this software release their complete corresponding source code under the GNU AGPLv3 (Section 13).

**Commercial Enterprise License (Proprietary / Closed-Source Integration):**
Organizations, cloud providers, or commercial entities wishing to integrate **enshark** into proprietary products, internal commercial platforms, or network services **without** releasing their own source code under the GNU AGPLv3 may obtain a separate written **Commercial Enterprise License** from the copyright holder:
* **Contact:** Robin Heilos (`McCalm`) — `mccalm@outlook.de`

## 2. Disclaimer of Warranty & Limitation of Liability
In accordance with Sections 15 and 16 of the GNU AGPLv3, this software is provided **"AS IS"** without warranty of any kind, express or implied. To the maximum extent permitted by applicable statutory law, the author and copyright holder shall not be liable for any direct, indirect, incidental, consequential, or special damages, including loss of data or file corruption.

## 3. Mandatory User Safety Obligations
* **Independent Backups:** You are solely responsible for maintaining independent, verified backups of all data before compressing, transforming, or archiving files with **enshark**.
* **Zero-Knowledge Encryption (`Argon2id` + `XChaCha20-Poly1305`):** When using password-based vault encryption (`-e / --encrypt`), there is no master password, backdoor, or recovery key. Lost passwords cannot be recovered under any circumstances.
* **High-Risk Systems:** This software is not designed or certified for use in life-support, medical, nuclear, aviation, or defense systems.

## 4. `SBW2` / `PRV1` Binary Weight Format Integrity & Interoperability Notice (GNU AGPLv3 Section 7(b) & 7(c))
In accordance with **Section 7(b)** and **Section 7(c)** of the **GNU Affero General Public License v3.0 (GNU AGPLv3)**, the following reasonable legal notices, author attributions, and format-differentiation requirements apply to all copies, forks, and derivative works of **enshark**:

1. **Preservation of Normative `SBW2` / `PRV1` Specifications:**
   Any distribution or derivative work that includes, loads, or generates `shark_brain_<FP16>.bin` weight matrices compatible with the **enshark** deterministic routing engine MUST preserve the normative `SBW2 v4` / `PRV1` (*Shark Brain Weights v2 · 3D Tetrahedron Pyramid*) specification (`docs/manual/ENSHARK_SPEC_AI_BRAIN_EN.md` and `docs/manual/ENSHARK_SPEC_AI_BRAIN_DE.md`) and its 1:1 binary layout without silent alteration:
   - Exact **`SBW2` v4 header, `PRV1` Counter-Proof Manifest & trailing 64-byte `SHA-512` signature** (`Magic = "SBW2"`, `version = 4`, `ARCHITECTURE_FINGERPRINT_16`, `num_features = 36`, `hidden_dim = 64`, `num_actions = 162`, `q_shift = 16`),
   - Exact deterministic **`Q16` integer 3D Tetrahedron Pyramid topology (`36 → 64 ReLU → 162` across `KI_NEG`, `KI_NEU`, `KI_POS` + `KI_APEX`)** with zero floating-point operations (`0 Float`).

2. **Mandatory Differentiation of Modified Binary Formats (GNU AGPLv3 Section 7(c)):**
   Users and downstream developers are free to train custom `SBW2 v4`-compliant weight files (`shark_brain_<FP16>.bin`) using the exact `SBW2` binary specification. However, if any modified version alters the binary header layout, architecture fingerprint, feature extraction order, quantization scheme, or network topology, that modified version **MUST**:
   - Be clearly marked in reasonable ways as different from the original **enshark** specification, and
   - Use a distinct binary magic identifier (not `"SBW2"` / `"PRV1"`) so that incompatible weight files cannot be mistaken for standard `SBW2` matrices or cause silent divergence across repositories.

## 5. Container Format Transition Notice (`.elp8` → `.esk` · `draft-enshark-esk-00`)

Starting with release **`v2.2.0-beta`**, **enshark** uses the **`.esk`** file extension (**Enshark Stream Container**, binary signature `0x45 0x53 0x4B 0x21` / `"ESK!"`) as its default archive and transport format, replacing the earlier experimental `.elp8` container layout:

* **Clearer Identity & Ergonomics:** The three-character extension `.esk` is concise, easier to recognize, and establishes a direct, unambiguous link to **enshark** as an independent software architecture.
* **Continuous Architectural Evolution:** As **enshark** evolved from an early 8-sector block prototype into a modular 3D-Tetrahedron Pyramid compression and streaming engine, the container specification was updated accordingly—adding unbounded socket-streaming support (`Flag 0x20`), bidirectional pre-transfer link probing (`Codec ID 0xFE`), structured TLV header extensions, and full header-to-ciphertext AEAD binding.
* **IETF Internet-Draft Succession (`draft-enshark-esk-00`):** Because an IETF Internet-Draft represents an active working specification prior to formal RFC publication, the superseded experimental draft (`draft-heilos-eulno-elp8-00`) was formally replaced in the IETF Datatracker by the current specification **`draft-enshark-esk-00`** so that documentation and reference implementation remain strictly aligned.
* **Full Backward Compatibility for Existing Archives:** No existing user data is affected by this transition. **enshark (`v2.2.0-beta`)** automatically detects legacy `.elp8` headers (`0x45 0x4C 0x50 0x38`) during extraction (`-x`) and restores existing `.elp8` archives bit-identically with full `SHA-512` verification.

---
Copyright (c) 2026 Robin Heilos (`McCalm`) — https://enshark.org | https://huggingface.co | https://github.com
