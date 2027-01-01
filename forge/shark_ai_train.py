# ==============================================================================
# FILE:         forge/shark_ai_train.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     EULNO
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       Autonomous 3D-Tetrahedron Pyramid AI Trainer & PRV1 Seal Builder
# VERSION:      v2.2.0-beta
# DATE:         2026-12-29 17:45
#
# DESCRIPTION:  Resumable, fingerprint-paired (<FP16>) pure-integer (Z) training
#               engine with parallel C99 combinatorial tool discovery across all
#               6 entropy collectors (COL_01..COL_06, depth 0..15, MDL net-gain
#               >= 2 B), 32-KiB lookahead confirmation, domain/fail/gold-gate
#               telemetry, binary header inspection, and SBW2 certificate export.
# ==============================================================================

from __future__ import annotations

import argparse
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
import ctypes
import hashlib
import json
import os
import random
import signal
import struct
import sys
import threading
import time

_ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if _ROOT_DIR not in sys.path:
    sys.path.insert(0, _ROOT_DIR)

from forge.shark_ai_config import (
    ARCHITECTURE_FINGERPRINT_16,
    ARCHITECTURE_SHA512_FULL,
    COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01,
    COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01,
    COL_03_WORD_SONAR_1D_RW22_REF_06_03_01,
    COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01,
    COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01,
    COL_06_LDR22_MAX_1D_RW22_REF_06_06_01,
    COMPOSED_ACTION_CATALOG,
    CORE_BASE_CLASSES,
    DOMAIN_GOLD_CLASSES,
    FUNDAMENTAL_ENTROPY_COLLECTORS,
    OP_00_RAW_IDENT_0D_RW00_REF_01_01_01,
    OPERATOR_COUNT,
    OPERATOR_SHORT_LABELS,
    PYRAMID_TRAINING_POLICY,
    RESUME_JOB_POLICY,
    SBW2_HIDDEN_NEURON_COUNT,
    SBW2_INPUT_SENSOR_COUNT,
    SBW2_LOOKAHEAD_WINDOW_BYTES,
    SBW2_MAX_PIPELINE_DEPTH,
    TOTAL_COMPOSED_ACTIONS,
    resolve_forge_paths,
)

from forge.shark_ai_math_rules import (
    SHARK_MATH_LIB,
    TetrahedronPyramidBrain,
    apply_operator_pipeline_forward,
    apply_viscous_damping_to_expert,
    compute_dictionary_overlap_permille_z,
    extract_unified_geometry_physics_sensors_36,
    load_sealed_pyramid_brain,
    save_sealed_pyramid_brain,
    verify_all_bijective_operators_self_test,
)


_STOP_REQUESTED: bool = False


def _set_win10_background_priority() -> None:
    if sys.platform == "win32":
        try:
            k32 = ctypes.windll.kernel32
            k32.SetPriorityClass(k32.GetCurrentProcess(), 0x00004000)
        except Exception:
            pass


def _signal_pause_handler(signum: int, frame: object) -> None:
    global _STOP_REQUESTED
    _STOP_REQUESTED = True
    print("\n[PAUSE] Ctrl+C received — finishing active job cleanly & sealing PRV1 brain...", flush=True)
def _load_worker_dll() -> ctypes.CDLL | None:
    paths = resolve_forge_paths()
    cand = os.path.realpath(os.path.join(paths["dll_dir"], "shark_worker.dll"))
    if not os.path.isfile(cand):
        return None
    try:
        if os.name == "nt" and hasattr(os, "add_dll_directory"):
            os.add_dll_directory(os.path.dirname(cand))
        lib = ctypes.CDLL(cand, winmode=0)
        lib.shark_worker_col_01_rans_ctx_fwd.argtypes = (
            ctypes.c_char_p, ctypes.c_int32, ctypes.c_uint8, ctypes.c_char_p, ctypes.c_int32,
        )
        lib.shark_worker_col_01_rans_ctx_fwd.restype = ctypes.c_int32
        lib.shark_worker_col_02_binary_pyrlz_fwd.argtypes = (
            ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32,
        )
        lib.shark_worker_col_02_binary_pyrlz_fwd.restype = ctypes.c_int32
        if hasattr(lib, "shark_worker_col_03_word_sonar_fwd"):
            lib.shark_worker_col_03_word_sonar_fwd.argtypes = (
                ctypes.c_char_p, ctypes.c_int32, ctypes.c_uint8, ctypes.c_char_p, ctypes.c_int32,
            )
            lib.shark_worker_col_03_word_sonar_fwd.restype = ctypes.c_int32
        for fn_name in ("shark_worker_col_04_bwt_ctx_fwd", "shark_worker_col_05_vortex_wave_fwd", "shark_worker_col_06_ldr22_max_fwd"):
            if hasattr(lib, fn_name):
                fn = getattr(lib, fn_name)
                fn.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
                fn.restype = ctypes.c_int32
        if hasattr(lib, "shark_worker_col_01_rans_ctx_dict_fwd"):
            lib.shark_worker_col_01_rans_ctx_dict_fwd.argtypes = (
                ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32, ctypes.c_uint8, ctypes.c_char_p, ctypes.c_int32,
            )
            lib.shark_worker_col_01_rans_ctx_dict_fwd.restype = ctypes.c_int32
        if hasattr(lib, "shark_worker_col_06_ldr22_dict_fwd"):
            lib.shark_worker_col_06_ldr22_dict_fwd.argtypes = (
                ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32,
            )
            lib.shark_worker_col_06_ldr22_dict_fwd.restype = ctypes.c_int32
        return lib

    except OSError:
        return None


WORKER_LIB: ctypes.CDLL | None = _load_worker_dll()
_THREAD_ARENA = threading.local()


def _format_action_label(action_idx: int, combo: list[int] | tuple[int, ...] | None = None) -> str:
    if action_idx <= 0 or action_idx >= TOTAL_COMPOSED_ACTIONS:
        return "RAW_BYPASS"
    _, col_id, ops, scale = COMPOSED_ACTION_CATALOG[action_idx]
    use_ops = tuple(combo) if combo else ops
    op_str = "+".join(OPERATOR_SHORT_LABELS[o] for o in use_ops if 0 <= o < OPERATOR_COUNT) or "IDENT"
    if col_id == COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01:
        col_str = f"RANS{scale}"
    elif col_id == COL_03_WORD_SONAR_1D_RW22_REF_06_03_01:
        col_str = "WSONAR"
    elif col_id == COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01:
        col_str = "BWTCTX"
    elif col_id == COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01:
        col_str = "VORTEX"
    elif col_id == COL_06_LDR22_MAX_1D_RW22_REF_06_06_01:
        col_str = "LDR22"
    else:
        col_str = "PYRLZ"
    return f"{op_str}+{col_str}"


def _get_thread_reusable_buffer(min_cap: int) -> ctypes.Array:
    buf = getattr(_THREAD_ARENA, "out_buf", None)
    cap = getattr(_THREAD_ARENA, "out_cap", 0)
    if buf is None or cap < min_cap:
        new_cap = max(min_cap, 1048576 + 65536)
        buf = ctypes.create_string_buffer(new_cap)
        _THREAD_ARENA.out_buf = buf
        _THREAD_ARENA.out_cap = new_cap
    return buf

def _measure_collector_bytes_and_us(data: bytes, col_id: int, scale: int, dict_buf: bytes | None = None) -> tuple[int, int]:
    n = len(data)
    if n == 0 or col_id == COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01:
        return n, 1
    if WORKER_LIB is None:
        raise RuntimeError("Required native C99 library dll/shark_worker.dll is not loaded.")
    t0 = time.perf_counter_ns()
    cap = n + 65536
    out_buf = _get_thread_reusable_buffer(cap)
    use_d = dict_buf if (dict_buf and len(dict_buf) >= 4096 and n >= 4096) else None
    if col_id == COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01:
        if use_d and hasattr(WORKER_LIB, "shark_worker_col_01_rans_ctx_dict_fwd"):
            rc = WORKER_LIB.shark_worker_col_01_rans_ctx_dict_fwd(
                use_d, ctypes.c_int32(len(use_d)), data, ctypes.c_int32(n), ctypes.c_uint8(scale), out_buf, ctypes.c_int32(cap),
            )
        else:
            rc = WORKER_LIB.shark_worker_col_01_rans_ctx_fwd(
                data, ctypes.c_int32(n), ctypes.c_uint8(scale), out_buf, ctypes.c_int32(cap),
            )
    elif col_id == COL_03_WORD_SONAR_1D_RW22_REF_06_03_01:
        rc = WORKER_LIB.shark_worker_col_03_word_sonar_fwd(
            data, ctypes.c_int32(n), ctypes.c_uint8(scale if scale > 0 else 16), out_buf, ctypes.c_int32(cap),
        )
    elif col_id == COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01:
        rc = WORKER_LIB.shark_worker_col_04_bwt_ctx_fwd(data, ctypes.c_int32(n), out_buf, ctypes.c_int32(cap))
    elif col_id == COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01:
        rc = WORKER_LIB.shark_worker_col_05_vortex_wave_fwd(data, ctypes.c_int32(n), out_buf, ctypes.c_int32(cap))
    elif col_id == COL_06_LDR22_MAX_1D_RW22_REF_06_06_01:
        if use_d and hasattr(WORKER_LIB, "shark_worker_col_06_ldr22_dict_fwd"):
            rc = WORKER_LIB.shark_worker_col_06_ldr22_dict_fwd(
                use_d, ctypes.c_int32(len(use_d)), data, ctypes.c_int32(n), out_buf, ctypes.c_int32(cap),
            )
        else:
            rc = WORKER_LIB.shark_worker_col_06_ldr22_max_fwd(data, ctypes.c_int32(n), out_buf, ctypes.c_int32(cap))
    else:
        rc = WORKER_LIB.shark_worker_col_02_binary_pyrlz_fwd(
            use_d, ctypes.c_int32(len(use_d) if use_d else 0), data, ctypes.c_int32(n), out_buf, ctypes.c_int32(cap),
        )
    comp_len = (int(rc) + 12) if 0 < rc < n else (n + 12)
    dt_us = max(1, (time.perf_counter_ns() - t0) // 1000)
    return comp_len, dt_us

def _measure_single_depth_actions(
    cur_data: bytes,
    seq_mem: tuple[int, int, int, int],
    depth: int,
    prev_best_bytes: int,
    rng: random.Random,
    workers: int,
    dict_buf: bytes | None = None,
) -> tuple[list[list[int]], tuple[int, ...], int, int, int, tuple[int, ...]]:
    """Measures all composed actions + blind combinatorial probes across all 6 collectors in parallel."""
    n = len(cur_data)
    min_gain = int(PYRAMID_TRAINING_POLICY.get("min_net_gain_bytes", 2))
    eff_dict = dict_buf if (depth == 0 and dict_buf and len(dict_buf) >= 4096 and n >= 4096) else None
    dict_ov_pm = compute_dictionary_overlap_permille_z(cur_data, eff_dict) if eff_dict is not None else 0
    s36 = extract_unified_geometry_physics_sensors_36(
        cur_data, sequence_memory_4=seq_mem, pipeline_depth=depth, dictionary_overlap_permille=dict_ov_pm,
    )
    targets: list[list[int]] = [[0, 1, 1] for _ in range(TOTAL_COMPOSED_ACTIONS)]
    best_a, best_sv, best_bytes = 0, 0, prev_best_bytes
    op_cache: dict[int, tuple[bytes, int]] = {OP_00_RAW_IDENT_0D_RW00_REF_01_01_01: (cur_data, 0)}

    for op_id in range(1, OPERATOR_COUNT):
        t_op0 = time.perf_counter_ns()
        tr = apply_operator_pipeline_forward(cur_data, (op_id,))
        op_cache[op_id] = (tr, max(1, (time.perf_counter_ns() - t_op0) // 1000))

    def _eval_action(a_idx: int) -> tuple[int, int, int, int]:
        _, col_id, ops, scale = COMPOSED_ACTION_CATALOG[a_idx]
        tr_buf, op_us = op_cache[ops[0]]
        c_bytes, c_us = _measure_collector_bytes_and_us(tr_buf, col_id, scale, eff_dict)
        gain_b = prev_best_bytes - c_bytes
        sv_pm = max(1, (gain_b * 1000) // max(1, n)) if gain_b >= min_gain else 0
        return a_idx, sv_pm, c_bytes, op_us + c_us

    with ThreadPoolExecutor(max_workers=max(1, workers)) as pool:
        for a_idx, sv_pm, c_bytes, tot_us in pool.map(_eval_action, range(1, TOTAL_COMPOSED_ACTIONS)):
            targets[a_idx] = [sv_pm, tot_us, max(1, (tot_us * 3) // 5)]
            if sv_pm > 0 and c_bytes < best_bytes:
                best_bytes, best_sv, best_a = c_bytes, sv_pm, a_idx

    best_combo: tuple[int, ...] = (COMPOSED_ACTION_CATALOG[best_a][2][0],) if best_a > 0 else ()
    n_probes = int(PYRAMID_TRAINING_POLICY.get("combinatorial_probes_per_chunk", 18))
    combos = [tuple(rng.sample(range(1, OPERATOR_COUNT), rng.choice((2, 3, 4, 5, 6, 7, 8)))) for _ in range(n_probes)]
    def _eval_combo(cb: tuple[int, ...]) -> tuple[tuple[int, ...], int, int, int, int, int]:
        t_c0 = time.perf_counter_ns()
        tr_c = apply_operator_pipeline_forward(cur_data, cb)
        c_op_us = max(1, (time.perf_counter_ns() - t_c0) // 1000)
        best_col_id, best_scale, best_cb_bytes, best_cb_us = 0, 0, prev_best_bytes + 1, c_op_us
        for col_id, scale in FUNDAMENTAL_ENTROPY_COLLECTORS:
            c_bytes, c_us = _measure_collector_bytes_and_us(tr_c, col_id, scale)
            if c_bytes < best_cb_bytes:
                best_cb_bytes, best_col_id, best_scale, best_cb_us = c_bytes, col_id, scale, c_op_us + c_us
        gain_b = prev_best_bytes - best_cb_bytes
        sv_c = max(1, (gain_b * 1000) // max(1, n)) if gain_b >= min_gain else 0
        return cb, best_col_id, best_scale, sv_c, best_cb_bytes, best_cb_us

    with ThreadPoolExecutor(max_workers=max(1, workers)) as pool:
        for cb, col_id, scale, sv_c, cb_bytes, tot_c_us in pool.map(_eval_combo, combos):
            if sv_c > 0 and cb_bytes < best_bytes:
                best_bytes, best_sv, best_combo = cb_bytes, sv_c, cb
                lead_op = cb[0]
                for a_idx in range(1, TOTAL_COMPOSED_ACTIONS):
                    cat_entry = COMPOSED_ACTION_CATALOG[a_idx]
                    if cat_entry[2] == (lead_op,) and cat_entry[1] == col_id and cat_entry[3] == scale:
                        targets[a_idx] = [sv_c, tot_c_us, max(1, (tot_c_us * 3) // 5)]
                        best_a = a_idx
                        break
    return targets, s36, best_a, best_sv, best_bytes, best_combo


def _ai_identify_stream_taxonomy(best_a: int, best_combo: tuple[int, ...], s36: tuple[int, ...], is_multi: bool) -> tuple[str, str]:
    """AI self-labels the stream from its empirical C99 winning tool & sensors -> (base_class, subgroup)."""
    if best_a <= 0:
        return CORE_BASE_CLASSES[0], DOMAIN_GOLD_CLASSES[7]
    core_cls_id, _, _, _ = COMPOSED_ACTION_CATALOG[best_a]
    lead_op = best_combo[0] if best_combo else 0
    if is_multi or s36[22] < 720:
        base_name = CORE_BASE_CLASSES[5]
    else:
        base_name = CORE_BASE_CLASSES.get(core_cls_id, CORE_BASE_CLASSES[2])

    if s36[6] >= 750 and s36[5] <= 15:
        base_name = CORE_BASE_CLASSES[5] if is_multi else CORE_BASE_CLASSES[1]
        sub = DOMAIN_GOLD_CLASSES[1] if (s36[4] > 160 or s36[8] > 50) else DOMAIN_GOLD_CLASSES[0]
    elif core_cls_id == 1 or lead_op in (18, 19):
        sub = DOMAIN_GOLD_CLASSES[1] if (s36[4] > 180 or s36[8] > 60) else DOMAIN_GOLD_CLASSES[0]
    elif lead_op == 12:
        sub = DOMAIN_GOLD_CLASSES[3]
    elif lead_op in (1, 2, 3, 4, 5, 9, 10, 21):
        sub = DOMAIN_GOLD_CLASSES[4]
    elif lead_op in (13, 14, 15, 22):
        sub = DOMAIN_GOLD_CLASSES[5]
    elif lead_op in (6, 16, 17, 20):
        sub = DOMAIN_GOLD_CLASSES[6]
    elif core_cls_id == 2 or lead_op in (7, 8, 11):
        sub = DOMAIN_GOLD_CLASSES[2]
    else:
        sub = DOMAIN_GOLD_CLASSES[7]
    return base_name, sub


def advance_stream_baton_z4(
    prev_baton: tuple[int, int, int, int], s36_depth0: tuple[int, ...], best_a: int, best_sv_pm: int, is_mixed: bool
) -> tuple[int, int, int, int]:
    """Bijective Z^4 stream baton transition across contiguous chunks without memory reset."""
    h0_pm = int(s36_depth0[1])
    h1_pm = int(s36_depth0[2])
    stat_pm = int(s36_depth0[22])
    prev_energy = int(prev_baton[2])
    raw_energy = min(1000, best_sv_pm + 250) if best_a > 0 else max(0, prev_energy >> 1)
    carried = (prev_energy + raw_energy) >> 1
    if is_mixed or stat_pm < 720:
        carried = (carried * max(350, stat_pm)) // 1000
    lead_op = COMPOSED_ACTION_CATALOG[best_a][2][0] if 0 < best_a < TOTAL_COMPOSED_ACTIONS else 0
    op_code = (lead_op * 1000) // OPERATOR_COUNT
    return h0_pm, h1_pm, max(0, min(1000, carried)), op_code

def measure_job_rollout_trajectory(
    job_id: str,
    anon_id: str,
    cluster_hint: str,
    ext: str,
    data: bytes,
    rng: random.Random,
    workers: int,
    is_multi: bool = False,
    incoming_baton: tuple[int, int, int, int] = (0, 0, 500, 0),
    dict_buf: bytes | None = None,
    chain_pos: int = 0,
) -> tuple[list[dict], tuple[int, int, int, int]]:
    """Measures sequential depth 0..15 rollout + 32-KiB lookahead with strict MDL byte monotonicity."""
    n = len(data)
    if n < 64:
        return [], (0, 0, 500, 0)
    min_gain = int(PYRAMID_TRAINING_POLICY.get("min_net_gain_bytes", 2))
    sha_in = hashlib.sha512(data).hexdigest()
    cur_data = data
    prev_best_bytes = n
    seq_mem = incoming_baton
    rows: list[dict] = []
    seen_hashes: set[str] = {sha_in}
    stop_reason = f"MaxDepth={SBW2_MAX_PIPELINE_DEPTH}"
    d0_s36: tuple[int, ...] | None = None
    d0_best_a, d0_best_sv, d0_mixed = 0, 0, is_multi
    for depth in range(SBW2_MAX_PIPELINE_DEPTH):
        targets, s36, best_a, best_sv, best_bytes, best_combo = _measure_single_depth_actions(
            cur_data, seq_mem, depth, prev_best_bytes, rng, workers, dict_buf=(dict_buf if depth == 0 else None)
        )
        gain_bytes = prev_best_bytes - best_bytes
        ai_base, ai_sub = _ai_identify_stream_taxonomy(best_a, best_combo, s36, is_multi)
        if depth == 0:
            d0_s36, d0_best_a, d0_best_sv = s36, best_a, best_sv
            d0_mixed = is_multi or (ai_base == CORE_BASE_CLASSES[5])
        detected_label = cluster_hint if cluster_hint.startswith("C0") else f"{ai_base} -> {ai_sub}"
        la_win = cur_data[: min(len(cur_data), SBW2_LOOKAHEAD_WINDOW_BYTES)]
        la_confirmed = False
        if best_a > 0 and best_combo:
            _, col_id, _, scale = COMPOSED_ACTION_CATALOG[best_a]
            la_tr = apply_operator_pipeline_forward(la_win, best_combo)
            la_comp, _ = _measure_collector_bytes_and_us(la_tr, col_id, scale)
            la_confirmed = la_comp < len(la_win)
        active_ops = tuple(o for o in best_combo if 0 < o < OPERATOR_COUNT)
        if depth > 0 and (best_a == 0 or not active_ops or gain_bytes < min_gain):
            stop_reason = f"Lyapunov-Converged (next gain {max(0, gain_bytes)} B < {min_gain} B)"
            break
        next_data = apply_operator_pipeline_forward(cur_data, active_ops) if active_ops else cur_data
        next_sha = hashlib.sha512(next_data).hexdigest()
        if depth > 0 and next_sha in seen_hashes:
            stop_reason = "Lyapunov-StateCycle (transformed state already visited)"
            break
        rows.append({
            "arch_fp": ARCHITECTURE_FINGERPRINT_16,
            "job_id": job_id,
            "anon_id": anon_id,
            "ai_base_class": ai_base,
            "ai_subgroup": ai_sub,
            "cluster": detected_label,
            "depth": depth,
            "ext": ext,
            "bytes": len(cur_data),
            "sha512_in": sha_in,
            "best_action": best_a,
            "best_combo": list(active_ops if active_ops else best_combo),
            "best_save_pm": best_sv,
            "lookahead_confirmed": la_confirmed,
            "chain_pos": int(chain_pos),
            "baton_in": list(incoming_baton),
            "sensors_36": list(s36),
            "targets": targets,
        })
        if best_a == 0 or not active_ops or gain_bytes < min_gain or next_sha in seen_hashes:
            stop_reason = "RAW_BYPASS (incompressible)" if best_a == 0 else (
                "DirectCollector (IDENT optimal)" if not active_ops else (
                    f"Lyapunov-Converged (gain {max(0, gain_bytes)} B < {min_gain} B)" if gain_bytes < min_gain else "Lyapunov-StateCycle"
                )
            )
            break
        seen_hashes.add(next_sha)
        cur_data = next_data
        prev_best_bytes = best_bytes
        seq_mem = (s36[1], s36[2], min(1000, best_sv + 250), (active_ops[-1] * 1000) // OPERATOR_COUNT)
    if rows:
        rows[0]["chain_depth"] = len(rows)
        rows[0]["stop_reason"] = stop_reason
    next_baton = advance_stream_baton_z4(incoming_baton, d0_s36, d0_best_a, d0_best_sv, d0_mixed) if d0_s36 is not None else (0, 0, 500, 0)
    return rows, next_baton

def _load_jobs_catalog(jobs_path: str) -> list[dict]:
    if not os.path.isfile(jobs_path):
        return []
    with open(jobs_path, "r", encoding="utf-8") as f:
        raw = json.load(f)
    return list(raw.get("jobs") or []) if isinstance(raw, dict) else (list(raw) if isinstance(raw, list) else [])

def _load_existing_measurements(meas_path: str) -> tuple[set[str], list[dict]]:
    done_jobs: set[str] = set()
    records: list[dict] = []
    if not os.path.isfile(meas_path):
        return done_jobs, records
    with open(meas_path, "r", encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            try:
                rec = json.loads(line)
            except json.JSONDecodeError:
                continue
            if rec.get("arch_fp") != ARCHITECTURE_FINGERPRINT_16:
                continue
            s36_chk = rec.get("sensors_36") or []
            if len(s36_chk) != SBW2_INPUT_SENSOR_COUNT:
                continue
            if int(rec.get("chain_pos", 0)) > 0 and int(s36_chk[33]) == 0 and int(rec.get("bytes", 0)) >= 65536 and str(rec.get("ext", "")) != "mixed":
                continue
            records.append(rec)
            if rec.get("job_id"):
                done_jobs.add(str(rec["job_id"]))
    return done_jobs, records


def _read_job_slice(job: dict) -> tuple[str, str, str, str, bytes, bool] | None:
    cluster_hint = str(job.get("cluster") or "")
    steps = job.get("steps") or []
    is_multi = False
    if steps and isinstance(steps[0], dict):
        st = steps[0]
        slices = st.get("slices") or []
        if not slices:
            return None
        is_multi = len(slices) > 1
        chunks: list[bytes] = []
        total_read = 0
        for sl_entry in slices:
            if total_read >= 2097152:
                break
            p_s, off_s, len_s = str(sl_entry[0]), int(sl_entry[1]), min(int(sl_entry[2]), 2097152 - total_read)
            if not p_s or len_s < 64 or not os.path.isfile(p_s):
                return None
            try:
                with open(p_s, "rb") as f:
                    f.seek(max(0, off_s))
                    part = f.read(len_s)
            except OSError:
                return None
            if len(part) < 64:
                return None
            chunks.append(part)
            total_read += len(part)
        data = b"".join(chunks)
        anon_id = str(st.get("anon_id") or "")
        ext = str(st.get("ext") or os.path.splitext(str(slices[0][0]))[1].lower())
    else:
        path = str(job.get("path") or job.get("file") or "")
        offset = int(job.get("offset", 0))
        length = min(int(job.get("length", 262144)), 524288)
        if not path or length < 64 or not os.path.isfile(path):
            return None
        try:
            with open(path, "rb") as f:
                f.seek(max(0, offset))
                data = f.read(length)
        except OSError:
            return None
        anon_id = hashlib.sha256(f"{path}:{offset}".encode("utf-8")).hexdigest()[:20]
        ext = os.path.splitext(path)[1].lower()
    if len(data) < 64:
        return None
    jid = str(job.get("job_id") or job.get("id") or anon_id[:10])
    if not anon_id:
        anon_id = hashlib.sha256(data[:4096]).hexdigest()[:20]
    return jid, anon_id, cluster_hint, ext, data, is_multi

def _build_8domain_gold_records(rng: random.Random, workers: int) -> list[dict]:
    v1 = b'{"id":1024,"name":"enshark_elp8","mode":"deterministic_integer_Z"}\n' * 64
    v2 = b"static inline uint32_t rotl32(uint32_t x, int r) { return (x << r) | (x >> (32 - r)); }\n" * 64
    v3 = b"".join(b"\x55\x48\x89\xE5\xE8" + struct.pack("<I", (i * 17) & 0xFFFFFFFF) + b"\x90\x5D\xC3" for i in range(512))
    v4 = b"".join(struct.pack("<I", 0x3F800000 | ((i * 7) & 0x007FFFFF)) for i in range(1024))
    v5 = b"".join(struct.pack("<hh", ((i * 13) & 0xFFFF) - 32768, 32767 - ((i * 13) & 0xFFFF)) for i in range(2048))
    v6 = bytes((i * 3 + (i >> 4)) & 0xFF for i in range(4096))
    v7 = bytes(((1 << (i & 7)) if (i % 3 == 0) else 0) for i in range(4096))
    st = 0x9E3779B97F4A7C15
    v8 = bytearray(4096)
    for i in range(4096):
        st ^= (st << 13) & 0xFFFFFFFFFFFFFFFF
        st ^= (st >> 7)
        st ^= (st << 17) & 0xFFFFFFFFFFFFFFFF
        v8[i] = st & 0xFF
    gold_rows: list[dict] = []
    specs = ((".json", v1), (".c", v2), (".exe", v3), (".fp32", v4), (".wav", v5), (".mesh", v6), (".bpl", v7), (".rnd", bytes(v8)))
    for idx, (ext, vec) in enumerate(specs):
        dom = DOMAIN_GOLD_CLASSES[idx]
        r_list, _ = measure_job_rollout_trajectory(f"GOLD_{idx + 1:02d}", f"gold_{idx + 1:02d}", dom, ext, vec, rng, workers)
        if r_list:
            gold_rows.append(r_list[0])
    return gold_rows

def _bind_c99_epoch_and_val():
    if SHARK_MATH_LIB is None:
        raise RuntimeError("Required native C99 library dll/shark_math.dll is not loaded.")
    ep = SHARK_MATH_LIB.shark_math_pyramid_q16_train_epoch_full
    ep.argtypes = (
        ctypes.POINTER(ctypes.c_int32), ctypes.POINTER(ctypes.c_int32), ctypes.POINTER(ctypes.c_int32),
        ctypes.POINTER(ctypes.c_int32), ctypes.POINTER(ctypes.c_int32), ctypes.POINTER(ctypes.c_int32),
        ctypes.POINTER(ctypes.c_int32), ctypes.POINTER(ctypes.c_int32), ctypes.POINTER(ctypes.c_int32),
        ctypes.POINTER(ctypes.c_int32), ctypes.POINTER(ctypes.c_int32),
        ctypes.POINTER(ctypes.c_int32), ctypes.POINTER(ctypes.c_int32),
        ctypes.POINTER(ctypes.c_int32), ctypes.POINTER(ctypes.c_int32),
        ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int,
    )
    ep.restype = ctypes.c_int
    ev = SHARK_MATH_LIB.shark_math_pyramid_q16_eval_val
    ev.argtypes = (
        ctypes.POINTER(ctypes.c_int32), ctypes.POINTER(ctypes.c_int32), ctypes.POINTER(ctypes.c_int32),
        ctypes.POINTER(ctypes.c_int32), ctypes.POINTER(ctypes.c_int32),
        ctypes.POINTER(ctypes.c_int32), ctypes.c_int, ctypes.c_int, ctypes.c_int,
    )
    ev.restype = ctypes.c_int
    return ep, ev

def _summarize_domains_and_fails(records: list[dict], skipped_slices: int) -> list[str]:
    by_dom: dict[str, list[dict]] = defaultdict(list)
    bypass_cnt = 0
    for r in records:
        by_dom[str(r.get("cluster") or "C00_GENERIC")].append(r)
        if int(r.get("best_action", 0)) == 0:
            bypass_cnt += 1
    lines = [
        f"Stream-Fails/Skip : SkippedUnreadable={skipped_slices} | UncompressibleBypass={bypass_cnt}/{len(records)}",
        "Domain Breakdown  :",
    ]
    for dom in sorted(by_dom.keys()):
        d_rows = by_dom[dom]
        avg_sv = sum(int(x.get("best_save_pm", 0)) for x in d_rows) // max(1, len(d_rows))
        la_ok = sum(1 for x in d_rows if x.get("lookahead_confirmed"))
        top_act = max(set(int(x.get("best_action", 0)) for x in d_rows), key=lambda a: sum(1 for x in d_rows if int(x.get("best_action", 0)) == a))
        lines.append(
            f"  - {dom:<24} | Samples={len(d_rows):>5} | AvgSave={avg_sv:3d}pm | LA={la_ok}/{len(d_rows)} | Top={_format_action_label(top_act)}"
        )
    return lines

def _is_deterministic_train_sample(anon_id: str, train_split_pm: int) -> bool:
    h_int = int(hashlib.sha512(anon_id.encode("utf-8")).hexdigest()[:8], 16)
    return (h_int % 1000) < train_split_pm


def _compute_expert_l1_drift_pm(prev_w1: list[list[int]] | None, prev_w2: list[list[int]] | None, exp) -> tuple[int, int]:
    if prev_w1 is None or prev_w2 is None:
        return 1000, 1000
    d1 = sum(abs(int(exp.w1[h][j]) - int(prev_w1[h][j])) for h in range(SBW2_HIDDEN_NEURON_COUNT) for j in range(SBW2_INPUT_SENSOR_COUNT))
    m1 = sum(abs(int(exp.w1[h][j])) for h in range(SBW2_HIDDEN_NEURON_COUNT) for j in range(SBW2_INPUT_SENSOR_COUNT))
    d2 = sum(abs(int(exp.w2[o][h]) - int(prev_w2[o][h])) for o in range(exp.out_dim) for h in range(SBW2_HIDDEN_NEURON_COUNT))
    m2 = sum(abs(int(exp.w2[o][h])) for o in range(exp.out_dim) for h in range(SBW2_HIDDEN_NEURON_COUNT))
    return (d1 * 1000) // max(1, m1), (d2 * 1000) // max(1, m2)


def train_pyramid_from_records(
    records: list[dict], op_rows: list[str], epochs: int, workers: int, skipped_slices: int = 0, seed: int = 20261222, quiet: bool = False
) -> tuple[TetrahedronPyramidBrain, dict]:
    rng = random.Random(seed)
    gold_rows = _build_8domain_gold_records(rng, workers)
    all_rows = [r for r in records if len(r.get("sensors_36", ())) == SBW2_INPUT_SENSOR_COUNT and len(r.get("targets", ())) == TOTAL_COMPOSED_ACTIONS]
    split_pm = int(PYRAMID_TRAINING_POLICY["train_split_permille"])
    train_raw = [r for r in all_rows if _is_deterministic_train_sample(str(r.get("anon_id") or r.get("job_id") or ""), split_pm)]
    val_raw = [r for r in all_rows if not _is_deterministic_train_sample(str(r.get("anon_id") or r.get("job_id") or ""), split_pm)]
    if len(train_raw) < 2:
        train_raw = all_rows[:]
    if len(val_raw) < 2:
        val_raw = all_rows[: max(2, min(8, len(all_rows)))]
    retention_set = train_raw[: min(64, len(train_raw))]

    ep_fn, ev_fn = _bind_c99_epoch_and_val()
    brain = TetrahedronPyramidBrain(timestamp=int(time.time()), sample_count=len(all_rows), num_actions=TOTAL_COMPOSED_ACTIONS)
    c_s = (ctypes.c_int32 * (len(train_raw) * SBW2_INPUT_SENSOR_COUNT))(*[int(v) for r in train_raw for v in r["sensors_36"]])
    c_t = (ctypes.c_int32 * (len(train_raw) * TOTAL_COMPOSED_ACTIONS * 3))(*[int(v) for r in train_raw for a in r["targets"] for v in a])
    c_ta = (ctypes.c_int32 * len(train_raw))(*[int(r["best_action"]) for r in train_raw])
    c_tsv = (ctypes.c_int32 * len(train_raw))(*[int(r["best_save_pm"]) for r in train_raw])
    c_w = (ctypes.c_int32 * len(train_raw))(*([1] * len(train_raw)))
    c_vs = (ctypes.c_int32 * (len(val_raw) * SBW2_INPUT_SENSOR_COUNT))(*[int(v) for r in val_raw for v in r["sensors_36"]])
    c_vt = (ctypes.c_int32 * (len(val_raw) * TOTAL_COMPOSED_ACTIONS * 3))(*[int(v) for r in val_raw for a in r["targets"] for v in a])
    c_vi = (ctypes.c_int32 * len(val_raw))(*range(len(val_raw)))

    def _bufs(exp):
        return (
            (ctypes.c_int32 * (SBW2_HIDDEN_NEURON_COUNT * SBW2_INPUT_SENSOR_COUNT))(*[v for row in exp.w1 for v in row]),
            (ctypes.c_int32 * (exp.out_dim * SBW2_HIDDEN_NEURON_COUNT))(*[v for row in exp.w2 for v in row]),
            (ctypes.c_int32 * exp.out_dim)(*exp.b2),
        )

    def _sync(exp, b):
        for h in range(SBW2_HIDDEN_NEURON_COUNT):
            exp.w1[h] = [int(b[0][h * SBW2_INPUT_SENSOR_COUNT + j]) for j in range(SBW2_INPUT_SENSOR_COUNT)]
        for o in range(exp.out_dim):
            exp.w2[o] = [int(b[1][o * SBW2_HIDDEN_NEURON_COUNT + h]) for h in range(SBW2_HIDDEN_NEURON_COUNT)]
        exp.b2 = [int(b[2][o]) for o in range(exp.out_dim)]

    bn, bp, bm = _bufs(brain.expert_neg), _bufs(brain.expert_pos), _bufs(brain.expert_neu)
    best_val, best_ep, best_snap, hist = -1, 0, None, []
    patience = int(PYRAMID_TRAINING_POLICY.get("epoch_early_stop_patience", 25))
    min_ep = int(PYRAMID_TRAINING_POLICY.get("epoch_early_stop_min_ep", 35))
    for epoch in range(1, max(1, epochs) + 1):
        sh = 8 if epoch <= 25 else (9 if epoch <= 60 else (10 if epoch <= 95 else 11))
        order = list(range(len(train_raw)))
        rng.shuffle(order)
        c_ord = (ctypes.c_int32 * len(train_raw))(*order)
        hard = int(ep_fn(bn[0], bn[1], bn[2], bp[0], bp[1], bp[2], bm[0], bm[1], bm[2], c_s, c_t, c_ta, c_tsv, c_w, c_ord, len(train_raw), TOTAL_COMPOSED_ACTIONS, sh, 1 if (epoch == 1 or epoch % 10 == 0) else 0))
        _sync(brain.expert_neg, bn); _sync(brain.expert_pos, bp); _sync(brain.expert_neu, bm)
        apply_viscous_damping_to_expert(brain.expert_neg); apply_viscous_damping_to_expert(brain.expert_pos); apply_viscous_damping_to_expert(brain.expert_neu)
        bn, bp, bm = _bufs(brain.expert_neg), _bufs(brain.expert_pos), _bufs(brain.expert_neu)
        vacc = int(ev_fn(bm[0], bm[1], bm[2], c_vs, c_vt, c_vi, len(val_raw), len(val_raw), TOTAL_COMPOSED_ACTIONS))
        if vacc > best_val + 1 or best_snap is None:
            best_val = max(best_val, vacc)
            best_ep = epoch
            best_snap = ([r[:] for r in brain.expert_neg.w1], [r[:] for r in brain.expert_neg.w2], brain.expert_neg.b2[:], [r[:] for r in brain.expert_pos.w1], [r[:] for r in brain.expert_pos.w2], brain.expert_pos.b2[:], [r[:] for r in brain.expert_neu.w1], [r[:] for r in brain.expert_neu.w2], brain.expert_neu.b2[:])
        if not quiet and (epoch == 1 or epoch % 10 == 0 or epoch == epochs):
            line = f"| Epoch {epoch:03d}/{epochs:03d} | KI_NEG Replay: {hard:04d}/{len(train_raw):04d} | KI_NEU ValAcc: {vacc:4d} pm (Best: {best_val:4d} pm) |"
            print(line, flush=True)
            hist.append(line)
        if epoch >= min_ep and (epoch - best_ep) >= patience:
            if not quiet:
                line = f"| Early-Stop @ Epoch {epoch:03d} (Best Ep {best_ep:03d}, ValAcc={best_val:4d} pm) |"
                print(line, flush=True)
                hist.append(line)
            break

    if best_snap is not None:
        (brain.expert_neg.w1, brain.expert_neg.w2, brain.expert_neg.b2, brain.expert_pos.w1, brain.expert_pos.w2, brain.expert_pos.b2, brain.expert_neu.w1, brain.expert_neu.w2, brain.expert_neu.b2) = best_snap

    best_apex, best_t1 = list(brain.apex_weights_q10), -1
    for cand_apex in ((256, 256, 512), (350, 350, 324), (420, 260, 344), (220, 440, 364), (500, 200, 324)):
        brain.apex_weights_q10 = list(cand_apex)
        t1 = sum(1 for r in val_raw if max(int(x[0]) for x in r["targets"]) - int(r["targets"][brain.predict_pyramid_action(tuple(int(v) for v in r["sensors_36"]))[1]][0]) <= 35)
        if t1 > best_t1:
            best_t1, best_apex = t1, list(cand_apex)
    brain.apex_weights_q10 = best_apex
    apex_pm = (best_t1 * 1000) // max(1, len(val_raw))
    ret_pm = (sum(1 for r in retention_set if max(int(x[0]) for x in r["targets"]) - int(r["targets"][brain.predict_pyramid_action(tuple(int(v) for v in r["sensors_36"]))[1]][0]) <= 35) * 1000) // max(1, len(retention_set))
    la_pm = (sum(1 for r in all_rows if r.get("lookahead_confirmed")) * 1000) // max(1, len(all_rows))
    vn, sn = brain.expert_neg.measure_singing_bowl_vitality_pm()
    vp, sp = brain.expert_pos.measure_singing_bowl_vitality_pm()
    vm, sm = brain.expert_neu.measure_singing_bowl_vitality_pm()

    gold_lines: list[str] = ["8-Domain GoldGate :"]
    gold8_ok = True
    for gr in gold_rows:
        _, pred_a, conf = brain.predict_pyramid_action(tuple(int(v) for v in gr["sensors_36"]))
        true_best = max(int(x[0]) for x in gr["targets"])
        pred_sv = int(gr["targets"][pred_a][0])
        g_ok = (pred_a == 0) if true_best == 0 else (pred_sv > 0)
        if not g_ok:
            gold8_ok = False
        gold_lines.append(
            f"  - {gr['cluster']:<22} | Pred={_format_action_label(pred_a):<18} ({pred_sv:3d}pm / Opt {true_best:3d}pm) | Conf={conf:4d}pm | {'PASS' if g_ok else 'FAIL'}"
        )

    def _summarize_math_lever_discoveries(rows_in: list[dict]) -> list[str]:
        op_hits: dict[int, int] = defaultdict(int)
        depth_hist: dict[int, int] = defaultdict(int)
        multi_chains: dict[str, tuple[int, int]] = {}
        by_job: dict[str, list[dict]] = defaultdict(list)
        for r in rows_in:
            by_job[str(r.get("job_id") or "")].append(r)
        for j_rows in by_job.values():
            j_rows.sort(key=lambda x: int(x.get("depth", 0)))
            d_cnt = len(j_rows)
            depth_hist[d_cnt] += 1
            full_ops: list[int] = []
            max_sv = 0
            for jr in j_rows:
                max_sv = max(max_sv, int(jr.get("best_save_pm", 0)))
                for x in (jr.get("best_combo") or ()):
                    oi = int(x)
                    if 0 < oi < OPERATOR_COUNT:
                        full_ops.append(oi)
                        op_hits[oi] += 1
            if len(full_ops) >= 2:
                sig = "+".join(OPERATOR_SHORT_LABELS[o] for o in full_ops)
                prev_cnt, prev_max = multi_chains.get(sig, (0, 0))
                multi_chains[sig] = (prev_cnt + 1, max(prev_max, max_sv))

        used_str = " | ".join(f"{OPERATOR_SHORT_LABELS[o]}({op_hits[o]})" for o in sorted(op_hits.keys(), key=lambda x: -op_hits[x])) or "none"
        unused_str = " | ".join(OPERATOR_SHORT_LABELS[o] for o in range(1, OPERATOR_COUNT) if op_hits[o] == 0) or "ALL 22 LEVERS DISCOVERED!"
        depth_str = ", ".join(f"D={d}:{depth_hist[d]}" for d in sorted(depth_hist.keys())) or "none"
        top_chains = sorted(multi_chains.items(), key=lambda kv: (-kv[1][1], -kv[1][0]))[:8]
        out = [
            "Math Discovery    :",
            f"  - Depth Histogram : {depth_str}",
            f"  - Active Levers   : {used_str}",
            f"  - Unused Levers   : {unused_str}",
        ]
        for sig, (cnt, max_sv) in top_chains:
            out.append(f"  - Formula Bridge  : {sig:<44} | Hits={cnt:>4} | PeakSave={max_sv:3d}pm")
        return out

    dom_lines = _summarize_domains_and_fails(all_rows, skipped_slices)
    disc_lines = _summarize_math_lever_discoveries(all_rows)
 
    dom_counts: dict[str, int] = defaultdict(int)
    for r in all_rows:
        if int(r.get("depth", 0)) == 0:
            dom_counts[str(r.get("ai_subgroup") or "")] += 1
    min_dom_s = int(PYRAMID_TRAINING_POLICY.get("saturation_domain_min_samples", 50))
    quorum_cnt = sum(1 for d in DOMAIN_GOLD_CLASSES if dom_counts.get(d, 0) >= min_dom_s)

    brain.proof_manifest = "\n".join([
        "==============================================================================",
        f"ENSHARK SEALED PRV1 COUNTER-PROOF | FP={ARCHITECTURE_FINGERPRINT_16}",
        "==============================================================================",
        f"Arch-SHA512       : {ARCHITECTURE_SHA512_FULL}",
        f"Trained Samples   : {len(all_rows)} (Train: {len(train_raw)} | Val: {len(val_raw)})",
        f"KI_APEX Weights   : Q10(neg={brain.apex_weights_q10[0]}, pos={brain.apex_weights_q10[1]}, neu={brain.apex_weights_q10[2]})",
        f"Validation Proof  : KI_NEU={best_val} pm | KI_APEX={apex_pm} pm | LookaheadConfirm={la_pm} pm",
        f"Anti-Forgetting   : Retention Anchor ({len(retention_set)} samples) = {ret_pm} pm",
        f"Singing-Bowl Q16  : Vital[NEG={vn}pm, POS={vp}pm, NEU={vm}pm] | SatMax[NEG={sn}pm, POS={sp}pm, NEU={sm}pm]",
        *dom_lines,
        *disc_lines,
        *gold_lines,
        "------------------------------------------------------------------------------",
        *hist,
        "------------------------------------------------------------------------------",
        *op_rows,
        "==============================================================================",
    ]) + "\n"
    metrics = {
        "samples": len(all_rows),
        "val_hit_pm": best_val,
        "apex_pm": apex_pm,
        "gold8_ok": gold8_ok,
        "domain_quorum": quorum_cnt,
    }
    return brain, metrics

def _write_proof_reports(paths: dict[str, str], brain: TetrahedronPyramidBrain, seal_sha: str, op_rows: list[str]) -> None:
    with open(paths["report_txt"], "w", encoding="utf-8") as f:
        f.write(f"SHA-512 SEAL      : {seal_sha}\n" + brain.proof_manifest)
    with open(paths["proof_log"], "w", encoding="utf-8") as f:
        f.write(f"SHA-512 SEAL      : {seal_sha}\n" + "\n".join(op_rows) + "\n")
    with open(paths["live_log"], "a", encoding="utf-8") as lf:
        lf.write(f"\nSHA-512 SEAL      : {seal_sha}\n" + brain.proof_manifest)

def _find_latest_snap_bin(models_dir: str, fp16: str) -> str:
    if not os.path.isdir(models_dir):
        return ""
    prefix = f"shark_brain_{fp16}_"
    snaps = [os.path.join(models_dir, fn) for fn in os.listdir(models_dir) if fn.startswith(prefix) and fn.endswith(".snap")]
    snaps.sort(key=lambda p: os.path.getmtime(p), reverse=True)
    return snaps[0] if snaps else ""

def _measure_sbw2_iq_for_file(bin_path: str, seal_sha: str) -> dict:
    cmd_dir = os.path.join(_ROOT_DIR, "commands")
    if cmd_dir not in sys.path:
        sys.path.insert(0, cmd_dir)
    from shark_ai_brain import evaluate_sbw2_iq_bench_v1, load_sealed_pyramid_brain as load_cmd_brain
    cmd_brain, _ = load_cmd_brain(bin_path)
    return evaluate_sbw2_iq_bench_v1(cmd_brain, seal_sha)

def _resolve_target_bin(raw_opt: str, paths: dict[str, str]) -> str:
    cand = paths["brain_bin"] if raw_opt == "__AUTO__" else raw_opt
    return os.path.realpath(cand)

def _print_binary_header_view(bin_path: str, brain: TetrahedronPyramidBrain, seal_sha: str, iq_rep: dict) -> None:
    fsize = os.path.getsize(bin_path)
    vn, sn = brain.expert_neg.measure_singing_bowl_vitality_pm()
    vp, sp = brain.expert_pos.measure_singing_bowl_vitality_pm()
    vm, sm = brain.expert_neu.measure_singing_bowl_vitality_pm()
    print("=" * 78)
    print(f" enshark v2.2.0-beta | SBW2 v4 / PRV1 HEADER | {os.path.basename(bin_path)}")
    print("=" * 78)
    print(f" Magic / Format    : PRV1 (SBW2 v4 Pure-Integer Q16 Tetrahedron Pyramid)")
    print(f" File Size         : {fsize:,} Bytes")
    print(f" Arch Fingerprint  : FP={ARCHITECTURE_FINGERPRINT_16}")
    print(f" Arch SHA-512      : {ARCHITECTURE_SHA512_FULL[:64]}")
    print(f"                     {ARCHITECTURE_SHA512_FULL[64:]}")
    print(f" Binary SHA-512    : {seal_sha[:64]}")
    print(f"                     {seal_sha[64:]}")
    print(f" SBW2-IQ (V1)      : {iq_rep['iq']} (Oracle={iq_rep['oracle_eff_pm']}pm | Save={iq_rep['real_save_pm']}pm | Gate={iq_rep['gate_acc_pm']}pm | Vital={iq_rep['vitality_pm']}pm)")
    print(f" Topology          : {SBW2_INPUT_SENSOR_COUNT} -> {SBW2_HIDDEN_NEURON_COUNT} ReLU -> {brain.num_actions} (3 Experts + APEX)")
    print(f" Trained Samples   : {brain.sample_count} | Timestamp: {brain.timestamp}")
    print(f" KI_APEX (Q10)     : NEG={brain.apex_weights_q10[0]} | POS={brain.apex_weights_q10[1]} | NEU={brain.apex_weights_q10[2]}")
    print(f" Singing-Bowl Q16  : Vital[NEG={vn}pm, POS={vp}pm, NEU={vm}pm] | SatMax[NEG={sn}pm, POS={sp}pm, NEU={sm}pm]")
    print("=" * 78)

def _run_promotion_gate_check(bin_path: str, brain: TetrahedronPyramidBrain, seal_sha: str, iq_rep: dict) -> bool:
    """Enforces Commission Promotion Gate: symmetry_ok, non-regression vs latest .snap, and dIQ >= +1."""
    models_dir = os.path.dirname(os.path.abspath(bin_path))
    prev_snap = _find_latest_snap_bin(models_dir, ARCHITECTURE_FINGERPRINT_16)
    prev_iq = 70
    non_reg_ok = True
    if prev_snap and os.path.isfile(prev_snap):
        _, prev_sha = load_sealed_pyramid_brain(prev_snap)
        prev_rep = _measure_sbw2_iq_for_file(prev_snap, prev_sha)
        prev_iq = int(prev_rep["iq"])
        non_reg_ok = all(n_sv >= o_sv for n_sv, o_sv in zip(iq_rep["gold_savings"], prev_rep["gold_savings"]))
    delta_iq = int(iq_rep["iq"]) - prev_iq
    passed = bool(iq_rep["symmetry_ok"]) and non_reg_ok and (delta_iq >= 1 or not prev_snap)
    print("=" * 78)
    print(f" enshark v2.2.0-beta | SBW2-IQ PROMOTION GATE | {os.path.basename(bin_path)}")
    print("=" * 78)
    print(f" Candidate SBW2-IQ : {iq_rep['iq']} (Previous Snap: {prev_iq if prev_snap else 'NONE'} | Delta: {delta_iq:+d})")
    print(f" {'Singing-Bowl Symmetry Check':<70} : {'PASS' if iq_rep['symmetry_ok'] else 'FAIL'}")
    print(f" {'8-Domain Gold Non-Regression Check':<70} : {'PASS' if non_reg_ok else 'FAIL'}")
    print(f" {'Promotion Verdict':<70} : {'APPROVED' if passed else 'REJECTED'}")
    print(" Release Anchor    : OFFICIAL_SBW2_BRAIN_SHA512: str = (")
    print(f'                         "{seal_sha[:64]}"')
    print(f'                         "{seal_sha[64:]}"')
    print("                     )")
    print("=" * 78)
    return passed

def _print_training_banner(paths: dict[str, str], done_cnt: int, total_cnt: int, batch_jobs: int, workers: int) -> None:
    target_str = f"{batch_jobs} Jobs" if batch_jobs > 0 else f"RETRAIN ONLY ({done_cnt} existing)"
    print("=" * 102)
    print(f" enshark 3D-Tetrahedron Pyramid AI Trainer | FP={paths['fingerprint']} | Win10 Background Priority")
    print("=" * 102)
    print(f" Corpus Progress   : {done_cnt:05d} / {total_cnt:05d} Jobs completed | Target: {target_str}")
    print(f" Worker Allocation : {workers} Active Workers (>= 50% Cores reserved for User) | Pause: Ctrl+C")
    print(f" Paired Artifacts  : shark_measurements_{paths['fingerprint']}.jsonl <-> shark_brain_{paths['fingerprint']}.bin")
    print("=" * 102, flush=True)

def main(argv: list[str] | None = None) -> int:
    _set_win10_background_priority()
    signal.signal(signal.SIGINT, _signal_pause_handler)
    parser = argparse.ArgumentParser(
        prog="shark_ai_train.py",
        description="enshark (.elp8) v2.2.0-beta — Autonomous 3D-Tetrahedron Pyramid AI Trainer & PRV1 Seal Builder",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=(
            "Examples:\n"
            "  python shark_ai_train.py -j 200 -e 120    # Measure 200 new jobs & train 120 Q16 epochs\n"
            "  python shark_ai_train.py -r -e 140        # Re-train 140 epochs from existing JSONL measurements\n"
            "  python shark_ai_train.py -v               # Verify active PRV1 brain & full SHA-512 counter-proof\n"
            "  python shark_ai_train.py -b               # Print binary PRV1 structure header & Q10/Q16 stats\n"
            "  python shark_ai_train.py -i               # Print compact summary of active PRV1 brain\n"
            "  python shark_ai_train.py -s               # Output 128-char SHA-512 hash of active PRV1 binary\n"
            "  python shark_ai_train.py -c               # Run SBW2-IQ promotion gate & print official SHA-512 anchor\n"
        ),
    )
    parser.add_argument("-j", "--batch-jobs", type=int, default=-1, metavar="N",
                        help="Stop after N new corpus jobs (default: all remaining pending jobs)")
    parser.add_argument("-e", "--epochs", type=int, default=int(PYRAMID_TRAINING_POLICY["epochs"]), metavar="N",
                        help="Number of Q16 integer training epochs across NEG/POS/NEU experts (default: %(default)s)")
    parser.add_argument("-w", "--workers", type=int, default=int(RESUME_JOB_POLICY["default_workers"]), metavar="N",
                        help="Parallel C99 worker threads (clamped to <= 50%% CPU cores, default: %(default)s)")
    parser.add_argument("-r", "--retrain-only", action="store_true",
                        help="Skip corpus measurement and re-train exclusively from existing JSONL measurements")
    parser.add_argument("-v", "--verify-bin", nargs="?", const="__AUTO__", default="", metavar="PATH",
                        help="Verify sealed PRV1 binary & full SHA-512 counter-proof (defaults to active brain)")
    parser.add_argument("-b", "--binary-header", nargs="?", const="__AUTO__", default="", metavar="PATH",
                        help="Print binary PRV1 structure header, topology, Q10 APEX & Q16 vitality stats")
    parser.add_argument("-i", "--info", nargs="?", const="__AUTO__", default="", metavar="PATH",
                        help="Print compact model & sample summary of active or specified PRV1 binary")
    parser.add_argument("-s", "--sha512", nargs="?", const="__AUTO__", default="", metavar="PATH",
                        help="Print only the 128-character SHA-512 digest of the active or specified PRV1 binary")
    parser.add_argument("-c", "--certificate", nargs="?", const="__AUTO__", default="", metavar="PATH",
                        help="Verify SBW2-IQ promotion gate & print official SHA-512 release anchor")
    parser.add_argument("--debug", action="store_true",
                        help="Write detailed training live-log and counter-proof report files")
    args = parser.parse_args(argv)

    paths = resolve_forge_paths()
    op_rows = verify_all_bijective_operators_self_test()

    inspect_opt = args.verify_bin or args.binary_header or args.info or args.sha512 or args.certificate
    if inspect_opt:
        target_bin = _resolve_target_bin(inspect_opt, paths)
        if not os.path.isfile(target_bin):
            print(f"[FAIL] PRV1 brain binary not found: {target_bin}", file=sys.stderr)
            return 1
        brain, seal_sha = load_sealed_pyramid_brain(target_bin)
        if args.sha512:
            print(seal_sha)
            return 0
        iq_rep = _measure_sbw2_iq_for_file(target_bin, seal_sha)
        if args.certificate:
            return 0 if _run_promotion_gate_check(target_bin, brain, seal_sha, iq_rep) else 2
        if args.binary_header or args.info:
            _print_binary_header_view(target_bin, brain, seal_sha, iq_rep)
            return 0
        if args.debug:
            _write_proof_reports(paths, brain, seal_sha, op_rows)
        print(f"[PASS] Verified {target_bin} | FP={paths['fingerprint']} | SBW2-IQ={iq_rep['iq']} | SHA-512={seal_sha[:24]}..")
        print(brain.proof_manifest)
        return 0

    if not os.path.isfile(paths["jobs_json"]):
        print(f"[FAIL] Missing corpus catalog: {paths['jobs_json']}", file=sys.stderr)
        return 2

    _think_stop = threading.Event()

    def _run_think_anim() -> None:
        step = 0
        while not _think_stop.wait(0.25):
            dots = "." * ((step % 3) + 1)
            print(f"\r [INIT] Thinking{dots:<3}", end="", flush=True)
            step += 1

    _think_thr = threading.Thread(target=_run_think_anim, daemon=True)
    _think_thr.start()
    try:
        with open(paths["jobs_json"], "r", encoding="utf-8") as jf:
            jobs_doc = json.load(jf)
        jobs = jobs_doc.get("jobs", jobs_doc) if isinstance(jobs_doc, dict) else jobs_doc
        done_jobs, records = _load_existing_measurements(paths["measurements_jsonl"])
    finally:
        _think_stop.set()
        _think_thr.join(timeout=0.5)
        print("\r" + (" " * 30) + "\r", end="", flush=True)

    workers = max(1, min(int(args.workers), os.cpu_count() or 1))
    pending = [j for j in jobs if str(j.get("job_id") or j.get("id") or "") not in done_jobs]
    target_limit = 0 if args.retrain_only else (len(pending) if int(args.batch_jobs) < 0 else int(args.batch_jobs))
    _print_training_banner(paths, len(done_jobs), len(jobs), target_limit, workers)

    skipped_slices = 0
    if not args.retrain_only and target_limit > 0:
        rng = random.Random(20261222)
        processed = 0
        flush_every = max(1, int(RESUME_JOB_POLICY.get("flush_interval_jobs", 25)))
        gate_every = max(flush_every, int(RESUME_JOB_POLICY.get("gate_check_interval_jobs", 250)))
        ram_write_buf: list[str] = []
        t_batch0 = time.perf_counter()

        active_chain_id = ""
        active_baton: tuple[int, int, int, int] = (0, 0, 500, 0)
        active_dict_buf = bytearray()
        sat_val_hist: list[int] = []
        sat_prev_w1: list[list[int]] | None = None
        sat_prev_w2: list[list[int]] | None = None
        sat_hyst_streak = 0
        log_target = paths["live_log"] if args.debug else os.devnull

        with open(paths["measurements_jsonl"], "a", encoding="utf-8") as mf, open(log_target, "a", encoding="utf-8") as lf:
            try:
                for job in pending:
                    if _STOP_REQUESTED or processed >= target_limit:
                        break
                    cid = str(job.get("chain_id") or "")
                    cpos = int(job.get("chain_pos", 0))
                    clen = int(job.get("chain_len", 1))
                    if not cid or cid != active_chain_id or cpos == 0:
                        active_chain_id = cid
                        active_baton = (0, 0, 500, 0)
                        active_dict_buf.clear()
                    sl = _read_job_slice(job)
                    if sl is None:
                        skipped_slices += 1
                        active_baton = (0, 0, 500, 0)
                        active_dict_buf.clear()
                        continue
                    jid, anon_id, cluster_hint, ext, data, is_multi = sl
                    if is_multi or ext == "mixed":
                        active_dict_buf.clear()
                    dict_snap = bytes(active_dict_buf) if (cpos > 0 and len(active_dict_buf) >= 4096) else None
                    print(
                        f"[RUN  {len(done_jobs) + 1:05d}/{len(jobs):05d}] +{processed + 1:05d}/{target_limit:05d} | {jid} | {ext or '.bin':<8} ({len(data):>7} B) -> Measuring 6 C99 Collectors...",
                        flush=True,
                    )
                    t_j0 = time.perf_counter()
                    rows, active_baton = measure_job_rollout_trajectory(
                        jid, anon_id, cluster_hint, ext, data, rng, workers, is_multi=is_multi,
                        incoming_baton=active_baton, dict_buf=dict_snap, chain_pos=cpos,
                    )
                    d0_act = int(rows[0].get("best_action", 0)) if rows else 0
                    if d0_act == 0 or is_multi or ext == "mixed":
                        active_dict_buf.clear()
                    elif len(data) >= 4096:
                        active_dict_buf.extend(data)
                        if len(active_dict_buf) > 134217728:
                            del active_dict_buf[: len(active_dict_buf) - 134217728]
                    dt_ms = int((time.perf_counter() - t_j0) * 1000)
                    cluster = str(rows[0]["cluster"]) if rows else "RAW_BYPASS -> C08_HIGH_ENTROPY_RAW"
                    for r in rows:
                        ram_write_buf.append(json.dumps(r, ensure_ascii=False) + "\n")
                    records.extend(rows)
                    done_jobs.add(jid)
                    processed += 1

                    if processed % flush_every == 0:
                        if ram_write_buf:
                            mf.writelines(ram_write_buf)
                            ram_write_buf.clear()
                            mf.flush()
                            os.fsync(mf.fileno())
                        lf.flush()
                        min_sat_s = int(PYRAMID_TRAINING_POLICY.get("min_saturation_samples", 3500))
                        if (processed % gate_every == 0) and len(records) >= max(500, min_sat_s - 800):
                            chk_brain, chk_m = train_pyramid_from_records(
                                records, op_rows=op_rows, epochs=args.epochs, workers=workers, skipped_slices=skipped_slices, quiet=True
                            )
                            dw1_pm, dw2_pm = _compute_expert_l1_drift_pm(sat_prev_w1, sat_prev_w2, chk_brain.expert_neu)
                            sat_prev_w1 = [r[:] for r in chk_brain.expert_neu.w1]
                            sat_prev_w2 = [r[:] for r in chk_brain.expert_neu.w2]
                            sat_val_hist.append(int(chk_m["val_hit_pm"]))
                            win_n = int(PYRAMID_TRAINING_POLICY.get("saturation_plateau_checkpoints", 6))
                            if len(sat_val_hist) > win_n:
                                del sat_val_hist[:-win_n]
                            val_span = (max(sat_val_hist) - min(sat_val_hist)) if len(sat_val_hist) >= win_n else 999
                            sat_ok = (
                                int(chk_m["samples"]) >= min_sat_s
                                and int(chk_m["domain_quorum"]) >= int(PYRAMID_TRAINING_POLICY.get("saturation_domain_quorum", 6))
                                and bool(chk_m["gold8_ok"])
                                and dw1_pm <= int(PYRAMID_TRAINING_POLICY.get("saturation_delta_w1_max_pm", 12))
                                and dw2_pm <= int(PYRAMID_TRAINING_POLICY.get("saturation_delta_w2_max_pm", 15))
                                and val_span <= int(PYRAMID_TRAINING_POLICY.get("saturation_val_span_max_pm", 3))
                            )
                            sat_hyst_streak = (sat_hyst_streak + 1) if sat_ok else 0
                            req_hyst = int(PYRAMID_TRAINING_POLICY.get("saturation_hysteresis_checks", 3))
                            print(
                                f"[GATE @ {len(done_jobs):05d}] ValHit={chk_m['val_hit_pm']}pm (Span{win_n}={val_span}pm) | dW1={dw1_pm}pm dW2={dw2_pm}pm | Quorum={chk_m['domain_quorum']}/8 | Gold8={'PASS' if chk_m['gold8_ok'] else 'FAIL'} | Hyst={sat_hyst_streak}/{req_hyst}",
                                flush=True,
                            )

                            if sat_hyst_streak >= req_hyst:
                                print(f"[SATURATION] CORPUS SATURATION REACHED @ {len(done_jobs)} jobs -> Stopping early & sealing PRV1 brain!", flush=True)
                                break

                    r0 = rows[0] if rows else {}

                    s36 = r0.get("sensors_36") or [0, 0, 0]
                    la_str = "PASS" if r0.get("lookahead_confirmed") else "SKIP"
                    baton_in_e = int((r0.get("baton_in") or [0, 0, 500, 0])[2])
                    peak_sv = max((int(x.get("best_save_pm", 0)) for x in rows), default=0)
                    stop_txt = str(r0.get("stop_reason") or "Done")
                    elapsed_b = time.perf_counter() - t_batch0
                    eta_s = int((elapsed_b / max(1, processed)) * max(0, target_limit - processed))
                    head_line = (
                        f"[JOB {len(done_jobs):05d}/{len(jobs):05d}] +{processed:05d}/{target_limit:05d} | {jid} (Ch {cpos + 1}/{clen} | BatonE={baton_in_e:>4}) | {cluster:<36} | "
                        f"{ext:<8} ({len(data):>7} B) | H0={s36[1]:3d} H1={s36[2]:3d} | D={len(rows):<2} | BestSave={peak_sv:3d}pm | LA={la_str} | {dt_ms:>5}ms | ETA {eta_s // 60:02d}:{eta_s % 60:02d}"
                    )
                    print(head_line, flush=True)
                    lf.write(head_line + "\n")
                    for step_idx, r_step in enumerate(rows, start=1):
                        step_lbl = _format_action_label(int(r_step.get("best_action", 0)), r_step.get("best_combo"))
                        step_sv = int(r_step.get("best_save_pm", 0))
                        step_line = f"    ├─ Step {step_idx:02d}/{len(rows):02d} : {step_lbl:<40} | Save={step_sv:3d}pm"
                        print(step_line, flush=True)
                        lf.write(step_line + "\n")
                    stop_line = f"    └─ Stop-Reason: {stop_txt}"
                    print(stop_line, flush=True)
                    lf.write(stop_line + "\n")
                    if processed % 50 == 0:
                        d0_all = [x for x in records if int(x.get("depth", 0)) == 0]
                        used_ops_set = {int(o) for x in records for o in (x.get("best_combo") or ()) if 0 < int(o) < OPERATOR_COUNT}
                        max_d_seen = max((int(x.get("chain_depth") or 1) for x in d0_all), default=1)
                        avg_sv_all = sum(int(x.get("best_save_pm", 0)) for x in d0_all) // max(1, len(d0_all))
                        missing_ops = [OPERATOR_SHORT_LABELS[o] for o in range(1, OPERATOR_COUNT) if o not in used_ops_set]
                        stat_box = (
                            "------------------------------------------------------------------------------------------------------\n"
                            f"[RESEARCH SNAPSHOT @ {len(done_jobs):05d} Jobs] AvgSave={avg_sv_all:3d}pm | MaxDepth=D{max_d_seen} | LeversUsed={len(used_ops_set)}/22\n"
                            f"Unused ({len(missing_ops):02d}): {' | '.join(missing_ops) if missing_ops else 'NONE (ALL 22 DISCOVERED)'}\n"
                            "------------------------------------------------------------------------------------------------------"
                        )
                        print(stat_box, flush=True)
                        lf.write(stat_box + "\n")
            finally:
                if ram_write_buf:
                    mf.writelines(ram_write_buf)
                    ram_write_buf.clear()
                    mf.flush()
                    os.fsync(mf.fileno())
                lf.flush()

    if records and (not _STOP_REQUESTED or RESUME_JOB_POLICY["retrain_on_pause"]):
        brain, _ = train_pyramid_from_records(records, op_rows=op_rows, epochs=args.epochs, workers=workers, skipped_slices=skipped_slices)
        seal_sha = save_sealed_pyramid_brain(paths["brain_bin"], brain)

        if args.debug:
            _write_proof_reports(paths, brain, seal_sha, op_rows)
        print(brain.proof_manifest)
        print(f"[SEALED] {os.path.basename(paths['brain_bin'])} | SHA-512={seal_sha[:24]}.. | Samples={brain.sample_count}")

    return 0

if __name__ == "__main__":
    raise SystemExit(main())




