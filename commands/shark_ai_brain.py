# ==============================================================================
# FILE:         commands/shark_ai_brain.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     EULNO
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       Autonomous 3D-Tetrahedron Pyramid AI Brain, SBW2-IQ & 23 Operators
# VERSION:      v2.1.0-beta
# DATE:         2026-12-25 21:20
#
# DESCRIPTION:  100% self-contained pure-integer (Z) production AI core (0 float,
#               0 squares, 0 cubes, 0 imports from forge/). Extracts 36 pure-integer
#               stream invariants, executes the 23 bijective operators (REF_01..REF_05)
#               via dll/shark_math.dll in 32-KiB L1-blocked passes, enforces models/
#               governance (-u flag), computes SBW2-IQ-BENCH-V1, and drives COL_01..COL_06.
# ==============================================================================


from __future__ import annotations

import ctypes
import hashlib
import os
import struct
import sys

from shark_config import (
    SYMMETRIC_CORE_CLASS_NAMES,
    SharkUserError,
    get_mode_autonomy_budget,
    normalize_mode_name,
    resolve_and_verify_brain_model,
)

SBW2_MAGIC_HEADER: bytes = b"SBW2"
SBW2_PROOF_MAGIC: bytes = b"PRV1"
SBW2_FORMAT_VERSION: int = 4
SBW2_INPUT_SENSOR_COUNT: int = 36
SBW2_HIDDEN_NEURON_COUNT: int = 64
SBW2_MAX_PIPELINE_DEPTH: int = 16
SBW2_LOOKAHEAD_WINDOW_BYTES: int = 32768
SBW2_MAX_WEIGHT_LAYER1: int = 32767
SBW2_MAX_WEIGHT_LAYER2: int = 131072000

def compute_architecture_fingerprint_16() -> str:
    sig = (
        f"SBW2|v={SBW2_FORMAT_VERSION}|S={SBW2_INPUT_SENSOR_COUNT}|H={SBW2_HIDDEN_NEURON_COUNT}"
        f"|D={SBW2_MAX_PIPELINE_DEPTH}|L={SBW2_LOOKAHEAD_WINDOW_BYTES}|A={PYRAMID_ACTION_COUNT}"
        f"|OPS={','.join(OPERATOR_SHORT_LABELS)}|CAT={PYRAMID_ACTION_CATALOG}"
    ).encode("utf-8")
    return hashlib.sha512(sig).hexdigest().lower()[:16]

# REF_06: Fundamental Entropy Collectors (dll/shark_worker.c)
COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01: int = 0
COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01: int = 1
COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01: int = 2
COL_03_WORD_SONAR_1D_RW22_REF_06_03_01: int = 3
COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01: int = 4
COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01: int = 5
COL_06_LDR22_MAX_1D_RW22_REF_06_06_01: int = 6

# REF_01 .. REF_05: Canonical 23 Bijective Operators (dll/shark_math.c)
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

def _build_pyramid_action_catalog() -> tuple[tuple[int, int, tuple[int, ...], int], ...]:
    actions: list[tuple[int, int, tuple[int, ...], int]] = [
        (0, COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01, (OP_00_RAW_IDENT_0D_RW00_REF_01_01_01,), 0)
    ]
    collectors = (
        (COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01, 16),
        (COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01, 64),
        (COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01, 0),
        (COL_03_WORD_SONAR_1D_RW22_REF_06_03_01, 16),
        (COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01, 0),
        (COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01, 0),
        (COL_06_LDR22_MAX_1D_RW22_REF_06_06_01, 0),
    )
    for op_id in range(OPERATOR_COUNT):
        dom = OPERATOR_CORE_DOMAINS[op_id]
        for col_id, scale in collectors:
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

PYRAMID_ACTION_CATALOG = _build_pyramid_action_catalog()
PYRAMID_ACTION_COUNT: int = len(PYRAMID_ACTION_CATALOG)
ARCHITECTURE_FINGERPRINT_16: str = compute_architecture_fingerprint_16()

def _load_c99_dll(dll_name: str) -> ctypes.CDLL | None:
    cmd_dir = os.path.dirname(os.path.abspath(__file__))
    root_dir = os.path.dirname(cmd_dir)
    for cand_dir in (os.path.join(root_dir, "dll"), os.path.join(cmd_dir, "dll"), cmd_dir):
        cand = os.path.realpath(os.path.join(cand_dir, dll_name))
        if os.path.isfile(cand):
            try:
                if os.name == "nt" and hasattr(os, "add_dll_directory"):
                    os.add_dll_directory(os.path.dirname(cand))
                return ctypes.CDLL(cand, winmode=0) if sys.platform == "win32" else ctypes.CDLL(cand)
            except OSError:
                continue
    return None

NATIVE_MATH_LIBRARY: ctypes.CDLL | None = _load_c99_dll("shark_math.dll" if sys.platform == "win32" else "libshark_math.so")
HAS_C99_MATH_KERNEL: bool = NATIVE_MATH_LIBRARY is not None
if NATIVE_MATH_LIBRARY is not None:

    NATIVE_MATH_LIBRARY.shark_math_op_pipeline_32k_fwd.argtypes = (
        ctypes.POINTER(ctypes.c_int), ctypes.c_int, ctypes.c_char_p, ctypes.c_char_p, ctypes.c_size_t,
    )
    NATIVE_MATH_LIBRARY.shark_math_op_pipeline_32k_fwd.restype = ctypes.c_int
    NATIVE_MATH_LIBRARY.shark_math_op_pipeline_32k_inv.argtypes = (
        ctypes.POINTER(ctypes.c_int), ctypes.c_int, ctypes.c_char_p, ctypes.c_char_p, ctypes.c_size_t,
    )
    NATIVE_MATH_LIBRARY.shark_math_op_pipeline_32k_inv.restype = ctypes.c_int
    NATIVE_MATH_LIBRARY.shark_math_sensors_curv8_measure.argtypes = (
        ctypes.c_char_p, ctypes.c_size_t, ctypes.POINTER(ctypes.c_int32),
    )
    NATIVE_MATH_LIBRARY.shark_math_sensors_curv8_measure.restype = ctypes.c_int

def _int_log2_q10(val: int) -> int:
    if val <= 1:
        return 0
    k = val.bit_length() - 1
    rem = val << (20 - k) if k <= 20 else val >> (k - 20)
    frac = 0
    for _ in range(10):
        rem = (rem * rem) >> 20
        frac <<= 1
        if rem >= (2 << 20):
            rem >>= 1
            frac |= 1
    return (k << 10) + frac

def _entropy_permille_z(counts: list[int], total: int) -> int:
    if total <= 1:
        return 0
    log_tot = _int_log2_q10(total)
    acc = sum(c * (log_tot - _int_log2_q10(c)) for c in counts if c > 0)
    return max(0, min(1000, ((acc // total) * 1000) >> 13))

def extract_unified_geometry_physics_sensors_36(
    data: bytes, sequence_memory_4: tuple[int, int, int, int] | None = None,
    pipeline_depth: int = 0, dictionary_overlap_permille: int = 0,
) -> tuple[int, ...]:
    n = len(data)
    sm = sequence_memory_4 if sequence_memory_4 is not None else (0, 0, 500, 0)
    if n < 16:
        phys_24 = (0,) * 24
    else:
        probe = data[:: (n // 65536) if n > 65536 else 1]
        m = len(probe)
        c0, c1, c_hi, c_lo = [0] * 256, [0] * 256, [0] * 16, [0] * 16
        zeros = ascii_cnt = rle_cnt = e8e9_cnt = 0
        prev = probe[0]
        for idx, b in enumerate(probe):
            c0[b] += 1
            c_hi[b >> 4] += 1
            c_lo[b & 0x0F] += 1
            if b == 0:
                zeros += 1
            if (32 <= b <= 126) or b in (9, 10, 13):
                ascii_cnt += 1
            if b in (0xE8, 0xE9):
                e8e9_cnt += 1
            if idx > 0:
                c1[(b - prev) & 0xFF] += 1
                if b == prev:
                    rle_cnt += 1
            prev = b
        h0_pm = _entropy_permille_z(c0, m)
        h1_pm = _entropy_permille_z(c1, max(1, m - 1))
        h_hi_pm = _entropy_permille_z(c_hi, m)
        h_lo_pm = _entropy_permille_z(c_lo, m)
        nib_gap_pm = abs(h_hi_pm - h_lo_pm)
        lim_pm = min(h0_pm, h1_pm)
        zero_pm = (zeros * 1000) // m
        ascii_pm = (ascii_cnt * 1000) // m
        rle_pm = (rle_cnt * 1000) // max(1, m - 1)
        pe_pm = min(1000, (e8e9_cnt * 4000) // m)
        half = m >> 1
        c_front, c_future = [0] * 256, [0] * 256
        for b in probe[:half]:
            c_front[b] += 1
        for b in probe[half:]:
            c_future[b] += 1
        h_front = _entropy_permille_z(c_front, max(1, half))
        h_future = _entropy_permille_z(c_future, max(1, m - half))
        stationarity_pm = max(0, 1000 - abs(h_front - h_future))
        phys_24 = (
            min(1000, (n.bit_length() * 1000) // 32), h0_pm, h1_pm, (sum(1 for c in c0 if c > 0) * 1000) // 256,
            nib_gap_pm, zero_pm, ascii_pm, rle_pm, pe_pm, max(0, h0_pm - h1_pm), lim_pm, h_hi_pm, h_lo_pm,
            (c0[0] * 1000) // m, (c0[255] * 1000) // m, (c0[32] * 1000) // m,
            (c1[0] * 1000) // max(1, m - 1), (c1[1] * 1000) // max(1, m - 1), (c1[255] * 1000) // max(1, m - 1),
            (h0_pm + h1_pm) >> 1, abs(zero_pm - ascii_pm), min(1000, rle_pm + zero_pm),
            stationarity_pm, min(1000, nib_gap_pm + pe_pm),
        )

    metrics_8 = (ctypes.c_int32 * 8)()
    if NATIVE_MATH_LIBRARY is not None and n >= 16:
        NATIVE_MATH_LIBRARY.shark_math_sensors_curv8_measure(data, ctypes.c_size_t(n), metrics_8)
    geom_8 = tuple(int(metrics_8[k]) for k in range(8))
    chain_4 = (
        max(0, min(1000, (int(pipeline_depth) * 1000) // SBW2_MAX_PIPELINE_DEPTH)),
        max(0, min(1000, int(dictionary_overlap_permille))),
        int(sm[0]),
        int(sm[1]),
    )
    return phys_24 + geom_8 + chain_4

def apply_operator_pipeline_forward(data: bytes, ops: tuple[int, ...]) -> bytes:
    n = len(data)
    if n == 0 or not ops or (len(ops) == 1 and ops[0] == OP_00_RAW_IDENT_0D_RW00_REF_01_01_01):
        return data
    if NATIVE_MATH_LIBRARY is None:
        raise SharkUserError("Required native C99 backend dll/shark_math.dll is missing.")
    c_ops = (ctypes.c_int * len(ops))(*[int(o) for o in ops])
    out_buf = ctypes.create_string_buffer(n)
    rc = NATIVE_MATH_LIBRARY.shark_math_op_pipeline_32k_fwd(c_ops, len(ops), data, out_buf, ctypes.c_size_t(n))
    if rc != 0:
        raise SharkUserError(f"dll/shark_math.dll 32K forward pipeline failed (rc={rc}).")
    return out_buf.raw

def apply_operator_pipeline_inverse(data: bytes, ops: tuple[int, ...]) -> bytes:
    n = len(data)
    if n == 0 or not ops or (len(ops) == 1 and ops[0] == OP_00_RAW_IDENT_0D_RW00_REF_01_01_01):
        return data
    if NATIVE_MATH_LIBRARY is None:
        raise SharkUserError("Required native C99 backend dll/shark_math.dll is missing.")
    c_ops = (ctypes.c_int * len(ops))(*[int(o) for o in ops])
    out_buf = ctypes.create_string_buffer(n)
    rc = NATIVE_MATH_LIBRARY.shark_math_op_pipeline_32k_inv(c_ops, len(ops), data, out_buf, ctypes.c_size_t(n))
    if rc != 0:
        raise SharkUserError(f"dll/shark_math.dll 32K inverse pipeline failed (rc={rc}).")
    return out_buf.raw


class PyramidActionChoice:
    def __init__(
        self, action_index: int, core_class_id: int, collector_id: int,
        operators: tuple[int, ...], table_scale: int, score: int,
        est_enc_us: int = 1000, est_dec_us: int = 500,
    ):
        self.action_index = action_index
        self.core_class_id = core_class_id
        self.collector_id = collector_id
        self.operators = operators
        self.table_scale = table_scale
        self.score = score
        self.est_enc_us = est_enc_us
        self.est_dec_us = est_dec_us

class SingingBowlQ16Expert:
    """Pure-integer (Z) 36 -> 64 -> (3*N) Q16 MLP expert with Singing-Bowl resonance (x >> 4)."""

    def __init__(self, num_actions: int = PYRAMID_ACTION_COUNT):
        self.num_actions = num_actions
        self.out_dim = num_actions * 3
        self.w1 = [[0] * SBW2_INPUT_SENSOR_COUNT for _ in range(SBW2_HIDDEN_NEURON_COUNT)]
        self.w2 = [[0] * SBW2_HIDDEN_NEURON_COUNT for _ in range(self.out_dim)]
        self.b2 = [0] * self.out_dim
        self._c_bufs: tuple | None = None

    def get_c99_buffers(self) -> tuple:
        if self._c_bufs is None:
            flat_w1 = [v for row in self.w1 for v in row]
            flat_w2 = [v for row in self.w2 for v in row]
            self._c_bufs = (
                (ctypes.c_int32 * len(flat_w1))(*flat_w1),
                (ctypes.c_int32 * len(flat_w2))(*flat_w2),
                (ctypes.c_int32 * len(self.b2))(*self.b2),
            )
        return self._c_bufs

    def forward_raw(self, sensors_36: tuple[int, ...]) -> tuple[list[int], list[int]]:
        """Runs deterministic Q16 forward pass -> (hidden_64, out_flat_3N)."""
        hid = [0] * SBW2_HIDDEN_NEURON_COUNT
        for h in range(SBW2_HIDDEN_NEURON_COUNT):
            acc = 0
            row1 = self.w1[h]
            for j in range(SBW2_INPUT_SENSOR_COUNT):
                acc += row1[j] * (int(sensors_36[j]) - 500)
            pre = acc >> 13
            hid[h] = pre if pre > 0 else -((-pre) >> 4)
        out = [0] * self.out_dim
        for o in range(self.out_dim):
            acc2 = self.b2[o] << 6
            row2 = self.w2[o]
            for h in range(SBW2_HIDDEN_NEURON_COUNT):
                acc2 += row2[h] * hid[h]
            out[o] = acc2 >> 22
        return hid, out

class TetrahedronPyramidBrain:
    """4-node 3D-Tetrahedron Pyramid (KI_NEG, KI_POS, KI_NEU + KI_APEX Meta-Router)."""

    def __init__(self, timestamp: int = 0, sample_count: int = 0, num_actions: int = PYRAMID_ACTION_COUNT):
        self.timestamp = timestamp
        self.sample_count = sample_count
        self.num_actions = num_actions
        self.apex_weights_q10 = [350, 350, 324]
        self.expert_neg = SingingBowlQ16Expert(num_actions)
        self.expert_pos = SingingBowlQ16Expert(num_actions)
        self.expert_neu = SingingBowlQ16Expert(num_actions)
        self.proof_manifest: str = ""

    def _infer_all_experts(self, sensors_36: tuple[int, ...]) -> tuple[list[int], list[int], list[int]]:
        limit_a = min(self.num_actions, PYRAMID_ACTION_COUNT)
        out_dim = limit_a * 3
        if NATIVE_MATH_LIBRARY is not None and hasattr(NATIVE_MATH_LIBRARY, "shark_math_pyramid_q16_predict"):
            bn = self.expert_neg.get_c99_buffers()
            bp = self.expert_pos.get_c99_buffers()
            bm = self.expert_neu.get_c99_buffers()
            c_s36 = (ctypes.c_int32 * 36)(*[int(v) for v in sensors_36])
            c_on, c_op, c_om = (ctypes.c_int32 * out_dim)(), (ctypes.c_int32 * out_dim)(), (ctypes.c_int32 * out_dim)()
            rc = NATIVE_MATH_LIBRARY.shark_math_pyramid_q16_predict(
                bn[0], bn[1], bn[2], bp[0], bp[1], bp[2], bm[0], bm[1], bm[2],
                c_s36, ctypes.c_int(limit_a), c_on, c_op, c_om,
            )
            if rc == 0:
                return [int(c_on[i]) for i in range(out_dim)], [int(c_op[i]) for i in range(out_dim)], [int(c_om[i]) for i in range(out_dim)]
        return self.expert_neg.forward_raw(sensors_36)[1], self.expert_pos.forward_raw(sensors_36)[1], self.expert_neu.forward_raw(sensors_36)[1]

    def predict_pyramid_action(
        self, sensors_36: tuple[int, ...], mode: str = "balanced"
    ) -> tuple[PyramidActionChoice, list[PyramidActionChoice], int]:
        norm_m = normalize_mode_name(mode)
        if int(sensors_36[10]) >= 965 and int(sensors_36[1]) >= 980:
            bypass = PyramidActionChoice(0, 0, COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01, (OP_00_RAW_IDENT_0D_RW00_REF_01_01_01,), 0, 0, 10, 10)
            return bypass, [bypass], 950

        out_neg, out_pos, out_neu = self._infer_all_experts(sensors_36)
        budget = get_mode_autonomy_budget(norm_m)
        w_enc, w_dec = budget["enc_latency_weight"], budget["dec_latency_weight"]
        wn, wp, wm = self.apex_weights_q10

        ranked: list[PyramidActionChoice] = []
        limit_a = min(self.num_actions, PYRAMID_ACTION_COUNT)
        lat_div = 1000 if norm_m == "fast" else 10000
        for a in range(1, limit_a):
            core_cls, col_id, ops, t_scale = PYRAMID_ACTION_CATALOG[a]
            if norm_m == "fast" and col_id == COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01 and t_scale == 64:
                continue
            if norm_m != "max" and col_id == COL_06_LDR22_MAX_1D_RW22_REF_06_06_01:
                continue
            b = a * 3
            sv_neg, sv_pos, sv_neu = max(0, min(1000, out_neg[b])), max(0, min(1000, out_pos[b])), max(0, min(1000, out_neu[b]))
            fused_sv = max(0, min(1000, (wm * sv_neu + wp * sv_pos - wn * max(0, sv_neu - sv_neg)) >> 10))
            if fused_sv <= 0:
                continue
            enc_us = max(1, (out_neu[b + 1] + out_pos[b + 1]) >> 1)
            dec_us = max(1, (out_neu[b + 2] + out_pos[b + 2]) >> 1)
            util = fused_sv * 1000 - w_enc * (enc_us // lat_div) - w_dec * (dec_us // lat_div)
            if util > 0:
                ranked.append(PyramidActionChoice(a, core_cls, col_id, ops, t_scale, int(util), enc_us, dec_us))

        if not ranked:
            bypass = PyramidActionChoice(0, 0, COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01, (OP_00_RAW_IDENT_0D_RW00_REF_01_01_01,), 0, 0, 10, 10)
            return bypass, [bypass], 900
        ranked.sort(key=lambda c: (-c.score, c.action_index))
        top = ranked[0]
        sec_score = ranked[1].score if len(ranked) > 1 else 0
        conf = max(250, min(1000, ((top.score - sec_score) * 1000) // max(1, top.score)))
        return top, ranked[:24], conf

def load_sealed_pyramid_brain(bin_path: str) -> tuple[TetrahedronPyramidBrain, str]:
    canon_path = os.path.realpath(bin_path)
    with open(canon_path, "rb") as f:
        raw = f.read()
    if len(raw) < 112 or raw[:4] != SBW2_MAGIC_HEADER:
        raise ValueError("Invalid SBW2 header in shark_brain.bin.")
    payload, stored_sha = raw[:-64], raw[-64:]
    if hashlib.sha512(payload).digest() != stored_sha:
        raise ValueError("SHA-512 integrity check failed for shark_brain.bin.")
    ver, s_cnt, h_cnt, n_act, ts, sample_cnt, wn, wp, wm = struct.unpack_from(">HIIIQI3i", payload, 4)
    if ver != SBW2_FORMAT_VERSION or s_cnt != SBW2_INPUT_SENSOR_COUNT or h_cnt != SBW2_HIDDEN_NEURON_COUNT:
        raise ValueError("Incompatible SBW2 v4 pyramid dimensions.")
    if n_act <= 0 or n_act > PYRAMID_ACTION_COUNT:
        raise ValueError(f"Invalid action count in SBW2 header: {n_act}")
    if (int(wn) + int(wp) + int(wm)) != 1024 or min(int(wn), int(wp), int(wm)) < 0:
        raise ValueError("Invalid Q10 APEX weights in SBW2 header.")
    out_dim = int(n_act) * 3
    expected_matrix_bytes = 3 * (SBW2_HIDDEN_NEURON_COUNT * SBW2_INPUT_SENSOR_COUNT + out_dim * SBW2_HIDDEN_NEURON_COUNT + out_dim) * 4
    if len(payload) < 42 + expected_matrix_bytes:
        raise ValueError("Truncated SBW2 tensor payload.")
    brain = TetrahedronPyramidBrain(timestamp=int(ts), sample_count=int(sample_cnt), num_actions=int(n_act))
    brain.apex_weights_q10 = [int(wn), int(wp), int(wm)]
    pos = 42
    for exp in (brain.expert_neg, brain.expert_pos, brain.expert_neu):
        for h in range(SBW2_HIDDEN_NEURON_COUNT):
            exp.w1[h] = [max(-SBW2_MAX_WEIGHT_LAYER1, min(SBW2_MAX_WEIGHT_LAYER1, v)) for v in struct.unpack_from(f">{SBW2_INPUT_SENSOR_COUNT}i", payload, pos)]
            pos += SBW2_INPUT_SENSOR_COUNT * 4
        for o in range(exp.out_dim):
            exp.w2[o] = [max(-SBW2_MAX_WEIGHT_LAYER2, min(SBW2_MAX_WEIGHT_LAYER2, v)) for v in struct.unpack_from(f">{SBW2_HIDDEN_NEURON_COUNT}i", payload, pos)]
            pos += SBW2_HIDDEN_NEURON_COUNT * 4
        exp.b2 = [max(-SBW2_MAX_WEIGHT_LAYER2, min(SBW2_MAX_WEIGHT_LAYER2, v)) for v in struct.unpack_from(f">{exp.out_dim}i", payload, pos)]
        pos += exp.out_dim * 4
    if pos < len(payload):
        if pos + 8 > len(payload) or payload[pos : pos + 4] != SBW2_PROOF_MAGIC:
            raise ValueError("Invalid PRV1 counter-proof block inside shark_brain.bin.")
        (p_len,) = struct.unpack_from(">I", payload, pos + 4)
        pos += 8
        if pos + p_len != len(payload):
            raise ValueError("Truncated PRV1 counter-proof block inside shark_brain.bin.")
        brain.proof_manifest = payload[pos : pos + p_len].decode("utf-8")
        if ARCHITECTURE_FINGERPRINT_16 not in brain.proof_manifest:
            raise ValueError(f"Architecture fingerprint mismatch (expected {ARCHITECTURE_FINGERPRINT_16}).")
        pos += p_len
    if pos != len(payload):
        raise ValueError("SBW2 trailing payload mismatch.")
    return brain, hashlib.sha512(raw).hexdigest().lower()

_CACHED_BRAIN: TetrahedronPyramidBrain | None = None
_CACHED_BRAIN_MTIME: float = -1.0
_CACHED_BRAIN_SHA512: str = ""
_CACHED_BRAIN_OFFICIAL: bool = False

def get_autonomous_pyramid_brain(allow_custom: bool = False) -> TetrahedronPyramidBrain | None:
    global _CACHED_BRAIN, _CACHED_BRAIN_MTIME, _CACHED_BRAIN_SHA512, _CACHED_BRAIN_OFFICIAL
    verified = resolve_and_verify_brain_model(ARCHITECTURE_FINGERPRINT_16, allow_unverified=bool(allow_custom))
    if verified is None:
        return None
    b_path, actual_sha, is_official = verified
    mtime = os.path.getmtime(b_path)
    if _CACHED_BRAIN is None or mtime != _CACHED_BRAIN_MTIME or actual_sha != _CACHED_BRAIN_SHA512:
        loaded_brain, loaded_sha = load_sealed_pyramid_brain(b_path)
        if loaded_sha != actual_sha:
            raise ValueError("Concurrent modification detected while loading shark_brain.bin.")
        _CACHED_BRAIN = loaded_brain
        _CACHED_BRAIN_MTIME = mtime
        _CACHED_BRAIN_SHA512 = actual_sha
        _CACHED_BRAIN_OFFICIAL = is_official
    return _CACHED_BRAIN


NATIVE_WORKER_LIBRARY: ctypes.CDLL | None = _load_c99_dll("shark_worker.dll" if sys.platform == "win32" else "libshark_worker.so")
if NATIVE_WORKER_LIBRARY is not None:
    NATIVE_WORKER_LIBRARY.shark_worker_col_01_rans_ctx_fwd.argtypes = (
        ctypes.c_char_p, ctypes.c_int32, ctypes.c_uint8, ctypes.c_char_p, ctypes.c_int32,
    )
    NATIVE_WORKER_LIBRARY.shark_worker_col_01_rans_ctx_fwd.restype = ctypes.c_int32
    NATIVE_WORKER_LIBRARY.shark_worker_col_01_rans_ctx_inv.argtypes = (
        ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32,
    )
    NATIVE_WORKER_LIBRARY.shark_worker_col_01_rans_ctx_inv.restype = ctypes.c_int32
    NATIVE_WORKER_LIBRARY.shark_worker_col_02_binary_pyrlz_fwd.argtypes = (
        ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32,
    )
    NATIVE_WORKER_LIBRARY.shark_worker_col_02_binary_pyrlz_fwd.restype = ctypes.c_int32
    NATIVE_WORKER_LIBRARY.shark_worker_col_02_binary_pyrlz_inv.argtypes = (
        ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32,
    )
    NATIVE_WORKER_LIBRARY.shark_worker_col_02_binary_pyrlz_inv.restype = ctypes.c_int32
    if hasattr(NATIVE_WORKER_LIBRARY, "shark_worker_col_03_word_sonar_fwd"):
        NATIVE_WORKER_LIBRARY.shark_worker_col_03_word_sonar_fwd.argtypes = (
            ctypes.c_char_p, ctypes.c_int32, ctypes.c_uint8, ctypes.c_char_p, ctypes.c_int32,
        )
        NATIVE_WORKER_LIBRARY.shark_worker_col_03_word_sonar_fwd.restype = ctypes.c_int32
        NATIVE_WORKER_LIBRARY.shark_worker_col_03_word_sonar_inv.argtypes = (
            ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32,
        )
        NATIVE_WORKER_LIBRARY.shark_worker_col_03_word_sonar_inv.restype = ctypes.c_int32
    if hasattr(NATIVE_WORKER_LIBRARY, "shark_worker_col_04_bwt_ctx_fwd"):
        NATIVE_WORKER_LIBRARY.shark_worker_col_04_bwt_ctx_fwd.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
        NATIVE_WORKER_LIBRARY.shark_worker_col_04_bwt_ctx_fwd.restype = ctypes.c_int32
        NATIVE_WORKER_LIBRARY.shark_worker_col_04_bwt_ctx_inv.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
        NATIVE_WORKER_LIBRARY.shark_worker_col_04_bwt_ctx_inv.restype = ctypes.c_int32
    if hasattr(NATIVE_WORKER_LIBRARY, "shark_worker_col_05_vortex_wave_fwd"):
        NATIVE_WORKER_LIBRARY.shark_worker_col_05_vortex_wave_fwd.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
        NATIVE_WORKER_LIBRARY.shark_worker_col_05_vortex_wave_fwd.restype = ctypes.c_int32
        NATIVE_WORKER_LIBRARY.shark_worker_col_05_vortex_wave_inv.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
        NATIVE_WORKER_LIBRARY.shark_worker_col_05_vortex_wave_inv.restype = ctypes.c_int32
    if hasattr(NATIVE_WORKER_LIBRARY, "shark_worker_col_06_ldr22_max_fwd"):
        NATIVE_WORKER_LIBRARY.shark_worker_col_06_ldr22_max_fwd.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
        NATIVE_WORKER_LIBRARY.shark_worker_col_06_ldr22_max_fwd.restype = ctypes.c_int32
        NATIVE_WORKER_LIBRARY.shark_worker_col_06_ldr22_max_inv.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
        NATIVE_WORKER_LIBRARY.shark_worker_col_06_ldr22_max_inv.restype = ctypes.c_int32

def _encode_collector_rans_col01(data: bytes, table_scale: int) -> bytes | None:
    n = len(data)
    if NATIVE_WORKER_LIBRARY is None or n == 0:
        return None
    cap = n + 65536
    out_buf = ctypes.create_string_buffer(cap)
    rc = NATIVE_WORKER_LIBRARY.shark_worker_col_01_rans_ctx_fwd(
        data, ctypes.c_int32(n), ctypes.c_uint8(table_scale), out_buf, ctypes.c_int32(cap),
    )
    return out_buf.raw[:rc] if 0 < rc < n else None

SHARK_ERR_NAMES: dict[int, str] = {
    -10: "SHARK_ERR_NULL_OR_BOUNDS", -11: "SHARK_ERR_OOM", -12: "SHARK_ERR_DST_CAP",
    -13: "SHARK_ERR_MDL_BYPASS", -14: "SHARK_ERR_INVALID_SCALE",
    -101: "SHARK_ERR_COL01_HDR", -102: "SHARK_ERR_COL01_STREAM_TRUNC", -103: "SHARK_ERR_COL01_RANS_END",
    -201: "SHARK_ERR_COL02_MAGIC", -202: "SHARK_ERR_COL02_DICT_MISMATCH", -203: "SHARK_ERR_COL02_MATCH_OOB",
    -204: "SHARK_ERR_COL02_EOF", -205: "SHARK_ERR_COL02_MODE", -206: "SHARK_ERR_COL02_LEN_OVERFLOW", -207: "SHARK_ERR_COL02_ARENA_FAIL",
    -301: "SHARK_ERR_COL03_MAGIC", -302: "SHARK_ERR_COL03_VOCAB_EMPTY", -303: "SHARK_ERR_COL03_VOCAB_CORRUPT",
    -304: "SHARK_ERR_COL03_RANS_INV", -305: "SHARK_ERR_COL03_TOK_OOB", -306: "SHARK_ERR_COL03_LEN_MISMATCH",
    -401: "SHARK_ERR_COL04_HDR", -402: "SHARK_ERR_COL04_CTX2_INV", -403: "SHARK_ERR_COL04_BWT_INV", -404: "SHARK_ERR_COL04_TABLE_CORRUPT",
    -501: "SHARK_ERR_COL05_SUBHDR", -502: "SHARK_ERR_COL05_STRIDE_FLAGS", -503: "SHARK_ERR_COL05_RANS_DEC",
    -504: "SHARK_ERR_COL05_ORDER1_ACC", -505: "SHARK_ERR_COL05_TRAIL_MISMATCH",
    -601: "SHARK_ERR_COL06_HDR", -602: "SHARK_ERR_COL06_BIT_TRUNC", -603: "SHARK_ERR_COL06_RANK_OOB", -604: "SHARK_ERR_COL06_RANS_END",
}

def _fmt_rc(rc: int) -> str:
    return f"rc={rc} ({SHARK_ERR_NAMES.get(int(rc), 'SHARK_ERR_UNKNOWN')})"

def _decode_collector_rans_col01(comp: bytes, orig_len: int) -> bytes:
    if NATIVE_WORKER_LIBRARY is None:
        raise SharkUserError("Required native C99 library dll/shark_worker.dll is missing.")
    out_buf = ctypes.create_string_buffer(orig_len)
    rc = NATIVE_WORKER_LIBRARY.shark_worker_col_01_rans_ctx_inv(
        comp, ctypes.c_int32(len(comp)), out_buf, ctypes.c_int32(orig_len),
    )
    if rc != 0:
        raise SharkUserError(f"COL_01 Context-rANS C99 decode failed ({_fmt_rc(rc)}).")
    return out_buf.raw

def _encode_collector_pyrlz_col02(data: bytes, dict_buf: bytes | None) -> bytes | None:
    n = len(data)
    if NATIVE_WORKER_LIBRARY is None or n == 0:
        return None
    cap = n + 65536
    out_buf = ctypes.create_string_buffer(cap)
    d_ptr = dict_buf if dict_buf else None
    d_len = len(dict_buf) if dict_buf else 0
    rc = NATIVE_WORKER_LIBRARY.shark_worker_col_02_binary_pyrlz_fwd(
        d_ptr, ctypes.c_int32(d_len), data, ctypes.c_int32(n), out_buf, ctypes.c_int32(cap),
    )
    return out_buf.raw[:rc] if 0 < rc < n else None

def _decode_collector_pyrlz_col02(comp: bytes, orig_len: int, dict_buf: bytes | None) -> bytes:
    if NATIVE_WORKER_LIBRARY is None:
        raise SharkUserError("Required native C99 library dll/shark_worker.dll is missing.")
    out_buf = ctypes.create_string_buffer(orig_len)
    d_ptr = dict_buf if dict_buf else None
    d_len = len(dict_buf) if dict_buf else 0
    rc = NATIVE_WORKER_LIBRARY.shark_worker_col_02_binary_pyrlz_inv(
        d_ptr, ctypes.c_int32(d_len), comp, ctypes.c_int32(len(comp)), out_buf, ctypes.c_int32(orig_len),
    )
    if rc != 0:
        raise SharkUserError(f"COL_02 Pyramid-LZ C99 decode failed ({_fmt_rc(rc)}, dict={d_len}, comp={len(comp)}, orig={orig_len}).")
    return out_buf.raw

def _encode_collector_word_col03(data: bytes, table_scale: int) -> bytes | None:
    n = len(data)
    if NATIVE_WORKER_LIBRARY is None or n == 0 or not hasattr(NATIVE_WORKER_LIBRARY, "shark_worker_col_03_word_sonar_fwd"):
        return None
    cap = n + 65536
    out_buf = ctypes.create_string_buffer(cap)
    rc = NATIVE_WORKER_LIBRARY.shark_worker_col_03_word_sonar_fwd(
        data, ctypes.c_int32(n), ctypes.c_uint8(table_scale if table_scale > 0 else 16), out_buf, ctypes.c_int32(cap),
    )
    return out_buf.raw[:rc] if 0 < rc < n else None

def _decode_collector_word_col03(comp: bytes, orig_len: int) -> bytes:
    if NATIVE_WORKER_LIBRARY is None or not hasattr(NATIVE_WORKER_LIBRARY, "shark_worker_col_03_word_sonar_inv"):
        raise SharkUserError("Required native C99 library dll/shark_worker.dll (COL_03) is missing.")
    out_buf = ctypes.create_string_buffer(orig_len)
    rc = NATIVE_WORKER_LIBRARY.shark_worker_col_03_word_sonar_inv(
        comp, ctypes.c_int32(len(comp)), out_buf, ctypes.c_int32(orig_len),
    )
    if rc != 0:
        raise SharkUserError(f"COL_03 Word-Sonar C99 decode failed ({_fmt_rc(rc)}, comp={len(comp)}, orig={orig_len}).")
    return out_buf.raw

def _encode_collector_simple_c99(fn_name: str, data: bytes) -> bytes | None:
    n = len(data)
    if NATIVE_WORKER_LIBRARY is None or n == 0 or not hasattr(NATIVE_WORKER_LIBRARY, fn_name):
        return None
    cap = n + 65536
    out_buf = ctypes.create_string_buffer(cap)
    rc = getattr(NATIVE_WORKER_LIBRARY, fn_name)(data, ctypes.c_int32(n), out_buf, ctypes.c_int32(cap))
    return out_buf.raw[:rc] if 0 < rc < n else None

def _decode_collector_simple_c99(fn_name: str, comp: bytes, orig_len: int, label: str) -> bytes:
    if NATIVE_WORKER_LIBRARY is None or not hasattr(NATIVE_WORKER_LIBRARY, fn_name):
        raise SharkUserError(f"Required native C99 library dll/shark_worker.dll ({label}) is missing.")
    out_buf = ctypes.create_string_buffer(orig_len)
    rc = getattr(NATIVE_WORKER_LIBRARY, fn_name)(comp, ctypes.c_int32(len(comp)), out_buf, ctypes.c_int32(orig_len))
    if rc != 0:
        raise SharkUserError(f"{label} C99 decode failed ({_fmt_rc(rc)}).")
    return out_buf.raw

def _encode_any_collector(col_id: int, data: bytes, scale: int, dict_buf: bytes | None) -> bytes | None:
    if col_id == COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01:
        return _encode_collector_rans_col01(data, scale)
    if col_id == COL_03_WORD_SONAR_1D_RW22_REF_06_03_01:
        return _encode_collector_word_col03(data, scale if scale > 0 else 16)
    if col_id == COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01:
        return _encode_collector_simple_c99("shark_worker_col_04_bwt_ctx_fwd", data)
    if col_id == COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01:
        return _encode_collector_simple_c99("shark_worker_col_05_vortex_wave_fwd", data)
    if col_id == COL_06_LDR22_MAX_1D_RW22_REF_06_06_01:
        return _encode_collector_simple_c99("shark_worker_col_06_ldr22_max_fwd", data)
    return _encode_collector_pyrlz_col02(data, dict_buf)

_COLLECTOR_SHORT_NAMES: dict[int, str] = {
    COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01: "RANS",
    COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01: "PYRLZ",
    COL_03_WORD_SONAR_1D_RW22_REF_06_03_01: "WSONAR",
    COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01: "BWTCTX",
    COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01: "VORTEX",
    COL_06_LDR22_MAX_1D_RW22_REF_06_06_01: "LDR22",
}

def estimate_chunk_ki_work_weights(chunk_probe: bytes, mode: str = "balanced") -> tuple[int, int]:
    """Pure-integer (Z) estimate of (ki_work_permille, est_ratio_permille) for memory/core scheduling."""
    n = len(chunk_probe)
    if n < 16:
        return 100, 1000
    norm_m = normalize_mode_name(mode)
    s36 = extract_unified_geometry_physics_sensors_36(chunk_probe)
    lim_pm = int(s36[10])
    h0_pm = int(s36[1])
    if lim_pm >= 965 and h0_pm >= 980:
        return 80, 1000
    est_ratio = max(120, min(980, (lim_pm * 850) // 1000 + 120))
    mode_mul = 350 if norm_m == "fast" else (1000 if norm_m == "balanced" else 2200)
    work_pm = max(150, min(4000, ((1000 - lim_pm) * mode_mul) // 1000 + 250))
    return work_pm, est_ratio

def verify_all_bijective_operators_self_test() -> bool:
    """Verifies bit-exact roundtrip bijektivität across all 23 C99 operators in dll/shark_math.dll."""
    if NATIVE_MATH_LIBRARY is None:
        return False
    probe = bytes((i * 73 + 19) & 0xFF for i in range(4096))
    for op_id in range(OPERATOR_COUNT):
        fwd = apply_operator_pipeline_forward(probe, (op_id,))
        inv = apply_operator_pipeline_inverse(fwd, (op_id,))
        if inv != probe:
            return False
    return True

def _pack_sp20_frame(collector_id: int, ops: tuple[int, ...], payload: bytes) -> bytes:


    return b"SP20" + struct.pack(">BB", len(ops), collector_id) + bytes(ops) + payload

def advance_stream_baton_z4(
    prev_baton: tuple[int, int, int, int], s36_depth0: tuple[int, ...], best_core: int, best_sv_pm: int
) -> tuple[int, int, int, int]:
    h0_pm = int(s36_depth0[1])
    h1_pm = int(s36_depth0[2])
    stat_pm = int(s36_depth0[22])
    prev_energy = int(prev_baton[2])
    raw_energy = min(1000, best_sv_pm + 250) if best_core > 0 else max(0, prev_energy >> 1)
    carried = (prev_energy + raw_energy) >> 1
    if best_core == 5 or stat_pm < 720:
        carried = (carried * max(350, stat_pm)) // 1000
    op_code = (best_core * 1000) // 6
    return h0_pm, h1_pm, max(0, min(1000, carried)), op_code

def compress_chunk_autonomous_v2(
    chunk: bytes,
    mode: str = "balanced",
    rans_scale: int = 16,
    dict_buf: bytes | None = None,
    ledger_out: dict | None = None,
    baton_in: tuple[int, int, int, int] = (0, 0, 500, 0),
    allow_custom_brain: bool = False,
) -> tuple[int, bytes]:
    n = len(chunk)
    if n == 0:
        return 0, b""
    norm_mode = normalize_mode_name(mode)
    dict_ov_pm = 1000 if (dict_buf and len(dict_buf) >= 65536) else 0
    brain = get_autonomous_pyramid_brain(allow_custom=bool(allow_custom_brain))
    budget = get_mode_autonomy_budget(norm_mode)
    max_steps = min(SBW2_MAX_PIPELINE_DEPTH, max(1, int(budget["max_depth"])))

    best_core = 0
    best_blob = _pack_sp20_frame(COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01, (OP_00_RAW_IDENT_0D_RW00_REF_01_01_01,), chunk)
    best_ops: tuple[int, ...] = (OP_00_RAW_IDENT_0D_RW00_REF_01_01_01,)
    best_col = COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01
    conf = 0
    d0_s36: tuple[int, ...] | None = None

    if brain is not None:
        la_base = chunk[: min(n, SBW2_LOOKAHEAD_WINDOW_BYTES)]
        d0_s36 = extract_unified_geometry_physics_sensors_36(
            chunk, sequence_memory_4=baton_in, pipeline_depth=0, dictionary_overlap_permille=dict_ov_pm,
        )
        top, top_k, conf = brain.predict_pyramid_action(d0_s36, mode=norm_mode)
        chosen: PyramidActionChoice | None = top

        if norm_mode != "fast" and len(top_k) > 1:
            seen_families: set[tuple[int, int]] = set()
            family_cands: list[PyramidActionChoice] = []
            max_fams = 3 if norm_mode == "balanced" else 7
            for cand in top_k:
                if cand.collector_id == COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01:
                    continue
                fam = (cand.collector_id, cand.table_scale)
                if fam not in seen_families:
                    seen_families.add(fam)
                    family_cands.append(cand)
                    if len(family_cands) >= max_fams:
                        break
            best_fam = chosen
            best_fam_bytes = len(la_base) + 12
            for cand in family_cands:
                c_sc = cand.table_scale if cand.table_scale > 0 else rans_scale
                c_cmp = _encode_any_collector(cand.collector_id, la_base, c_sc, None)
                c_tot = (len(c_cmp) + 12) if c_cmp is not None else (len(la_base) + 12)
                if norm_mode == "balanced" and cand.collector_id == COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01:
                    eff_tot = c_tot - (len(la_base) // 50)
                else:
                    eff_tot = c_tot
                if eff_tot < best_fam_bytes:
                    best_fam_bytes = eff_tot
                    best_fam = cand
            if best_fam is not None:
                chosen = best_fam

        op_chain: list[int] = []
        if chosen is not None and chosen.collector_id != COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01:
            la_cur = la_base
            la_scale = chosen.table_scale if chosen.table_scale > 0 else rans_scale
            id_comp = _encode_any_collector(chosen.collector_id, la_cur, la_scale, None)
            prev_la_bytes = (len(id_comp) + 12) if id_comp is not None else (len(la_cur) + 12)
            seq_mem = baton_in
            seen_la_states: set[bytes] = {hashlib.sha512(la_cur).digest()}
            min_step_gain = max(1, int(budget["min_step_gain_bytes"]))

            for depth in range(max_steps):
                s36 = d0_s36 if depth == 0 else extract_unified_geometry_physics_sensors_36(
                    la_cur, sequence_memory_4=seq_mem, pipeline_depth=depth, dictionary_overlap_permille=dict_ov_pm,
                )
                step_top, _, step_conf = (top, top_k, conf) if depth == 0 else brain.predict_pyramid_action(s36, mode=norm_mode)
                if step_top.collector_id == COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01:
                    break
                op_id = step_top.operators[0]
                if op_id == OP_00_RAW_IDENT_0D_RW00_REF_01_01_01:
                    break

                cand_la = apply_operator_pipeline_forward(la_cur, (op_id,))
                la_sha = hashlib.sha512(cand_la).digest()
                if la_sha in seen_la_states:
                    break

                la_comp = _encode_any_collector(chosen.collector_id, cand_la, la_scale, None)
                la_tot = (len(la_comp) + 12) if la_comp is not None else (len(cand_la) + 12)
                if la_tot > prev_la_bytes - min_step_gain:
                    break

                seen_la_states.add(la_sha)
                la_cur = cand_la
                prev_la_bytes = la_tot
                op_chain.append(op_id)
                seq_mem = (s36[1], s36[2], step_conf, (op_id * 1000) // OPERATOR_COUNT)

            final_ops = tuple(op_chain) if op_chain else (OP_00_RAW_IDENT_0D_RW00_REF_01_01_01,)
            cur_stream = apply_operator_pipeline_forward(chunk, final_ops) if op_chain else chunk
            scale = chosen.table_scale if chosen.table_scale > 0 else rans_scale
            comp = _encode_any_collector(chosen.collector_id, cur_stream, scale, dict_buf)
            if comp is not None:
                framed = _pack_sp20_frame(chosen.collector_id, final_ops, comp)
                if len(framed) < len(best_blob):
                    best_core = chosen.core_class_id
                    best_blob = framed
                    best_ops = final_ops
                    best_col = chosen.collector_id

    else:
        comp = _encode_collector_pyrlz_col02(chunk, dict_buf)
        if comp is not None:
            framed = _pack_sp20_frame(COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01, (OP_00_RAW_IDENT_0D_RW00_REF_01_01_01,), comp)
            if len(framed) < len(best_blob):
                best_core = 2
                best_blob = framed
                best_ops = (OP_00_RAW_IDENT_0D_RW00_REF_01_01_01,)
                best_col = COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01

    if best_core == 0 or best_col == COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01:
        dec_tag = "RAW_BYPASS"
    else:
        op_lbl = "+".join(OPERATOR_SHORT_LABELS[o] for o in best_ops if 0 <= o < len(OPERATOR_SHORT_LABELS)) or "IDENT"
        col_lbl = _COLLECTOR_SHORT_NAMES.get(best_col, "PYRLZ")
        dec_tag = f"{op_lbl}+{col_lbl}"[:16]

    sv_pm = max(0, ((n - len(best_blob)) * 1000) // max(1, n)) if len(best_blob) < n else 0
    next_baton = advance_stream_baton_z4(baton_in, d0_s36, best_core, sv_pm) if d0_s36 is not None else (0, 0, 500, 0)
    if ledger_out is not None:
        ledger_out.update({
            "core_class_id": best_core,
            "core_name": SYMMETRIC_CORE_CLASS_NAMES.get(best_core, f"CORE_{best_core:02d}"),
            "decision_tag": dec_tag,
            "collector_id": best_col,
            "operators": list(best_ops),
            "confidence_pm": conf,
            "orig_bytes": n,
            "comp_bytes": len(best_blob),
            "next_baton": next_baton,
        })
    return best_core, best_blob

def decompress_chunk_autonomous_v2(core_id: int, comp_data: bytes, orig_len: int, dict_buf: bytes | None = None) -> bytes:
    if orig_len == 0:
        return b""
    if core_id == 0:
        if len(comp_data) == orig_len:
            return comp_data
        if len(comp_data) == orig_len + 7 and comp_data[:7] == b"SP20\x01\x00\x00":
            return comp_data[7:]
        raise SharkUserError("RAW_ENTROPY chunk length mismatch.")
    if len(comp_data) < 6 or comp_data[:4] != b"SP20":
        raise SharkUserError("Corrupted SP20 autonomous chunk header.")
    n_ops, col_id = comp_data[4], comp_data[5]
    if n_ops == 0 or n_ops > SBW2_MAX_PIPELINE_DEPTH or len(comp_data) < 6 + n_ops:
        raise SharkUserError("Invalid SP20 operator pipeline length.")
    ops = tuple(comp_data[6 : 6 + n_ops])
    pay = comp_data[6 + n_ops :]
    if col_id == COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01:
        transformed = _decode_collector_rans_col01(pay, orig_len)
    elif col_id == COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01:
        transformed = _decode_collector_pyrlz_col02(pay, orig_len, dict_buf)
    elif col_id == COL_03_WORD_SONAR_1D_RW22_REF_06_03_01:
        transformed = _decode_collector_word_col03(pay, orig_len)
    elif col_id == COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01:
        transformed = _decode_collector_simple_c99("shark_worker_col_04_bwt_ctx_inv", pay, orig_len, "COL_04 BWT-Context")
    elif col_id == COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01:
        transformed = _decode_collector_simple_c99("shark_worker_col_05_vortex_wave_inv", pay, orig_len, "COL_05 Vortex-Wave")
    elif col_id == COL_06_LDR22_MAX_1D_RW22_REF_06_06_01:
        transformed = _decode_collector_simple_c99("shark_worker_col_06_ldr22_max_inv", pay, orig_len, "COL_06 LDR22-Max")
    else:
        raise SharkUserError(f"Unknown SP20 collector id: {col_id}")
    return apply_operator_pipeline_inverse(transformed, ops)

def _build_sbw2_iq_vectors_20(seal_sha512: str) -> list[tuple[str, bool, bytes]]:
    """Builds 20 deterministic test vectors: 8 Gold + 8 Holdout + 4 hash-seeded anti-overfit streams."""
    def _xs64(seed_u64: int, n_bytes: int) -> bytes:
        st = (seed_u64 & 0xFFFFFFFFFFFFFFFF) or 0x9E3779B97F4A7C15
        out = bytearray(n_bytes)
        for i in range(n_bytes):
            st ^= (st << 13) & 0xFFFFFFFFFFFFFFFF
            st ^= (st >> 7)
            st ^= (st << 17) & 0xFFFFFFFFFFFFFFFF
            out[i] = st & 0xFF
        return bytes(out)

    vecs: list[tuple[str, bool, bytes]] = [
        ("G01_JSON", True, b'{"id":1024,"name":"enshark_elp8","mode":"deterministic_integer_Z"}\n' * 64),
        ("G02_CCODE", True, b"static inline uint32_t rotl32(uint32_t x, int r) { return (x << r) | (x >> (32 - r)); }\n" * 64),
        ("G03_X86", True, b"".join(b"\x55\x48\x89\xE5\xE8" + struct.pack("<I", (i * 17) & 0xFFFFFFFF) + b"\x90\x5D\xC3" for i in range(512))),
        ("G04_FP32", True, b"".join(struct.pack("<I", 0x3F800000 | ((i * 7) & 0x007FFFFF)) for i in range(1024))),
        ("G05_PCM16", True, b"".join(struct.pack("<hh", ((i * 13) & 0xFFFF) - 32768, 32767 - ((i * 13) & 0xFFFF)) for i in range(2048))),
        ("G06_MESH", True, bytes((i * 3 + (i >> 4)) & 0xFF for i in range(4096))),
        ("G07_BITPL", True, bytes(((1 << (i & 7)) if (i % 3 == 0) else 0) for i in range(4096))),
        ("G08_RND", False, _xs64(0x9E3779B97F4A7C15, 4096)),
        ("H09_XML", True, b"<record id='42'><author>Noether</author><invariant>symmetry</invariant></record>\n" * 52),
        ("H10_CSV", True, b"2026-12-23;1024;4096;65536;131072;PASS\n" * 110),
        ("H11_LOG", True, b"[2026-12-23T06:00:00Z] INFO worker_col_01: block verified rc=0\n" * 68),
        ("H12_UTF8", True, "Leonhard Euler & Emmy Noether — Deterministische Kompressions-Invariante 2026.\n".encode("utf-8") * 50),
        ("H13_RLE", True, (b"\x00" * 128 + b"\xFF" * 64 + b"\x7F" * 64) * 16),
        ("H14_WAVE", True, bytes(((i * i + 5 * i) >> 3) & 0xFF for i in range(4096))),
        ("H15_MIXED", True, b"HEADER_BLOCK\n" * 64 + _xs64(0x123456789ABCDEF0, 1024) + b"FOOTER_BLOCK\n" * 64),
        ("H16_RND2", False, _xs64(0xD1B54A32D192ED03, 4096)),
    ]
    h_clean = (seal_sha512 or "").strip().lower()
    base_seed = int(h_clean[:16], 16) if len(h_clean) >= 16 else 0xA5A5A5A55A5A5A5A
    vecs.append(("A17_SEED_REP", True, (_xs64(base_seed ^ 0x1111, 64)) * 64))
    vecs.append(("A18_SEED_LIN", True, bytes(((i * ((base_seed & 15) + 3)) + ((base_seed >> 8) & 63)) & 0xFF for i in range(4096))))
    vecs.append(("A19_SEED_STR", True, b"".join(struct.pack("<I", (base_seed + i * 257) & 0xFFFFFFFF) for i in range(1024))))
    vecs.append(("A20_SEED_RND", False, _xs64(base_seed ^ 0x9E3779B97F4A7C15, 4096)))
    return vecs

def evaluate_sbw2_iq_bench_v1(brain: TetrahedronPyramidBrain, seal_sha512: str = "") -> dict[str, int | bool | list[int]]:
    """Deterministic pure-integer (Z, 0 float) 20-vector C99 benchmark -> SBW2-IQ in [70..170]."""
    vecs = _build_sbw2_iq_vectors_20(seal_sha512)
    sum_pred_saved = 0
    sum_oracle_saved = 0
    sum_orig_bytes = 0
    sum_comp_bytes = 0
    gate_hits = 0
    symmetry_violations = 0
    gold_savings: list[int] = []

    for idx, (_, is_comp, payload) in enumerate(vecs):
        n = len(payload)
        sum_orig_bytes += n
        s36 = extract_unified_geometry_physics_sensors_36(payload)
        out_n, out_p, _ = brain._infer_all_experts(s36)
        oracle_best = n
        for col_id, sc in (
            (COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01, 16),
            (COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01, 0),
            (COL_03_WORD_SONAR_1D_RW22_REF_06_03_01, 16),
            (COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01, 0),
            (COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01, 0),
        ):
            cb = _encode_any_collector(col_id, payload, sc, None)
            if cb is not None and (len(cb) + 6) < oracle_best:
                oracle_best = len(cb) + 6

        top, _, _ = brain.predict_pyramid_action(s36, mode="balanced")
        if top.action_index > 0 and out_n[top.action_index * 3] > out_p[top.action_index * 3] + 100:
            symmetry_violations += 1

        if top.collector_id == COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01:
            pred_bytes = n
        else:
            tr = apply_operator_pipeline_forward(payload, top.operators)
            sc = top.table_scale if top.table_scale > 0 else 16
            cb = _encode_any_collector(top.collector_id, tr, sc, None)
            pred_bytes = (len(cb) + 6 + len(top.operators)) if cb is not None else (n + 6)
            if pred_bytes >= n:
                pred_bytes = n

        sum_comp_bytes += pred_bytes
        if is_comp:
            sum_oracle_saved += max(0, n - oracle_best)
            sum_pred_saved += max(0, n - pred_bytes)
            if top.collector_id != COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01 and pred_bytes < n:
                gate_hits += 1
        else:
            if top.collector_id == COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01:
                gate_hits += 1
        if idx < 8:
            gold_savings.append(max(0, n - pred_bytes))

    oracle_eff_pm = max(0, min(1000, (1000 * sum_pred_saved) // max(1, sum_oracle_saved)))
    real_save_pm = max(0, min(1000, (1000 * max(0, sum_orig_bytes - sum_comp_bytes)) // max(1, sum_orig_bytes)))
    gate_acc_pm = (gate_hits * 1000) // len(vecs)

    v_scores: list[int] = []
    max_sat = 0
    for exp in (brain.expert_neg, brain.expert_pos, brain.expert_neu):
        act_h = 0
        for h in range(SBW2_HIDDEN_NEURON_COUNT):
            row = exp.w1[h]
            nz = sum(1 for v in row if v != 0)
            if nz > 0:
                act_h += 1
            sat = (sum(1 for v in row if abs(v) >= SBW2_MAX_WEIGHT_LAYER1) * 1000) // SBW2_INPUT_SENSOR_COUNT
            if sat > max_sat:
                max_sat = sat
        v_scores.append((act_h * 1000) // SBW2_HIDDEN_NEURON_COUNT)
    vitality_pm = sum(v_scores) // 3
    if max_sat > 850:
        vitality_pm = max(0, vitality_pm - (max_sat - 850))

    weighted_pm = 40 * oracle_eff_pm + 30 * real_save_pm + 15 * gate_acc_pm + 15 * vitality_pm
    iq_score = 70 + (weighted_pm // 1000)

    return {
        "iq": int(iq_score),
        "oracle_eff_pm": int(oracle_eff_pm),
        "real_save_pm": int(real_save_pm),
        "gate_acc_pm": int(gate_acc_pm),
        "vitality_pm": int(vitality_pm),
        "symmetry_ok": (symmetry_violations <= 2),
        "gold_savings": gold_savings,
    }




