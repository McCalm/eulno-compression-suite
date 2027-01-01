# ==============================================================================
# FILE:         commands/shark_telemetry.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     ENSHARK
# PROJECT:      enshark (.esk) — Deterministic Integer & Neural Compression Engine
# MODULE:       CLI Telemetry, Header/Summary Renderer & Win32 SHM TUI Bridge
# VERSION:      v2.2.0-beta
# DATE:         2026-12-31
#
# DESCRIPTION:  Isolated CLI presentation and progress/ETA telemetry layer.
#               Strict 78-column layout with Timestamp on top, models/ governance
#               status, smoothed EWMA/in-flight ETA engine, live AI decision tag,
#               and Win32 SHM console buffer bridge for enshark_cli.exe.
# ==============================================================================


import os
import sys
import time
import struct
import ctypes
import threading
from operator import itemgetter

import shark_ai_brain as smr
from shark_ai_brain import get_autonomous_pyramid_brain
from shark_config import (
    TELEMETRY_POLICY,
    SYMMETRIC_CORE_CLASS_NAMES,
    SharkUserError,
    resolve_and_verify_brain_model,
)

class _Win32ShmBridge:
    """Zero-overhead ctypes view into Local\\EnsharkCliTui_<PID> when launched by enshark_cli.exe."""

    def __init__(self) -> None:
        self.active = False
        self._hmap = None
        self._ptr = None
        self._seq = 0
        shm_name = os.environ.get("ENSHARK_CLI_SHM", "").strip()
        if not shm_name or sys.platform != "win32":
            return
        try:
            k32 = ctypes.windll.kernel32
            k32.OpenFileMappingA.argtypes = [ctypes.c_uint32, ctypes.c_int, ctypes.c_char_p]
            k32.OpenFileMappingA.restype = ctypes.c_void_p
            k32.MapViewOfFile.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_size_t]
            k32.MapViewOfFile.restype = ctypes.c_void_p
            hmap = k32.OpenFileMappingA(0x0002, 0, shm_name.encode("ascii"))
            if not hmap:
                return
            ptr = k32.MapViewOfFile(hmap, 0x0002, 0, 0, 392)
            if not ptr:
                k32.CloseHandle(hmap)
                return
            self._hmap = hmap
            self._ptr = ptr
            self.active = True
        except Exception:
            self.active = False

    def publish(self, pool_row: str, file_row: str, time_row: str, stat_row: str, state: int = 1) -> None:
        if not self.active or not self._ptr:
            return
        try:
            self._seq += 1
            bp = pool_row.encode("cp850", errors="replace")[:78].ljust(96, b"\x00")
            bm = file_row.encode("cp850", errors="replace")[:78].ljust(96, b"\x00")
            bt = time_row.encode("cp850", errors="replace")[:78].ljust(96, b"\x00")
            bs = stat_row.encode("cp850", errors="replace")[:78].ljust(96, b"\x00")
            payload = struct.pack("<II", state, self._seq) + bp + bm + bt + bs
            ctypes.memmove(self._ptr, payload, 392)
        except Exception:
            pass

    def close(self) -> None:
        if not self.active:
            return
        try:
            k32 = ctypes.windll.kernel32
            if self._ptr:
                k32.UnmapViewOfFile(ctypes.c_void_p(self._ptr))
            if self._hmap:
                k32.CloseHandle(ctypes.c_void_p(self._hmap))
        except Exception:
            pass
        self._ptr = None
        self._hmap = None
        self.active = False

def enable_windows_ansi() -> bool:
    if sys.platform != "win32":
        return True
    try:
        k32 = ctypes.windll.kernel32
        handle = k32.GetStdHandle(-11)
        mode = ctypes.c_ulong(0)
        if k32.GetConsoleMode(handle, ctypes.byref(mode)):
            k32.SetConsoleMode(handle, mode.value | 0x0004)
            return True
    except Exception:
        pass
    return False

def compact_path(path_str: str, max_len: int = 56) -> str:
    """Standard path & filename display formatter used across the entire program
    (including Source, Output, and Current File). Preserves the full filename
    whenever possible and abbreviates only the parent directory with '...'."""
    clean = path_str.replace("\r", " ").replace("\n", " ").strip()
    if len(clean) <= max_len:
        return clean
    if max_len < 10:
        return clean[:max_len]

    last_slash = max(clean.rfind("/"), clean.rfind("\\"))
    if last_slash >= 0:
        sep = clean[last_slash]
        dir_part = clean[:last_slash]
        file_part = clean[last_slash + 1 :]
        if file_part and (len(file_part) + 4) <= max_len:
            rem_dir = max_len - len(file_part) - 4
            if rem_dir >= 3 and len(dir_part) >= rem_dir:
                return f"{dir_part[:rem_dir]}...{sep}{file_part}"
            return f"...{sep}{file_part}"

    keep_l = (max_len - 3) // 2
    keep_r = max_len - 3 - keep_l
    return f"{clean[:keep_l]}...{clean[-keep_r:]}"

_CORE_TYPE_TAGS = {
    "CORE_00_RAW_ENTROPY": "RawBypass",
    "CORE_01_TEXT": "Text-rANS",
    "CORE_02_BINARY": "Bin-PyrLZ",
    "CORE_03_TENSOR": "Tensor-3D",
    "CORE_04_STRUCT": "Helix-Str",
    "CORE_05_MIXDATA": "Mix-32K",
    "B2_SHARK_HOLO_PYRRHA": "HoloDedup",
}

def _compact_mem_pool(raw_line: str) -> str:
    if not raw_line:
        return ""
    txt = " ".join(str(raw_line).split()).replace(" / ", "/")
    txt = txt.replace("OS-Reserve: 15% (", "OS: ").replace("OS-Reserve: (", "OS: ")
    if txt.endswith(")"):
        txt = txt[:-1]
    return txt[:55]

def format_winning_cores(modes_dict: dict, protocol: bool = False) -> str:
    if not modes_dict:
        return "None (0 Bytes)"
    sorted_m = sorted(modes_dict.items(), key=itemgetter(1), reverse=True)
    if not protocol:
        c_name, cnt = sorted_m[0]
        base_c = c_name.split(" ", 1)[0]
        extra = c_name[len(base_c):].strip()
        if extra == "(RAW_BYPASS)":
            extra = ""
        tag = _CORE_TYPE_TAGS.get(base_c, "Engine")
        tag_box = f"[{tag:<9}]"
        cnt_str = f"x{cnt}" + (f" {extra}" if extra else "")
        n_more = len(sorted_m) - 1
        more_str = f" (+{n_more} more)" if n_more > 0 else ""
        return f"{tag_box} {base_c} {cnt_str}{more_str}"[:56]

    lines = []
    for idx, (c_name, cnt) in enumerate(sorted_m):
        base_c = c_name.split(" ", 1)[0]
        extra = c_name[len(base_c):].strip()
        tag = _CORE_TYPE_TAGS.get(base_c, "Engine")
        tag_box = f"[{tag:<9}]"
        cnt_str = f"x{cnt}" + (f" {extra}" if extra else "")
        entry = f"{tag_box} {base_c:<22} {cnt_str}"
        lines.append(entry if idx == 0 else f"{'':20}{entry}")
    return "\n".join(lines)

format_winning_gears = format_winning_cores

def _verify_and_format_ai_brain(require_brain: bool = True, allow_custom: bool = False) -> str:
    brain = get_autonomous_pyramid_brain(allow_custom=allow_custom)
    if brain is None:
        if not require_brain:
            return "Decoder Mode (Self-Contained SP20 Stream)"
        raise SharkUserError(
            f"Required Pyramid AI model 'models/shark_brain_{smr.ARCHITECTURE_FINGERPRINT_16}.bin' is missing or unauthorized.\n"
            "        Use '-u' (--use-binary) to explicitly authorize user-trained weights."
        )
    verified = resolve_and_verify_brain_model(smr.ARCHITECTURE_FINGERPRINT_16, allow_unverified=True)
    if verified is None:
        return f"SBW2 v4 | FP={smr.ARCHITECTURE_FINGERPRINT_16} | {brain.sample_count:,} Samples"
    _, sha_hex, is_official = verified
    if is_official:
        return f"SBW2 v4 [OFFICIAL] | {sha_hex[:8]}.. | {brain.sample_count:,} Samples"
    return f"SBW2 v4 [CUSTOM -u] | {sha_hex[:8]}.. | {brain.sample_count:,} Samples"


def print_header_block(
    version_str: str,
    task_name: str,
    src_path: str,
    dst_path: str,
    mode_str: str,
    sc: int,
    workers: int,
    vault_str: str,
    tel: dict,
) -> None:

    brain_status = _verify_and_format_ai_brain(
        require_brain=not task_name.lower().startswith("extract"),
        allow_custom=bool(tel.get("use_binary", False)),
    )
    
    init_pool = _compact_mem_pool(tel.get("mem_pool_line", tel["ram_line"]))
    now_str = time.strftime("%a %Y-%m-%d %H:%M:%S")
    cache_clean = str(tel["cache_line"]).replace("L1d:", "L1:")
    is_extract_task = task_name.lower().startswith("extract")
    tui_active = bool(os.environ.get("ENSHARK_CLI_SHM", "").strip())
    if tui_active:
        row_title = "Current File"
        default_lbl = "Extracting archive..." if is_extract_task else ("Scanning & Bundling files..." if "directory" in task_name.lower() else os.path.basename(src_path))
    else:
        row_title = "Current Plan"
        default_lbl = (
            "Extracting, Verifying & Restoring file(s)..."
            if is_extract_task
            else "Scanning, Bundling & Compressing file(s)..."
        )
    init_file = compact_path(str(tel.get("current_file", default_lbl)), 56)
    print("=" * 78)
    print(f" enshark {version_str} (.esk)  | License: GNU AGPLv3 / Commercial Enterprise")
    print("=" * 78)
    print(f" Timestamp         : {now_str}")
    print(f" Task              : {task_name}")
    print(f" Engine/Cores      : {mode_str.upper()} ({sc}x) | {workers}/{tel['phys_cores']} Phys ({tel['logical_threads']} Thr)")
    print(f" CPU Cache         : {cache_clean[:56]}")
    print(f" AI-Binary         : {brain_status[:56]}")
    print(f" Memory Pool       : {init_pool[:56]}")
    print(f" Source            : {compact_path(os.path.abspath(src_path), 56)}")
    print(f" Output            : {compact_path(os.path.abspath(dst_path), 56)}")
    print(f" {row_title:<17} : {init_file:<56}")
    print("=" * 78)

    if smr.NATIVE_MATH_LIBRARY is None:
        raise SharkUserError("Required native C99 backend missing in dll\\ directory: shark_math.dll")

def print_summary_telemetry(
    display_orig_len: int,
    comp_sz: int,
    elapsed: float,
    display_modes: dict,
    stats: dict,
    debug: bool = False,
    base_dir: str = "",
) -> None:
    """Renders the 78-char bounded completion block, AI Brain Cortex, and debug telemetry."""
    ratio = (comp_sz * 100.0 / display_orig_len) if display_orig_len > 0 else 100.0
    is_ext = "hdr_bytes" in stats
    st_lbl = " Status            : Archive extracted & verified" if is_ext else " Status            : Archive created successfully"
    st_row = f"{st_lbl:<49} : PASS"
    print(f"\r{st_row:<78}")
    print(f" Original size     : {display_orig_len:,} Bytes")
    print(f" ESK size          : {comp_sz:,} Bytes ({ratio:.2f}% | Saved: {100.0 - ratio:+.2f}%)")
    print(f" Total time        : {elapsed:.2f} s ({(display_orig_len / 1048576.0) / max(0.001, elapsed):.2f} MB/s)")
    show_proto = bool(stats.get("protocol", False))
    cores_lbl = "Winning Cores" if show_proto else "Champion Core"
    cores_fmt = format_winning_cores(display_modes, protocol=show_proto).replace("\n", "\n ")
    print(f" {cores_lbl:<17} : {cores_fmt}")
    if stats.get("brain"):
        br = stats["brain"]
        b_txt = f"S={br['steer_pct']:.1f}% | L={br['learn_pct']:.1f}% | R={br['forget_pct']:.1f}% | {br.get('steered', 0)}/{br.get('total', 0)} | Anchor: {br.get('reset', 0)}"
        print(f" AI Brain Cortex   : {b_txt[:56]}")
    print(f" Wheel-8 Anchor    : S0 = Sector {stats['s0']} | Chunks: {stats['num_chunks']} | SHA-512 Verified")
    if debug and "ledger" in stats:
        lg = stats["ledger"]
        l_txt = f"Runs={lg.get('ran_total', 0)} | Blocked={lg.get('blocked', 0)} | Zero-Gain={lg.get('wasted', 0)}"
        print(f" [DEBUG-LEDGER]    : {l_txt[:56]}")
        ctrl = stats.get("controlling") or {}
        if ctrl:
            print(f" [DEBUG-CONTROL]   : {str(ctrl.get('summary_line', ''))[:56]}")
            if ctrl.get("log_path"):
                print(f" [DEBUG-CONTROL]   : Audit -> {compact_path(ctrl['log_path'], 47)}")
        if base_dir:
            rt_log = os.path.join(base_dir, "shark_runtime.log")
            mem_log = os.path.join(base_dir, "shark_memory.log")
            if os.path.isfile(rt_log) or os.path.isfile(mem_log):
                print(f" [DEBUG-TRACE]     : {compact_path(rt_log, 26)} | {compact_path(mem_log, 27)}")

def print_5point_verification(
    hdr_bytes: int,
    encrypted: bool,
    has_hmac: bool,
    mode_label: str,
    modes_dict: dict,
    orig_len: int,
    is_dir: bool,
    fcnt: int = 0,
) -> None:
    crypto_desc = ("XChaCha20-Poly1305" if encrypted else "Unencrypted RFC") + (" + HMAC-SHA512" if has_hmac else "")
    crypto_stat = f"PASS ({crypto_desc})" if (encrypted or has_hmac) else "PASS (RFC Standard Plain)"
    edge_desc = f"{orig_len:,} B | 0B"
    l1 = f" [1/5] RFC {hdr_bytes}B Container & Big-Endian Framing"
    l2 = " [2/5] Vault & Cryptographic Integrity"
    l3 = f" [3/5] {mode_label}"
    l4 = " [4/5] Boundary & Size Invariant"
    l5 = f" [5/5] Directory ENSH v1 Archive ({fcnt} entries)" if is_dir else " [5/5] Single-File Atomic Stream + SHA-512"

    n_pipes = len(modes_dict)
    p_info = f" ({n_pipes} active pipeline{'s' if n_pipes != 1 else ''})" if n_pipes > 0 else ""
    print("=" * 78)
    print(f"{l1:<49} : PASS")
    print(f"{l2:<49} : {crypto_stat}")
    print(f"{l3:<49} : PASS{p_info}")
    print(f"{l4:<49} : PASS ({edge_desc})")
    print(f"{l5:<49} : PASS")

def estimate_extract_profile(archive_path: str, workers: int) -> tuple[int, float]:
    """Reads orig_len and core distribution via <0.5ms header seek for accurate initial ETA."""
    fallback_sz = max(1, os.path.getsize(archive_path) * 3)
    fallback_mbps = max(4.0, workers * 4.0)
    try:
        with open(archive_path, "rb") as f:
            hdr = f.read(88)
            if len(hdr) < 88 or hdr[:4] not in (b"ESK!", b"ELP8"):
                return fallback_sz, fallback_mbps
            _, _, flags, ext_len, orig_len, _ = struct.unpack(">4sBBHQQ", hdr[:24])
            if orig_len == 0 or (flags & 0x30):
                return max(1, orig_len or fallback_sz), fallback_mbps
            if flags & 0x08:
                f.seek(64, os.SEEK_CUR)
            if ext_len > 0:
                f.seek(ext_len, os.SEEK_CUR)
            num_chunks = 1
            if flags & 0x04:
                cnt_b = f.read(4)
                if len(cnt_b) != 4:
                    return orig_len, fallback_mbps
                (num_chunks,) = struct.unpack(">I", cnt_b)
            est_sec_single_core = 0.0
            rates = TELEMETRY_POLICY.get("core_mbps_per_core", {})
            for _ in range(min(num_chunks, 4096)):
                fh = f.read(9)
                if len(fh) != 9:
                    break
                c_id, c_orig, c_comp = struct.unpack(">BII", fh)
                c_name = SYMMETRIC_CORE_CLASS_NAMES.get(c_id, "CORE_02_BINARY")
                mbps = rates.get(c_name, 16.0)
                est_sec_single_core += (c_orig / 1048576.0) / max(0.1, mbps)
                f.seek(c_comp, os.SEEK_CUR)
            eff_w = max(1, min(workers, num_chunks))
            est_wall_sec = max(0.5, est_sec_single_core / eff_w)
            real_mbps = (orig_len / 1048576.0) / est_wall_sec
            return orig_len, max(0.25, real_mbps)
    except Exception:
        return fallback_sz, fallback_mbps

class LiveProgressTicker:
    """0.5s CLI telemetry ticker streaming 4-row frames to Win32 SHM or ANSI console."""

    def __init__(
        self,
        tag: str,
        total_bytes: int,
        est_mb_per_sec: float = 4.0,
        workers: int = 1,
        live_core_val=None,
        initial_file: str = "",
    ) -> None:
        self.tag = tag
        self.start_t = time.perf_counter()
        self.last_progress_t = self.start_t
        self.lock = threading.Lock()
        self.stop_evt = threading.Event()
        self.c_idx = 0
        self.c_tot = 0
        self.done_b = 0
        self.tot_b = max(1, total_bytes)
        self.workers = max(1, int(workers))
        self.prior_bps = max(262144.0, est_mb_per_sec * 1048576.0)
        self.ema_bps = self.prior_bps
        self.core_label = "Pyramid Screening"
        self.cur_file = initial_file
        self._max_file_num = 0
        self.shm = _Win32ShmBridge()
        self.ansi_ok = enable_windows_ansi()
        self.live_core_val = live_core_val
        self.plan_weights: list[float] = []
        self.plan_prefix_w: list[float] = [0.0]
        self.plan_total_weight: float = 0.0
        self.comp_start_t: float | None = None
        self.max_pct = 0.0
        self.last_eta: float | None = None
        self.last_render_t = self.start_t
        self.printed_any = False
        self.finished = False
        self.thread = threading.Thread(target=self._run, daemon=True)

    def start(self) -> None:
        self.thread.start()

    def set_plan_weights(self, weights_us: list[float] | list[int]) -> None:
        with self.lock:
            clean = [max(1.0, float(w)) for w in (weights_us or [])]
            self.plan_weights = clean
            pref = [0.0]
            acc = 0.0
            for w in clean:
                acc += w
                pref.append(acc)
            self.plan_prefix_w = pref
            self.plan_total_weight = acc

    def update(self, c_idx: int, c_tot: int, done_b: int, tot_b: int, core_lbl: str, cur_file: str = "") -> None:
        with self.lock:
            now = time.perf_counter()
            if tot_b > 0:
                self.tot_b = tot_b
            if done_b > self.done_b:
                dt_step = max(0.05, now - self.last_progress_t)
                inst_bps = (done_b - self.done_b) / dt_step
                clamped = max(self.ema_bps * 0.35, min(self.ema_bps * 2.80, inst_bps))
                self.ema_bps = (0.65 * self.ema_bps) + (0.35 * clamped)
                self.done_b = done_b
                self.last_progress_t = now
            self.c_idx = c_idx
            self.c_tot = c_tot
            if self.core_label == "Prepare Files" and core_lbl != "Prepare Files":
                self._max_file_num = 0
            self.core_label = core_lbl
            if core_lbl == "Prepare Files" or "Bundling" in cur_file:
                self._max_file_num = 0
            if cur_file:
                allow_upd = True
                if cur_file.startswith("(") and "/" in cur_file and ")" in cur_file:
                    try:
                        f_num = int(cur_file[1:].split("/", 1)[0])
                        if f_num < self._max_file_num:
                            allow_upd = False
                        else:
                            self._max_file_num = f_num
                    except ValueError:
                        pass
                if allow_upd:
                    self.cur_file = cur_file
            elif core_lbl == "B2_SHARK_HOLO_PYRRHA":
                self.cur_file = "B2 Holo-Pyrrha Macro-Stream Scan..."
            if self.tot_b > 0 and self.c_tot > 0 and self.c_idx >= self.c_tot and core_lbl not in ("B2_SHARK_HOLO_PYRRHA", "Restore Files"):
                self.finished = True
            elif core_lbl in ("B2_SHARK_HOLO_PYRRHA", "Restore Files"):
                self.finished = False

    def _run(self) -> None:
        interval = float(TELEMETRY_POLICY.get("refresh_interval_sec", 0.5))
        while not self.stop_evt.wait(interval):
            self._render()

    def stop(self) -> None:
        self.stop_evt.set()
        self.thread.join(timeout=1.0)
        if self.printed_any:
            self._render(final_state=2)
            if self.shm.active:
                time.sleep(0.03)
            else:
                print()
            self.printed_any = False
        self.shm.close()

    def _query_pool_state(self) -> tuple[str, int]:
        try:
            from shark_engine import _get_mem_pool
            mp_live = _get_mem_pool()
            if mp_live is not None:
                status_str = mp_live.format_status_line()[:74]
                with mp_live._cond:
                    live_b = int(mp_live._live_bytes_val.value)
                return status_str, live_b
        except Exception:
            pass
        return "", 0

    def _render(self, final_state: int = 1) -> None:
        with self.lock:
            now = time.perf_counter()
            elapsed = max(0.0, now - self.start_t)
            mem_live_txt, pool_live_b = self._query_pool_state()
            eff_done_b = self.done_b if self.tag.startswith("COMPRESS") else max(self.done_b, pool_live_b)
            active_core_str = self.core_label
            if (not active_core_str or active_core_str == "Pyramid Screening") and self.live_core_val is not None and not self.finished:
                cid = self.live_core_val.value
                if cid in SYMMETRIC_CORE_CLASS_NAMES:
                    active_core_str = SYMMETRIC_CORE_CLASS_NAMES[cid]
            if self.tot_b <= 0 or self.finished:
                pct = 100.0
            elif self.c_idx <= 0 and eff_done_b <= 0:
                pct = 0.0
                self.last_render_t = now
            else:
                if self.c_tot <= 0:
                    # Phase 1: Directory bundling / EZIP preparation (bounded to 0.0% .. 12.0%)
                    prep_ratio = min(1.0, float(eff_done_b) / float(max(1, self.tot_b)))
                    raw_pct = prep_ratio * 12.0
                    pct = max(self.max_pct, min(12.0, raw_pct))
                    self.max_pct = pct
                else:
                    # Phase 2: Main parallel chunk compression / extraction
                    if self.comp_start_t is None:
                        self.comp_start_t = now
                    base_offset = 12.0 if self.max_pct > 0.0 and self.c_idx == 0 else 0.0
                    span_pct = 99.4 - base_offset

                    if self.plan_weights and self.plan_total_weight > 0.0:
                        k_done = min(self.c_idx, len(self.plan_weights))
                        done_w = self.plan_prefix_w[k_done]
                        frac = min(1.0, done_w / self.plan_total_weight)
                    else:
                        byte_frac = min(1.0, float(eff_done_b) / float(max(1, self.tot_b)))
                        chunk_frac = min(1.0, float(self.c_idx) / float(max(1, self.c_tot)))
                        frac = max(byte_frac, chunk_frac) if self.finished else min(byte_frac, chunk_frac)

                    raw_pct = base_offset + (frac * span_pct)
                    chunk_cap = base_offset + (((self.c_idx + 0.95) / float(max(1, self.c_tot))) * span_pct)
                    pct = max(self.max_pct, min(99.5, min(raw_pct, chunk_cap)))
                    self.max_pct = pct

            # Real measured throughput (0 estimation)
            real_bps = float(eff_done_b) / max(0.05, elapsed)
            if eff_done_b <= 0:
                rate_str = " 0.00 MB/s"
            elif real_bps >= 104857.6:
                rate_str = f"{real_bps / 1048576.0:5.2f} MB/s"
            else:
                rate_str = f"{real_bps / 1024.0:5.1f} KB/s"

            dots = "." * (int(now * 2.0) % 4)
            if self.c_tot > 0:
                if not self.finished:
                    c_part = f"{min(self.c_tot, self.c_idx + 1)}{dots:<3}{self.c_idx}/{self.c_tot}"[:13]
                else:
                    unit_tag = " files" if active_core_str == "Restore Files" else ""
                    c_part = f"{self.c_idx}/{self.c_tot}{unit_tag}"[:13]
            elif self._max_file_num > 0:
                c_part = f"{self._max_file_num}f{dots:<3}"[:13]
            else:
                c_part = f"scanning{dots:<3}"[:13]
            pool_clean = _compact_mem_pool(mem_live_txt)
            pool_row = f" Memory Pool       : {pool_clean[:56]:<56}" if pool_clean else ""
            if final_state == 2:
                disp_file = "Done"
            elif self.tag.startswith("EXTRACT") and self.c_tot > 0 and active_core_str != "Restore Files":
                disp_file = f"Decompressing stream ({min(self.c_tot, self.c_idx + 1)}/{self.c_tot} chunks)..."
            else:
                disp_file = self.cur_file or "Processing stream..."
            file_row = f" Current File      : {compact_path(disp_file, 56):<56}"
            time_row = f" Timestamp         : {time.strftime('%a %Y-%m-%d %H:%M:%S'):<56}"

            stat_row = f" [{self.tag.strip():<8}] {pct:5.1f}% : ({c_part:<15}) | {active_core_str[:13]:<13} | {elapsed:4.0f}s | {rate_str.strip():>9}"[:78]
            self.printed_any = True
            if self.shm.active:
                self.shm.publish(pool_row[:78], file_row[:78], time_row[:78], stat_row, state=final_state)
            else:
                c_part_m = "0/0"
                if "Cores:" in mem_live_txt:
                    c_part_m = mem_live_txt.split("Cores:", 1)[1].split("|", 1)[0].strip()
                stage_lbl = active_core_str if active_core_str else "Processing"
                if stage_lbl.startswith("CORE_0") and len(stage_lbl) >= 7 and stage_lbl[6].isdigit():
                    short_tag = _CORE_TYPE_TAGS.get(stage_lbl, "Engine")
                    stage_lbl = f"C{stage_lbl[6]}:{short_tag}"
                bracket_part = f"({c_part.strip()})"
                line_out = (
                    f" [{self.tag.strip():<8}] {pct:5.1f}% {bracket_part:<15} | {elapsed:4.0f}s "
                    f"| {rate_str.strip():>10} | {c_part_m:>5}c | {stage_lbl[:14]:<14}"
                )
                print(f"\r{line_out[:78]:<78}", end="", flush=True)


if __name__ == "__main__":
    import io
    import contextlib

    buf = io.StringIO()
    sample_modes = {"CORE_01_TEXT (AFFINE+RANS)": 131, "CORE_02_BINARY (IDENT+PYRLZ)": 13, "CORE_03_TENSOR (TETRA3D+RANS)": 3}
    sample_stats = {
        "s0": 1,
        "num_chunks": 147,
        "brain": {"steer_pct": 100.0, "learn_pct": 99.3, "forget_pct": 0.7, "steered": 147, "total": 147, "reset": 1},
    }
    with contextlib.redirect_stdout(buf):
        print_summary_telemetry(469704418, 177648680, 22.0, sample_modes, sample_stats)
        print_5point_verification(88, False, False, "--mode balanced (Scale 16x | 16 Cores)", sample_modes, 469704418, True, 119)
    lines = buf.getvalue().splitlines()
    assert all(len(ln) <= 78 for ln in lines), f"Line >78 chars: {[ln for ln in lines if len(ln) > 78]}"
    pass_rows = [ln for ln in lines if ln.startswith((" Status", " [1/5]", " [2/5]", " [3/5]", "       ->", " [4/5]", " [5/5]"))]
    assert all(len(ln) > 50 and ln[50] == ":" for ln in pass_rows), f"Misaligned colon: {pass_rows}"
    print("[OK] shark_telemetry.py layout & alignment self-test PASSED (<=78 cols, col-50 aligned).")
