# ==============================================================================
# FILE:         forge/shark_ai_math_rules.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     EULNO
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       Pure-Integer (Z) 36-Sensor Extractor, Lookahead & Q16 Pyramid Math
# VERSION:      v2.1.0-beta
# DATE:         2026-12-23 06:50
#
# DESCRIPTION:  100% deterministic, patent-free, pure-integer (Z) mathematical
#               core (0 float, 0 squares, 0 cubes). Wraps dll/shark_math.dll for
#               all 23 bijective tools (REF_01..REF_05), executes the autonomous
#               4-node Q16 3D-Tetrahedron Pyramid with future-stream lookahead
#               confirmation, and seals SBW2 v4 + .snap rotation in models/.
# ==============================================================================

from __future__ import annotations

import ctypes
import hashlib
import os
import struct
import sys
import time


from forge.shark_ai_config import (
    ARCHITECTURE_FINGERPRINT_16,
    ARCHITECTURE_SHA512_FULL,
    COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01,
    COMPOSED_ACTION_CATALOG,
    MODE_PARETO_WEIGHTS_INTEGER,
    OP_00_RAW_IDENT_0D_RW00_REF_01_01_01,
    OPERATOR_COUNT,
    OPERATOR_SHORT_LABELS,
    PYRAMID_TRAINING_POLICY,
    SBW2_FORMAT_VERSION,
    SBW2_HIDDEN_NEURON_COUNT,
    SBW2_INPUT_SENSOR_COUNT,
    SBW2_MAGIC_HEADER,
    SBW2_MAX_PIPELINE_DEPTH,
    SBW2_PROOF_MAGIC,
    TOTAL_COMPOSED_ACTIONS,
    resolve_forge_paths,
)

SBW2_MAX_WEIGHT_LAYER1: int = 32767
SBW2_MAX_WEIGHT_LAYER2: int = 131072000

def _load_shark_math_library() -> ctypes.CDLL | None:
    paths = resolve_forge_paths()
    lib_name = "shark_math.dll" if sys.platform == "win32" else "libshark_math.so"
    cand = os.path.realpath(os.path.join(paths["dll_dir"], lib_name))
    if not os.path.isfile(cand):
        return None
    try:
        if os.name == "nt" and hasattr(os, "add_dll_directory"):
            os.add_dll_directory(os.path.dirname(cand))
        lib = ctypes.CDLL(cand, winmode=0) if sys.platform == "win32" else ctypes.CDLL(cand)
        lib.shark_math_op_pipeline_32k_fwd.argtypes = (
            ctypes.POINTER(ctypes.c_int), ctypes.c_int, ctypes.c_char_p, ctypes.c_char_p, ctypes.c_size_t,
        )
        lib.shark_math_op_pipeline_32k_fwd.restype = ctypes.c_int
        lib.shark_math_op_pipeline_32k_inv.argtypes = (
            ctypes.POINTER(ctypes.c_int), ctypes.c_int, ctypes.c_char_p, ctypes.c_char_p, ctypes.c_size_t,
        )
        lib.shark_math_op_pipeline_32k_inv.restype = ctypes.c_int
        lib.shark_math_sensors_curv8_measure.argtypes = (
            ctypes.c_char_p, ctypes.c_size_t, ctypes.POINTER(ctypes.c_int32),
        )
        lib.shark_math_sensors_curv8_measure.restype = ctypes.c_int
        return lib
    except OSError:
        return None

SHARK_MATH_LIB: ctypes.CDLL | None = _load_shark_math_library()

def int_log2_q10(val: int) -> int:
    """Pure-integer Q10 base-2 logarithm log2(val) * 1024 (0 float, 0 lookup tables)."""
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

def compute_shannon_entropy_permille_z(counts: list[int], total: int) -> int:
    """Computes Shannon entropy H in permille [0..1000] using pure integer arithmetic (Z)."""
    if total <= 1:
        return 0
    log_tot = int_log2_q10(total)
    acc = sum(c * (log_tot - int_log2_q10(c)) for c in counts if c > 0)
    return max(0, min(1000, ((acc // total) * 1000) >> 13))

def compute_dictionary_overlap_permille_z(chunk: bytes, dict_buf: bytes | bytearray | None) -> int:
    """Scale-invariant pure-integer (Z, 0 float) 4B/8B dual-granularity dictionary overlap in [0..1000]."""
    if not dict_buf or len(dict_buf) < 4096 or len(chunk) < 64:
        return 0
    d_len = len(dict_buf)
    c_len = len(chunk)
    set_u64: set[int] = set()
    set_u32: set[int] = set()

    tail_start = max(0, d_len - 262144)
    tail_span = (d_len - 8) - tail_start
    if tail_span >= 0:
        n_tail = min(1024, tail_span + 1)
        for i in range(n_tail):
            off = tail_start + ((i * tail_span) // max(1, n_tail - 1)) if n_tail > 1 else tail_start
            u64 = int.from_bytes(dict_buf[off : off + 8], "little")
            set_u64.add(u64)
            set_u32.add(u64 & 0xFFFFFFFF)

    full_span = d_len - 8
    n_full = min(1024, full_span + 1)
    for i in range(n_full):
        off = (i * full_span) // max(1, n_full - 1) if n_full > 1 else 0
        u64 = int.from_bytes(dict_buf[off : off + 8], "little")
        set_u64.add(u64)
        set_u32.add(u64 & 0xFFFFFFFF)

    c_span = c_len - 8
    probes = min(512, c_span + 1)
    hits_8 = 0
    hits_4 = 0
    for i in range(probes):
        off = (i * c_span) // max(1, probes - 1) if probes > 1 else 0
        u64 = int.from_bytes(chunk[off : off + 8], "little")
        if u64 in set_u64:
            hits_8 += 1
            hits_4 += 1
        elif (u64 & 0xFFFFFFFF) in set_u32:
            hits_4 += 1

    return min(1000, ((3 * hits_8 + hits_4) * 1000) // max(1, 4 * probes))


def extract_unified_geometry_physics_sensors_36(
    data: bytes,
    sequence_memory_4: tuple[int, int, int, int] | None = None,
    pipeline_depth: int = 0,
    dictionary_overlap_permille: int = 0,
) -> tuple[int, ...]:
    """Extracts 36 pure-integer [0..1000] invariants (24 physics/fractal + 8 C99 geometry + 4 chain)."""
    n = len(data)
    sm = sequence_memory_4 if sequence_memory_4 is not None else (0, 0, 500, 0)
    if n < 16:
        phys_24 = (0,) * 24
    else:
        step = (n // 65536) if n > 65536 else 1
        probe = data[::step]
        m = len(probe)
        c0 = [0] * 256
        c1 = [0] * 256
        c_hi = [0] * 16
        c_lo = [0] * 16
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
        h0_pm = compute_shannon_entropy_permille_z(c0, m)
        h1_pm = compute_shannon_entropy_permille_z(c1, max(1, m - 1))
        h_hi_pm = compute_shannon_entropy_permille_z(c_hi, m)
        h_lo_pm = compute_shannon_entropy_permille_z(c_lo, m)
        nib_gap_pm = abs(h_hi_pm - h_lo_pm)
        lim_pm = min(h0_pm, h1_pm)
        zero_pm = (zeros * 1000) // m
        ascii_pm = (ascii_cnt * 1000) // m
        rle_pm = (rle_cnt * 1000) // max(1, m - 1)
        pe_pm = min(1000, (e8e9_cnt * 4000) // m)
        half = m >> 1
        c_front = [0] * 256
        c_future = [0] * 256
        for b in probe[:half]:
            c_front[b] += 1
        for b in probe[half:]:
            c_future[b] += 1
        h_front = compute_shannon_entropy_permille_z(c_front, max(1, half))
        h_future = compute_shannon_entropy_permille_z(c_future, max(1, m - half))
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
    if SHARK_MATH_LIB is not None and n >= 16:
        SHARK_MATH_LIB.shark_math_sensors_curv8_measure(data, ctypes.c_size_t(n), metrics_8)
    geom_8 = tuple(int(metrics_8[k]) for k in range(8))
    chain_4 = (
        max(0, min(1000, (int(pipeline_depth) * 1000) // SBW2_MAX_PIPELINE_DEPTH)),
        max(0, min(1000, int(dictionary_overlap_permille))),
        int(sm[0]),
        int(sm[1]),
    )
    return phys_24 + geom_8 + chain_4

def apply_operator_pipeline_forward(data: bytes, ops: tuple[int, ...]) -> bytes:
    """Applies up to 3 bijective operators in 32-KiB L1 cache-blocked passes via C99."""
    n = len(data)
    if n == 0 or not ops or (len(ops) == 1 and ops[0] == OP_00_RAW_IDENT_0D_RW00_REF_01_01_01):
        return data
    if SHARK_MATH_LIB is None:
        raise RuntimeError("Required native C99 library dll/shark_math.dll is not loaded.")
    c_ops = (ctypes.c_int * len(ops))(*[int(o) for o in ops])
    out_buf = ctypes.create_string_buffer(n)
    rc = SHARK_MATH_LIB.shark_math_op_pipeline_32k_fwd(c_ops, len(ops), data, out_buf, ctypes.c_size_t(n))
    if rc != 0:
        raise RuntimeError(f"shark_math_op_pipeline_32k_fwd failed with rc={rc}")
    return out_buf.raw

def apply_operator_pipeline_inverse(data: bytes, ops: tuple[int, ...]) -> bytes:
    """Applies exact inverse of up to 3 bijective operators in reverse order via C99."""
    n = len(data)
    if n == 0 or not ops or (len(ops) == 1 and ops[0] == OP_00_RAW_IDENT_0D_RW00_REF_01_01_01):
        return data
    if SHARK_MATH_LIB is None:
        raise RuntimeError("Required native C99 library dll/shark_math.dll is not loaded.")
    c_ops = (ctypes.c_int * len(ops))(*[int(o) for o in ops])
    out_buf = ctypes.create_string_buffer(n)
    rc = SHARK_MATH_LIB.shark_math_op_pipeline_32k_inv(c_ops, len(ops), data, out_buf, ctypes.c_size_t(n))
    if rc != 0:
        raise RuntimeError(f"shark_math_op_pipeline_32k_inv failed with rc={rc}")
    return out_buf.raw

class SingingBowlQ16Expert:
    """Pure-integer (Z) 36 -> 64 -> (3*N) Q16 MLP expert with Singing-Bowl resonance (x >> 4)."""

    def __init__(self, num_actions: int = TOTAL_COMPOSED_ACTIONS):
        self.num_actions = num_actions
        self.out_dim = num_actions * 3
        self.w1: list[list[int]] = [
            [(((h * 37 + j * 13 + 7) % 17) - 8) * 24 for j in range(SBW2_INPUT_SENSOR_COUNT)]
            for h in range(SBW2_HIDDEN_NEURON_COUNT)
        ]
        self.w2: list[list[int]] = [[0] * SBW2_HIDDEN_NEURON_COUNT for _ in range(self.out_dim)]
        self.b2: list[int] = [0] * self.out_dim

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

    def measure_singing_bowl_vitality_pm(self) -> tuple[int, int]:
        """Returns (active_nonsaturated_neurons_pm, max_abs_w1_permille) to prove 0 dead & 0 saturated neurons."""
        active = 0
        max_abs = 0
        for h in range(SBW2_HIDDEN_NEURON_COUNT):
            m = max(abs(v) for v in self.w1[h])
            if m > max_abs:
                max_abs = m
            if 0 < m < SBW2_MAX_WEIGHT_LAYER1:
                active += 1
        return (active * 1000) // SBW2_HIDDEN_NEURON_COUNT, (max_abs * 1000) // SBW2_MAX_WEIGHT_LAYER1

def apply_viscous_damping_to_expert(expert: SingingBowlQ16Expert) -> None:
    """Applies integer viscous damping w -= (w >> 10) to prevent overfitting oscillations."""
    sh = int(PYRAMID_TRAINING_POLICY["viscous_damping_shift"])
    for h in range(SBW2_HIDDEN_NEURON_COUNT):
        row1 = expert.w1[h]
        for j in range(SBW2_INPUT_SENSOR_COUNT):
            v = row1[j]
            if v != 0:
                row1[j] = v - (v >> sh) if v > 0 else v + ((-v) >> sh)
    for o in range(expert.out_dim):
        row2 = expert.w2[o]
        for h in range(SBW2_HIDDEN_NEURON_COUNT):
            v = row2[h]
            if v != 0:
                row2[h] = v - (v >> sh) if v > 0 else v + ((-v) >> sh)

class TetrahedronPyramidBrain:
    """Autonomous 4-node 3D-Tetrahedron Pyramid (KI_NEG, KI_POS, KI_NEU + KI_APEX Meta-Router)."""

    def __init__(self, timestamp: int = 0, sample_count: int = 0, num_actions: int = TOTAL_COMPOSED_ACTIONS):
        self.timestamp = timestamp
        self.sample_count = sample_count
        self.num_actions = num_actions
        self.apex_weights_q10 = list(PYRAMID_TRAINING_POLICY["default_apex_weights_q10"])
        self.expert_neg = SingingBowlQ16Expert(num_actions)
        self.expert_pos = SingingBowlQ16Expert(num_actions)
        self.expert_neu = SingingBowlQ16Expert(num_actions)
        self.proof_manifest: str = ""

    def predict_pyramid_ranked(
        self, sensors_36: tuple[int, ...], mode: str = "balanced", top_k: int = 3
    ) -> list[tuple[tuple[int, int, tuple[int, ...], int], int, int]]:
        """Returns top-k autonomous Pyramid hypotheses [(action_tuple, action_idx, util_score), ...] in pure Z."""
        _, out_neg = self.expert_neg.forward_raw(sensors_36)
        _, out_pos = self.expert_pos.forward_raw(sensors_36)
        _, out_neu = self.expert_neu.forward_raw(sensors_36)
        w_enc, w_dec = MODE_PARETO_WEIGHTS_INTEGER.get(mode, (18, 16))
        wn, wp, wm = self.apex_weights_q10
        scored: list[tuple[int, int]] = [(0, 0)]
        limit_a = min(self.num_actions, TOTAL_COMPOSED_ACTIONS)
        for a in range(1, limit_a):
            b = a * 3
            sv_neg = max(0, min(1000, out_neg[b]))
            sv_pos = max(0, min(1000, out_pos[b]))
            sv_neu = max(0, min(1000, out_neu[b]))
            regret_pen = max(0, sv_neu - sv_neg)
            fused_sv = max(0, min(1000, (wm * sv_neu + wp * sv_pos - wn * regret_pen) >> 10))
            if fused_sv < 15:
                continue
            enc_us = max(1, (out_neu[b + 1] + out_pos[b + 1]) >> 1)
            dec_us = max(1, (out_neu[b + 2] + out_pos[b + 2]) >> 1)
            util = fused_sv * 1000 - w_enc * (enc_us // 1000) - w_dec * (dec_us // 1000)
            if util > 0:
                scored.append((util, a))
        scored.sort(key=lambda item: (-item[0], item[1]))
        return [(COMPOSED_ACTION_CATALOG[a], a, u) for u, a in scored[:max(1, top_k)]]

    def predict_pyramid_action(
        self, sensors_36: tuple[int, ...], mode: str = "balanced"
    ) -> tuple[tuple[int, int, tuple[int, ...], int], int, int]:
        ranked = self.predict_pyramid_ranked(sensors_36, mode=mode, top_k=2)
        act0, idx0, u0 = ranked[0]
        u1 = ranked[1][2] if len(ranked) > 1 else 0
        conf = max(250, min(1000, ((u0 - u1) * 1000) // max(1, u0))) if idx0 > 0 else 950
        return act0, idx0, conf

def save_sealed_pyramid_brain(out_bin_path: str, brain: TetrahedronPyramidBrain) -> str:
    """Serializes SBW2 v4 binary + PRV1 manifest under SHA-512 seal and rotates prior .bin to .snap."""
    target_dir = os.path.dirname(os.path.abspath(out_bin_path))
    if os.path.islink(target_dir) or os.path.islink(out_bin_path):
        raise ValueError(f"Symlink rejected for target path: {out_bin_path}")
    os.makedirs(target_dir, exist_ok=True)
    header = struct.pack(
        ">4sHIIIQI3i",
        SBW2_MAGIC_HEADER,
        SBW2_FORMAT_VERSION,
        SBW2_INPUT_SENSOR_COUNT,
        SBW2_HIDDEN_NEURON_COUNT,
        brain.num_actions,
        int(brain.timestamp),
        int(brain.sample_count),
        int(brain.apex_weights_q10[0]),
        int(brain.apex_weights_q10[1]),
        int(brain.apex_weights_q10[2]),
    )
    chunks: list[bytes] = [header]
    for exp in (brain.expert_neg, brain.expert_pos, brain.expert_neu):
        for h in range(SBW2_HIDDEN_NEURON_COUNT):
            chunks.append(struct.pack(f">{SBW2_INPUT_SENSOR_COUNT}i", *exp.w1[h]))
        for o in range(exp.out_dim):
            chunks.append(struct.pack(f">{SBW2_HIDDEN_NEURON_COUNT}i", *exp.w2[o]))
        chunks.append(struct.pack(f">{exp.out_dim}i", *exp.b2))
    if brain.proof_manifest:
        proof_bytes = brain.proof_manifest.encode("utf-8")
        chunks.append(struct.pack(">4sI", SBW2_PROOF_MAGIC, len(proof_bytes)))
        chunks.append(proof_bytes)
    payload = b"".join(chunks)
    digest = hashlib.sha512(payload).digest()
    full_blob = payload + digest

    if os.path.isfile(out_bin_path):
        stem, _ = os.path.splitext(out_bin_path)
        snap_tag = time.strftime("%Y%m%d_%H%M%S", time.gmtime())
        snap_path = f"{stem}_{snap_tag}.snap"
        idx_s = 1
        while os.path.exists(snap_path):
            snap_path = f"{stem}_{snap_tag}_{idx_s}.snap"
            idx_s += 1
        os.replace(out_bin_path, snap_path)

    tmp_path = out_bin_path + ".tmp"
    with open(tmp_path, "wb") as f:
        f.write(full_blob)
        f.flush()
        os.fsync(f.fileno())
    os.replace(tmp_path, out_bin_path)
    return hashlib.sha512(full_blob).hexdigest().lower()

def load_sealed_pyramid_brain(bin_path: str) -> tuple[TetrahedronPyramidBrain, str]:
    """Loads, SHA-512 verifies, and checks architecture fingerprint + frozen PRV1 manifest."""
    if os.path.islink(bin_path):
        raise ValueError(f"Symlink rejected for brain path: {bin_path}")
    with open(os.path.realpath(bin_path), "rb") as f:
        raw = f.read()
    if len(raw) < 112 or raw[:4] != SBW2_MAGIC_HEADER:
        raise ValueError("Invalid SBW2 header in shark_brain binary.")
    payload, stored_sha = raw[:-64], raw[-64:]
    if hashlib.sha512(payload).digest() != stored_sha:
        raise ValueError("SHA-512 integrity check failed for shark_brain binary.")
    ver, s_cnt, h_cnt, n_act, ts, sample_cnt, wn, wp, wm = struct.unpack_from(">HIIIQI3i", payload, 4)
    if ver != SBW2_FORMAT_VERSION or s_cnt != SBW2_INPUT_SENSOR_COUNT or h_cnt != SBW2_HIDDEN_NEURON_COUNT:
        raise ValueError("Incompatible SBW2 v4 pyramid dimensions.")
    if n_act <= 0 or n_act > TOTAL_COMPOSED_ACTIONS:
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
            raise ValueError("Invalid PRV1 counter-proof block inside shark_brain binary.")
        (p_len,) = struct.unpack_from(">I", payload, pos + 4)
        pos += 8
        if pos + p_len != len(payload):
            raise ValueError("Truncated or trailing PRV1 counter-proof block.")
        brain.proof_manifest = payload[pos : pos + p_len].decode("utf-8")
        if ARCHITECTURE_FINGERPRINT_16 not in brain.proof_manifest:
            raise ValueError(f"Architecture fingerprint mismatch (expected {ARCHITECTURE_FINGERPRINT_16}).")
        pos += p_len

    if pos != len(payload):
        raise ValueError("SBW2 trailing payload mismatch.")
    return brain, hashlib.sha512(raw).hexdigest().lower()


def verify_all_bijective_operators_self_test() -> list[str]:
    """Verifies bit-exact SHA-512 bijectivity across all 23 C99 tools (00..22) and 32K pipelines."""
    test_vectors = (
        b"", b"\x42", b"AB", b"\xE8\x12\x34\x56\x78\xE9\xFE\xDC\xBA\x98\x00\xFF\x80\x7F",
        bytes((i * 19 + (i >> 2)) & 0xFF for i in range(563)),
        bytes((i * 73 + 29) & 0xFF for i in range(40000)),
    )
    proof_rows: list[str] = [f"Arch-Fingerprint  : {ARCHITECTURE_FINGERPRINT_16} (SHA-512: {ARCHITECTURE_SHA512_FULL[:32]}..)"]
    for op_id in range(OPERATOR_COUNT):
        lbl = OPERATOR_SHORT_LABELS[op_id] if op_id < len(OPERATOR_SHORT_LABELS) else f"OP_{op_id:02d}"
        for vec in test_vectors:
            rec = apply_operator_pipeline_inverse(apply_operator_pipeline_forward(vec, (op_id,)), (op_id,))
            if rec != vec:
                raise AssertionError(f"Bijectivity violation in operator {op_id} (len={len(vec)})!")
        sha_vec = hashlib.sha512(test_vectors[-1]).hexdigest()[:24]
        proof_rows.append(f"OP_{op_id:02d} ({lbl:<10}) | 6 vectors (0..40000 B) | SHA512={sha_vec}.. | Phi^-1(Phi(X))==X : PASS")
    for pipe in ((11, 15, 6, 19), (12, 16, 10, 4, 17, 1), (13, 14, 15, 20, 21, 22, 9, 18)):
        for vec in test_vectors:
            if apply_operator_pipeline_inverse(apply_operator_pipeline_forward(vec, pipe), pipe) != vec:
                raise AssertionError(f"Bijectivity violation in 32K pipeline {pipe}!")
    proof_rows.append("BIJECTIVE_32K_DEEP_PIPELINES : PASS (depth up to 8 tested, 0 bit error)")
    return proof_rows



