# ==============================================================================
# FILE:         forge/shark_job_builder.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     EULNO
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       Blind Zero-I/O Multi-Length Baton-Chain Corpus Builder
# VERSION:      v2.1.0-beta
# DATE:         2026-12-22 02:38
#
# DESCRIPTION:  Walks storage roots (strictly skipping D:\Tools, $Recycle.Bin on
#               every drive, and numeric extensions .000-.999) with 0-byte file
#               read I/O, extracts contiguous variable-length (4 KiB..512 KiB)
#               baton chains (C0 -> C1 -> C2 -> C3) plus cross-file MIXED
#               transition chains, shuffles chains with OS hardware entropy
#               (random.SystemRandom), and atomically writes forge/shark_jobs.json.
# ==============================================================================

from __future__ import annotations

import argparse
import ctypes
import hashlib
import json
import os
import random
import sys
import time

_ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if _ROOT_DIR not in sys.path:
    sys.path.insert(0, _ROOT_DIR)

from forge.shark_ai_config import (
    ARCHITECTURE_FINGERPRINT_16,
    CORPUS_BUILDER_POLICY,
    resolve_forge_paths,
)

def _set_win10_background_priority() -> None:
    if sys.platform == "win32":
        try:
            ctypes.windll.kernel32.SetPriorityClass(ctypes.windll.kernel32.GetCurrentProcess(), 0x00004000)
        except Exception:
            pass

def _normalize_win_path(p: str) -> str:
    return os.path.normcase(os.path.abspath(p)).rstrip("\\/")

def _is_excluded_path(path: str, excl_dirs_norm: tuple[str, ...], excl_names_lower: set[str]) -> bool:
    norm_p = _normalize_win_path(path)
    for ex in excl_dirs_norm:
        if norm_p == ex or norm_p.startswith(ex + os.sep):
            return True
    parts = norm_p.split(os.sep)
    return any(part.lower() in excl_names_lower for part in parts if part)

def collect_blind_baton_chains(
    roots: tuple[str, ...],
    excl_dirs: tuple[str, ...],
    excl_dir_names: tuple[str, ...],
    excl_file_names: tuple[str, ...],
    min_slice: int,
    max_slice: int,
    sys_rng: random.SystemRandom,
) -> list[list[dict]]:
    """Walks roots with 0-byte read I/O and builds contiguous multi-length baton chains."""
    excl_dirs_norm = tuple(_normalize_win_path(d) for d in excl_dirs)
    excl_dnames = {n.lower() for n in excl_dir_names}
    excl_fnames = {n.lower() for n in excl_file_names}
    chains: list[list[dict]] = []
    scanned_files = 0
    len_ladder = (4096, 8192, 16384, 32768, 65536, 131072, 262144, max_slice, 1048576, 2097152)


    for root in roots:
        if not os.path.exists(root):
            continue
        for cur_dir, subdirs, files in os.walk(root, topdown=True, followlinks=False):
            if _is_excluded_path(cur_dir, excl_dirs_norm, excl_dnames):
                subdirs[:] = []
                continue
            subdirs[:] = [
                d for d in subdirs
                if not _is_excluded_path(os.path.join(cur_dir, d), excl_dirs_norm, excl_dnames)
            ]
            for fname in files:
                if fname.lower() in excl_fnames:
                    continue
                fpath = os.path.join(cur_dir, fname)
                if _is_excluded_path(fpath, excl_dirs_norm, excl_fnames):
                    continue
                try:
                    fsize = os.path.getsize(fpath)
                except OSError:
                    continue
                if fsize < min_slice:
                    continue
                raw_ext = os.path.splitext(fname)[1].lower()
                if len(raw_ext) >= 2 and raw_ext[1:].isdigit():
                    continue
                scanned_files += 1
                ext = raw_ext or ".bin"
                n_chains = 2 if fsize >= max_slice * 4 else 1
                for _ in range(n_chains):
                    cur_off = 0 if (fsize <= max_slice * 2) else sys_rng.randint(0, max(0, fsize - min_slice * 2))
                    chain_items: list[dict] = []
                    for _step in range(4):
                        rem = fsize - cur_off
                        step_min = 65536 if _step > 0 else min_slice
                        if rem < step_min:
                            break
                        valid_lens = [L for L in len_ladder if step_min <= L <= rem]
                        slen = sys_rng.choice(valid_lens) if valid_lens else rem
                        anon_id = hashlib.sha256(f"{fpath}:{cur_off}:{slen}".encode("utf-8")).hexdigest()[:20]
                        chain_items.append({
                            "anon_id": anon_id,
                            "ext": ext,
                            "slice": [fpath, int(cur_off), int(slen)],
                        })
                        cur_off += slen
                    if chain_items:
                        chains.append(chain_items)
                if scanned_files % 10000 == 0:
                    print(f"[SCAN] Files={scanned_files:>7} | BatonChains={len(chains):>7}", flush=True)
    return chains

def build_baton_job_catalog(
    chains: list[list[dict]], target_total: int, mixed_ratio_pm: int, sys_rng: random.SystemRandom
) -> list[dict]:
    """Shuffles contiguous baton chains + cross-file MIXED transition chains with OS randomness."""
    if not chains:
        return []
    sys_rng.shuffle(chains)
    mixed_target_jobs = (target_total * mixed_ratio_pm) // 1000
    natural_target_jobs = max(1, target_total - mixed_target_jobs)

    all_units: list[list[dict]] = []
    nat_count = 0
    for ch in chains:
        if nat_count >= natural_target_jobs:
            break
        all_units.append(ch)
        nat_count += len(ch)

    if len(chains) >= 4:
        mix_count = 0
        while mix_count < mixed_target_jobs:
            c_a, c_b = sys_rng.sample(chains, 2)
            p_a = c_a[0]
            p_b = c_b[0]
            bridged_slices = [
                [p_a["slice"][0], p_a["slice"][1], min(p_a["slice"][2], 65536)],
                [p_b["slice"][0], p_b["slice"][1], min(p_b["slice"][2], 65536)],
            ]
            mix_anon = hashlib.sha256(f"{p_a['anon_id']}|{p_b['anon_id']}".encode("utf-8")).hexdigest()[:20]
            seq_unit = [
                {"anon_id": p_a["anon_id"], "ext": p_a["ext"], "slices": [p_a["slice"]]},
                {"anon_id": mix_anon, "ext": "mixed", "slices": bridged_slices},
                {"anon_id": p_b["anon_id"], "ext": p_b["ext"], "slices": [p_b["slice"]]},
            ]
            all_units.append(seq_unit)
            mix_count += len(seq_unit)

    sys_rng.shuffle(all_units)
    jobs: list[dict] = []
    for c_idx, unit in enumerate(all_units, start=1):
        cid = f"C{c_idx:05d}"
        clen = len(unit)
        for pos, item in enumerate(unit):
            if len(jobs) >= target_total:
                break
            sl_list = item["slices"] if "slices" in item else [item["slice"]]
            jobs.append({
                "job_id": f"J{len(jobs) + 1:05d}",
                "chain_id": cid,
                "chain_pos": pos,
                "chain_len": clen,
                "steps": [{"anon_id": item["anon_id"], "ext": item["ext"], "slices": sl_list}],
            })
        if len(jobs) >= target_total:
            break
    return jobs

def main(argv: list[str] | None = None) -> int:
    _set_win10_background_priority()
    parser = argparse.ArgumentParser(description="enshark Blind Zero-I/O Multi-Length Baton-Chain Builder")
    parser.add_argument("--roots", nargs="*", default=list(CORPUS_BUILDER_POLICY["scan_roots"]))
    parser.add_argument("--target-jobs", type=int, default=int(CORPUS_BUILDER_POLICY["target_total_jobs"]))
    args = parser.parse_args(argv)

    paths = resolve_forge_paths()
    excl_dirs = tuple(CORPUS_BUILDER_POLICY["excluded_directories"]) + (_ROOT_DIR,)
    print("=" * 98)
    print(f" enshark Blind Zero-I/O Multi-Length Baton-Chain Builder | FP={ARCHITECTURE_FINGERPRINT_16}")
    print(f" Scan Roots  : {tuple(args.roots)}")
    print(f" Excluded    : {excl_dirs} + all {tuple(CORPUS_BUILDER_POLICY['excluded_dir_names'])} + numeric .000-.999")
    print("=" * 98, flush=True)

    sys_rng = random.SystemRandom()
    chains = collect_blind_baton_chains(
        roots=tuple(args.roots),
        excl_dirs=excl_dirs,
        excl_dir_names=tuple(CORPUS_BUILDER_POLICY["excluded_dir_names"]),
        excl_file_names=tuple(CORPUS_BUILDER_POLICY["excluded_file_names"]),
        min_slice=int(CORPUS_BUILDER_POLICY["min_slice_bytes"]),
        max_slice=int(CORPUS_BUILDER_POLICY["max_slice_bytes"]),
        sys_rng=sys_rng,
    )
    jobs = build_baton_job_catalog(
        chains,
        target_total=int(args.target_jobs),
        mixed_ratio_pm=int(CORPUS_BUILDER_POLICY["mixed_ratio_permille"]),
        sys_rng=sys_rng,
    )
    payload = {
        "schema": "enshark_jobs_v4_baton_chains",
        "arch_fp": ARCHITECTURE_FINGERPRINT_16,
        "created_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "excluded_directories": list(excl_dirs),
        "excluded_dir_names": list(CORPUS_BUILDER_POLICY["excluded_dir_names"]),
        "total_jobs": len(jobs),
        "jobs": jobs,
    }
    tmp_path = paths["jobs_json"] + ".tmp"
    with open(tmp_path, "w", encoding="utf-8") as f:
        json.dump(payload, f, ensure_ascii=False, indent=2)
        f.flush()
        os.fsync(f.fileno())
    os.replace(tmp_path, paths["jobs_json"])
    n_chains_used = len({j["chain_id"] for j in jobs})
    print(f"[SAVED] {paths['jobs_json']} | Total={len(jobs)} jobs across {n_chains_used} variable-length baton chains")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())

