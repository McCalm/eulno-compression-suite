# ==============================================================================
# FILE:         forge/shark_ai_config.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     EULNO
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       3D-Tetrahedron Pyramid AI Configuration & SHA-512 Fingerprint
# VERSION:      v2.2.0-beta
# DATE:         2026-12-29 17:45
#
# DESCRIPTION:  Central policy & architectural parameter table for the autonomous
#               4-node 3D-Tetrahedron Pyramid AI (KI_NEG, KI_POS, KI_NEU + KI_APEX),
#               23 bijective C99 tools (REF_01..REF_05), 6 collectors (COL_01..COL_06),
#               36 pure-integer stream sensors, and canonical models/ pairing.
# ==============================================================================

from __future__ import annotations

import hashlib
import os

SBW2_MAGIC_HEADER: bytes = b"SBW2"
SBW2_PROOF_MAGIC: bytes = b"PRV1"
SBW2_FORMAT_VERSION: int = 4

SBW2_INPUT_SENSOR_COUNT: int = 36
SBW2_HIDDEN_NEURON_COUNT: int = 64
SBW2_MAX_PIPELINE_DEPTH: int = 16
SBW2_LOOKAHEAD_WINDOW_BYTES: int = 32768
SBW2_MAX_WEIGHT_LAYER2: int = 131072000

PYRAMID_TRAINING_POLICY: dict = {
    "epochs": 150,
    "train_split_permille": 850,
    "min_valid_chunks": 8,
    "ki_pos_min_save_permille": 350,
    "ki_neg_regret_threshold_permille": 40,
    "val_tolerance_permille": 35,
    "default_apex_weights_q10": (350, 350, 324),
    "viscous_damping_shift": 10,
    "combinatorial_probes_per_chunk": 18,
    "min_net_gain_bytes": 2,
    "epoch_early_stop_patience": 25,
    "epoch_early_stop_min_ep": 35,
    "min_saturation_samples": 3500,
    "saturation_domain_quorum": 6,
    "saturation_domain_min_samples": 50,
    "saturation_plateau_checkpoints": 6,
    "saturation_val_span_max_pm": 3,
    "saturation_delta_w1_max_pm": 12,
    "saturation_delta_w2_max_pm": 15,
    "saturation_hysteresis_checks": 3,
}

RESUME_JOB_POLICY: dict = {
    "default_batch_jobs": -1,
    "default_workers": max(1, (os.cpu_count() or 4) // 2),
    "flush_interval_jobs": 25,
    "gate_check_interval_jobs": 250,
    "retrain_on_pause": True,
}


MODE_PARETO_WEIGHTS_INTEGER: dict[str, tuple[int, int]] = {
    "fast":        (260, 140),
    "balanced":    (18,  16),
    "max":         (4,   6),
    "competition": (0,   0),
}

# REF_06: Fundamental Entropy Collectors (dll/shark_worker.c)
COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01: int = 0
COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01: int = 1
COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01: int = 2
COL_03_WORD_SONAR_1D_RW22_REF_06_03_01: int = 3
COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01: int = 4
COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01: int = 5
COL_06_LDR22_MAX_1D_RW22_REF_06_06_01: int = 6


# REF_01 .. REF_05: Canonical 23 Bijective C99 Mathematical Tools (dll/shark_math.c)
OP_00_RAW_IDENT_0D_RW00_REF_01_01_01: int = 0
OP_01_STRUCT_CURV1_S1_1D_RW12_REF_02_01_01: int = 1
OP_02_BINARY_CURV1_S4_1D_RW12_REF_02_01_02: int = 2
OP_03_BINARY_CURV1_S8_1D_RW12_REF_02_01_03: int = 3
OP_04_TENSOR_CURV2_S1_1D_RW13_REF_02_02_01: int = 4
OP_05_TENSOR_CURV2_S4_1D_RW13_REF_02_02_02: int = 5
OP_06_STRUCT_ZIGZAG_S1_1D_RW12_REF_02_03_01: int = 6
OP_07_BINARY_XOR_S4_1D_RW11_REF_01_02_01: int = 7
OP_08_BINARY_XOR_S8_1D_RW11_REF_01_02_02: int = 8
OP_09_TENSOR_GRAY_ROT3_1D_RW11_REF_04_01_01: int = 9
OP_10_TENSOR_HAAR_INT8_1D_RW11_REF_02_04_01: int = 10
OP_11_BINARY_E8E9_RING_1D_RW22_REF_05_01_01: int = 11
OP_12_TENSOR_IEEE754_FOLD_1D_RW11_REF_04_02_01: int = 12
OP_13_TENSOR_SIMPLEX_TRI_2D_RW22_REF_03_01_01: int = 13
OP_14_TENSOR_TETRA_GRAD_3D_RW33_REF_03_02_01: int = 14
OP_15_STRUCT_HELIX_CYL_3D_RW22_REF_03_03_01: int = 15
OP_16_TENSOR_BITPLANE_Q8_8D_RW11_REF_04_03_01: int = 16
OP_17_STRUCT_NIBBLE_Z16_1D_RW11_REF_04_04_01: int = 17
OP_18_TEXT_AFFINE_Z256_1D_RW11_REF_01_03_01: int = 18
OP_19_TEXT_MTF_256_1D_RW33_REF_05_02_01: int = 19
OP_20_STRUCT_COPRIME_PERM_1D_RW22_REF_05_03_01: int = 20
OP_21_TENSOR_PHASE_S4_1D_RW12_REF_02_05_01: int = 21
OP_22_STRUCT_HOLOSPLIT_MTF_2D_RW22_REF_05_04_01: int = 22
OPERATOR_COUNT: int = 23

OPERATOR_SHORT_LABELS: tuple[str, ...] = (
    "IDENT", "CURV1", "CURV1_4", "CURV1_8", "CURV2", "CURV2_4", "ZIGZAG",
    "XOR4", "XOR8", "GRAY3", "HAAR", "E8E9", "FP32", "SIMPLEX2D",
    "TETRA3D", "HELIX3D", "BITPLANE", "NIBBLE", "AFFINE", "MTF256",
    "PRIME251", "PHASE4", "HOLOSPLIT",
)

OPERATOR_CORE_DOMAINS: tuple[str, ...] = (
    "RAW", "STRUCT", "BINARY", "BINARY", "TENSOR", "TENSOR", "STRUCT", "BINARY",
    "BINARY", "TENSOR", "TENSOR", "BINARY", "TENSOR", "TENSOR", "TENSOR", "STRUCT",
    "TENSOR", "STRUCT", "TEXT", "TEXT", "STRUCT", "TENSOR", "STRUCT",
)

FUNDAMENTAL_ENTROPY_COLLECTORS: tuple[tuple[int, int], ...] = (
    (COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01, 16),
    (COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01, 64),
    (COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01, 0),
    (COL_03_WORD_SONAR_1D_RW22_REF_06_03_01, 16),
    (COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01, 0),
    (COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01, 0),
    (COL_06_LDR22_MAX_1D_RW22_REF_06_06_01, 0),
)

def build_composed_action_catalog() -> tuple[tuple[int, int, tuple[int, ...], int], ...]:
    """Builds the 162 canonical (core_class_id, collector_id, op_tuple, table_scale) actions."""
    actions: list[tuple[int, int, tuple[int, ...], int]] = [
        (0, COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01, (OP_00_RAW_IDENT_0D_RW00_REF_01_01_01,), 0)
    ]
    for op_id in range(OPERATOR_COUNT):
        dom = OPERATOR_CORE_DOMAINS[op_id]
        for col_id, scale in FUNDAMENTAL_ENTROPY_COLLECTORS:
            if col_id in (COL_03_WORD_SONAR_1D_RW22_REF_06_03_01, COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01):
                core_cls = 1
            elif col_id == COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01:
                core_cls = 3
            elif col_id == COL_06_LDR22_MAX_1D_RW22_REF_06_06_01:
                core_cls = 1 if dom in ("RAW", "TEXT") else 5
            elif op_id == 0:
                core_cls = 1 if col_id == COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01 else 2
            elif dom == "TEXT" and col_id == COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01:
                core_cls = 1
            elif dom == "BINARY" and col_id == COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01:
                core_cls = 2
            elif dom == "TENSOR":
                core_cls = 3
            elif dom == "STRUCT":
                core_cls = 4
            else:
                core_cls = 5
            actions.append((core_cls, col_id, (op_id,), scale))
    return tuple(actions)

COMPOSED_ACTION_CATALOG = build_composed_action_catalog()
TOTAL_COMPOSED_ACTIONS: int = len(COMPOSED_ACTION_CATALOG)

CORE_BASE_CLASSES: dict[int, str] = {
    0: "RAW_BYPASS",
    1: "TEXT",
    2: "BINARY",
    3: "TENSOR",
    4: "STRUCT",
    5: "MIXED",
}

DOMAIN_GOLD_CLASSES: tuple[str, ...] = (
    "C01_TEXT_STRUCTURED",
    "C02_SOURCE_CODE",
    "C03_NATIVE_X86_PE",
    "C04_FP32_BF16_TENSOR",
    "C05_INT_WAVEFORM_2D",
    "C06_3D_MESH_HELIX",
    "C07_BITPLANE_PACKED",
    "C08_HIGH_ENTROPY_RAW",
)

CORPUS_BUILDER_POLICY: dict = {
    "scan_roots": ("C:\\", "D:\\"),
    "excluded_directories": (
        r"D:\Tools",
        r"C:\$Recycle.Bin",
        r"D:\$Recycle.Bin",
        r"C:\System Volume Information",
        r"D:\System Volume Information",
        r"C:\Windows\WinSxS",
        r"C:\Windows\Temp",
        r"C:\Recovery",
        r"C:\PerfLogs",
    ),
    "excluded_dir_names": (".git", "__pycache__", "node_modules", ".venv", "venv"),
    "excluded_file_names": ("pagefile.sys", "hiberfil.sys", "swapfile.sys", "dumpstack.log.tmp"),
    "target_total_jobs": 22000,
    "min_slice_bytes": 4096,
    "max_slice_bytes": 524288,
    "max_slices_per_file": 6,
    "mixed_ratio_permille": 160,
}

def compute_architecture_fingerprint_sha512() -> str:
    """Computes the deterministic 128-hex SHA-512 fingerprint of the SBW2 v4 architecture & catalog."""
    sig = (
        f"SBW2|v={SBW2_FORMAT_VERSION}|S={SBW2_INPUT_SENSOR_COUNT}|H={SBW2_HIDDEN_NEURON_COUNT}"
        f"|D={SBW2_MAX_PIPELINE_DEPTH}|L={SBW2_LOOKAHEAD_WINDOW_BYTES}|A={TOTAL_COMPOSED_ACTIONS}"
        f"|OPS={','.join(OPERATOR_SHORT_LABELS)}|CAT={COMPOSED_ACTION_CATALOG}"
    ).encode("utf-8")
    return hashlib.sha512(sig).hexdigest().lower()

ARCHITECTURE_SHA512_FULL: str = compute_architecture_fingerprint_sha512()
ARCHITECTURE_FINGERPRINT_16: str = ARCHITECTURE_SHA512_FULL[:16]

def resolve_forge_paths() -> dict[str, str]:
    """Resolves paired fingerprint paths for forge/ measurements and models/shark_brain_<FP16>.bin."""
    forge_dir = os.path.dirname(os.path.abspath(__file__))
    root_dir = os.path.dirname(forge_dir)
    models_dir = os.path.join(root_dir, "models")
    fp = ARCHITECTURE_FINGERPRINT_16
    return {
        "forge_dir": forge_dir,
        "root_dir": root_dir,
        "models_dir": models_dir,
        "dll_dir": os.path.join(root_dir, "dll"),
        "fingerprint": fp,
        "arch_sha512": ARCHITECTURE_SHA512_FULL,
        "brain_bin": os.path.join(models_dir, f"shark_brain_{fp}.bin"),
        "jobs_json": os.path.join(forge_dir, "shark_jobs.json"),
        "measurements_jsonl": os.path.join(forge_dir, f"shark_measurements_{fp}.jsonl"),
        "report_txt": os.path.join(forge_dir, "shark_pyramid_train_report.txt"),
        "proof_log": os.path.join(forge_dir, "shark_inverse_proof.log"),
        "live_log": os.path.join(forge_dir, f"shark_train_live_{fp}.log"),
    }
