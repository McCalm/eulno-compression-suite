# ==============================================================================
# FILE:         eulno_beta_engine.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       ELP8 Core Engine (RFC-88/152B Container, Auto-Config & MDL)
# PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.3.1 (SHARK_RAM_GUARD)
# DATE:         2026-12-01 07:59
#
# DESCRIPTION:  Implements the IETF RFC draft-heilos-eulno-elp8-00 Big-Endian
#               container (88B / 152B header), Argon2id + XChaCha20-Poly1305 AEAD,
#               automatic config.ini creation, unified fast/balanced/max/comp
#               modes, Office-safe RAM/CPU scaling, and MDL routing across G0..G11.
# ==============================================================================


import os
import sys
import hmac
import shutil
import struct
import ctypes
import hashlib
import configparser
from concurrent.futures import ProcessPoolExecutor, FIRST_COMPLETED, wait
import numpy as np

from eulno_shark_gears import (
    MAX_SAFE_CHUNK_SIZE,
    GANG_NAMES,
    HAS_C99_CORE,
    HAS_COMP_CORE,
    HAS_SHARK_CORE,
    HAS_VRAM_G9,
    MIN_G9_BYTES,
    g1_shark_turbo_zigzag,
    g2_shark_nibble_transpose,
    g3_shark_tetra3d,
    g4_shark_bitplane_pascal,
    g5_shark_mtf_tetra,
    g6_shark_wheel8_spiral,
    g7_shark_bwt_context,
    g8_shark_pocket_ai,
    g9_shark_vram_caravan,
    g10_shark_log_depth,
    g11_shark_resonator,
    decode_gear_payload,
)


try:
    from nacl.bindings import (
        crypto_pwhash_alg,
        crypto_pwhash_ALG_ARGON2ID13,
        crypto_pwhash_argon2id_OPSLIMIT_INTERACTIVE,
        crypto_pwhash_argon2id_MEMLIMIT_INTERACTIVE,
        crypto_secretstream_xchacha20poly1305_KEYBYTES,
        crypto_secretstream_xchacha20poly1305_HEADERBYTES,
        crypto_secretstream_xchacha20poly1305_ABYTES,
        crypto_secretstream_xchacha20poly1305_TAG_MESSAGE,
        crypto_secretstream_xchacha20poly1305_TAG_FINAL,
        crypto_secretstream_xchacha20poly1305_state,
        crypto_secretstream_xchacha20poly1305_init_push,
        crypto_secretstream_xchacha20poly1305_push,
        crypto_secretstream_xchacha20poly1305_init_pull,
        crypto_secretstream_xchacha20poly1305_pull,
    )
    HAS_PYNACL = True
except Exception:
    HAS_PYNACL = False

ELP8_MAGIC = b"ELP8"
ELP8_VERSION = 1
ELP8_BASE_HDR_FMT = ">4sBBBBQQ"
ELP8_BASE_HDR_LEN = 24
ELP8_ANCHOR_LEN = 64
ELP8_FULL_HDR_LEN = 88

FLAG_MULTI_CHUNK = 0x04
FLAG_AUTH_HMAC = 0x08
FLAG_ENCRYPTED = 0x10

PROBE_HALF_SIZE = 16384
DEFAULT_CHUNK_SIZE = 8 * 1024 * 1024
GEAR_DESCRIPTIONS = {
    "G0_RAW": "Incompressible Passthrough",
    "G1_TURBO_ZIGZAG": "Stride-Order Delta + ZigZag",
    "G2_NIBBLE_TRANSPOSE": "16x64 Nibble Column Matrix",
    "G3_TETRA3D": "3D-Tetrahedron Volume Gradient",
    "G4_BITPLANE_PASCAL": "8-Bitplane Pascal C(64,k)",
    "G5_MTF_TETRA": "3D-Tetrahedron + MTF-16",
    "G6_WHEEL8_SPIRAL": "RFC Counter-Rotating Wheel-8",
    "G7_BWT_CONTEXT": "32KB Suffix-BWT + Ctx2-rANS",
    "G8_POCKET_AI_V63": "17-Expert Neural Bit-Mixer",
    "G9_VRAM_CARAVAN": "1024-Lane GPU VRAM Caravan",
    "G10_LOG_DEPTH_COMP": "Log-Depth Order-12 Cascade",
    "G11_SHARK_RESONATOR": "32K-Vault + 64D-FWHT + 2D-Sonar",
}


DEFAULT_CONFIG_INI = """# ==============================================================================
# FILE:         config.ini
# PROJECT:      EULNO (.elp8) - Deterministic Integer & Neural Compression Engine
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# DESCRIPTION:  Global configuration file ("auto" = dynamic hardware detection)
# ==============================================================================

[General]
language = en

[Hardware]
physical_cores = auto
logical_threads = auto
ram_gb = auto

[Performance]
worker_threads = auto
default_mode = balanced
g8_scale = auto
min_chunk_mb = 4

[Security]
bsi_password_policy = on
disk_safety_buffer_mb = 2048
"""
def normalize_mode_name(mode: str | None) -> str:
    """Normalizes mode names to fast, balanced, max, or competition."""
    m = (mode or "balanced").strip().lower()
    if m in ("fast", "turbo"):
        return "fast"
    if m in ("max", "ultra"):
        return "max"
    if m in ("competition", "comp"):
        return "competition"
    return "balanced"


def sha512_bytes(data: bytes) -> bytes:
    return hashlib.sha512(data).digest()


def compute_s0_sector(anchor_hash: bytes, modulus: int = 8) -> int:
    (val,) = struct.unpack(">Q", anchor_hash[:8])
    return val % modulus


def load_global_config() -> dict:
    """Reads global config.ini and auto-creates it with safe defaults if missing."""
    cfg_out = {
        "language": "en",
        "max_cores": None,
        "g8_scale": None,
        "default_mode": "balanced",
        "min_chunk_mb": 4,
        "disk_safety_buffer_mb": 2048,
        "bsi_password_policy": True,
    }
    base_dir = os.path.dirname(os.path.abspath(__file__))
    ini_path = os.path.join(base_dir, "config.ini")
    if not os.path.isfile(ini_path):
        parent_ini = os.path.join(os.path.dirname(base_dir), "config.ini")
        if os.path.isfile(parent_ini):
            ini_path = parent_ini
    if not os.path.isfile(ini_path):
        try:
            with open(ini_path, "w", encoding="utf-8") as wf:
                wf.write(DEFAULT_CONFIG_INI)
        except OSError:
            pass
        return cfg_out
    try:
        parser = configparser.ConfigParser()
        parser.read(ini_path, encoding="utf-8")
        if parser.has_section("General"):
            lg = parser.get("General", "language", fallback="en").strip().lower()
            if lg:
                cfg_out["language"] = lg
        if parser.has_section("Performance"):
            wt = parser.get("Performance", "worker_threads", fallback="auto").strip().lower()
            if wt.isdigit() and int(wt) >= 1:
                cfg_out["max_cores"] = int(wt)
            dm = parser.get("Performance", "default_mode", fallback="balanced").strip().lower()
            if dm in ("fast", "balanced", "max", "competition", "turbo", "ultra", "comp"):
                cfg_out["default_mode"] = normalize_mode_name(dm)
            gs = parser.get("Performance", "g8_scale", fallback="auto").strip().lower()
            if gs.isdigit() and int(gs) in (1, 2, 4, 16):
                cfg_out["g8_scale"] = int(gs)
            mcm = parser.get("Performance", "min_chunk_mb", fallback="4").strip()
            if mcm.isdigit() and 1 <= int(mcm) <= 64:
                cfg_out["min_chunk_mb"] = int(mcm)
        if parser.has_section("Security"):
            buf_mb = parser.get("Security", "disk_safety_buffer_mb", fallback="2048").strip()
            if buf_mb.isdigit() and int(buf_mb) >= 0:
                cfg_out["disk_safety_buffer_mb"] = int(buf_mb)
            pol = parser.get("Security", "bsi_password_policy", fallback="on").strip().lower()
            if pol in ("off", "false", "0", "no"):
                cfg_out["bsi_password_policy"] = False
            elif pol in ("on", "true", "1", "yes"):
                cfg_out["bsi_password_policy"] = True
    except Exception:
        pass
    return cfg_out
def _get_ram_stats_bytes() -> tuple[int, int]:
    """Returns (available_ram_bytes, total_ram_bytes) across Windows & POSIX."""
    try:
        if sys.platform == "win32":
            class MEMORYSTATUSEX(ctypes.Structure):
                _fields_ = [
                    ("dwLength", ctypes.c_ulong),
                    ("dwMemoryLoad", ctypes.c_ulong),
                    ("ullTotalPhys", ctypes.c_ulonglong),
                    ("ullAvailPhys", ctypes.c_ulonglong),
                    ("ullTotalPageFile", ctypes.c_ulonglong),
                    ("ullAvailPageFile", ctypes.c_ulonglong),
                    ("ullTotalVirtual", ctypes.c_ulonglong),
                    ("ullAvailVirtual", ctypes.c_ulonglong),
                    ("ullAvailExtendedVirtual", ctypes.c_ulonglong),
                ]
            stat = MEMORYSTATUSEX(dwLength=ctypes.sizeof(MEMORYSTATUSEX))
            if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(stat)):
                return int(stat.ullAvailPhys), int(stat.ullTotalPhys)
        elif hasattr(os, "sysconf") and "SC_AVPHYS_PAGES" in os.sysconf_names:
            avail_p = os.sysconf("SC_AVPHYS_PAGES")
            tot_p = os.sysconf("SC_PHYS_PAGES")
            page_sz = os.sysconf("SC_PAGE_SIZE")
            if avail_p > 0 and tot_p > 0 and page_sz > 0:
                return int(avail_p * page_sz), int(tot_p * page_sz)
    except Exception:
        pass
    return 4 * 1024 * 1024 * 1024, 8 * 1024 * 1024 * 1024


def _detect_hardware_topology() -> tuple[int, int, str]:
    """Dynamically detects (physical_cores, logical_threads, cache_summary_str)."""
    logical = os.cpu_count() or 4
    phys_cores = 0
    l1_b = l2_b = l3_b = 0
    try:
        if sys.platform == "win32":
            class CACHE_DESCRIPTOR(ctypes.Structure):
                _fields_ = [
                    ("Level", ctypes.c_ubyte),
                    ("Associativity", ctypes.c_ubyte),
                    ("LineSize", ctypes.c_ushort),
                    ("Size", ctypes.c_ulong),
                    ("Type", ctypes.c_int),
                ]
            class INFO_UNION(ctypes.Union):
                _fields_ = [("Cache", CACHE_DESCRIPTOR), ("Pad", ctypes.c_ulonglong * 2)]
            class SLPI(ctypes.Structure):
                _fields_ = [
                    ("ProcessorMask", ctypes.c_size_t),
                    ("Relationship", ctypes.c_int),
                    ("u", INFO_UNION),
                ]
            k32 = ctypes.windll.kernel32
            buf_len = ctypes.c_ulong(0)
            k32.GetLogicalProcessorInformation(None, ctypes.byref(buf_len))
            if buf_len.value > 0:
                raw = ctypes.create_string_buffer(buf_len.value)
                if k32.GetLogicalProcessorInformation(raw, ctypes.byref(buf_len)):
                    step = ctypes.sizeof(SLPI)
                    for off in range(0, buf_len.value, step):
                        item = SLPI.from_buffer_copy(raw.raw[off : off + step])
                        if item.Relationship == 0:
                            phys_cores += 1
                        elif item.Relationship == 2:
                            lvl, sz = item.u.Cache.Level, int(item.u.Cache.Size)
                            if lvl == 1: l1_b += sz
                            elif lvl == 2: l2_b += sz
                            elif lvl == 3: l3_b += sz
        else:
            core_ids = set()
            cpu_root = "/sys/devices/system/cpu"
            if os.path.isdir(cpu_root):
                for entry in os.listdir(cpu_root):
                    if entry.startswith("cpu") and entry[3:].isdigit():
                        cid_p = os.path.join(cpu_root, entry, "topology", "core_id")
                        pid_p = os.path.join(cpu_root, entry, "topology", "physical_package_id")
                        if os.path.isfile(cid_p):
                            with open(cid_p, "r", encoding="utf-8") as fc:
                                cid = fc.read().strip()
                            pid = "0"
                            if os.path.isfile(pid_p):
                                with open(pid_p, "r", encoding="utf-8") as fp:
                                    pid = fp.read().strip()
                            core_ids.add((pid, cid))
            if core_ids:
                phys_cores = len(core_ids)
            base = "/sys/devices/system/cpu/cpu0/cache"
            if os.path.isdir(base):
                for entry in os.listdir(base):
                    cdir = os.path.join(base, entry)
                    lvl_p, sz_p = os.path.join(cdir, "level"), os.path.join(cdir, "size")
                    if os.path.isfile(lvl_p) and os.path.isfile(sz_p):
                        with open(lvl_p, "r", encoding="utf-8") as fl:
                            lvl = int(fl.read().strip())
                        with open(sz_p, "r", encoding="utf-8") as fs:
                            s_txt = fs.read().strip().upper()
                        mult = 1024 if s_txt.endswith("K") else (1048576 if s_txt.endswith("M") else 1)
                        val = int("".join(ch for ch in s_txt if ch.isdigit()) or "0") * mult
                        if lvl == 1: l1_b += val
                        elif lvl == 2: l2_b += val
                        elif lvl == 3: l3_b += val
    except Exception:
        pass

    if phys_cores <= 0:
        phys_cores = max(1, logical // 2)
    if sys.platform == "win32":
        phys_cores = min(60, phys_cores)

    if l1_b == 0 and l2_b == 0 and l3_b == 0:
        cache_str = "Auto (Hardware-Managed)"
    else:
        def _fmt(b: int) -> str:
            return f"{b / 1048576.0:.1f} MB" if b >= 1048576 else f"{b // 1024} KB"
        cache_str = f"L1: {_fmt(l1_b)} | L2: {_fmt(l2_b)} | L3: {_fmt(l3_b)}"
    return phys_cores, logical, cache_str


def resolve_office_hardware_plan(
    orig_len: int,
    mode: str = "balanced",
    single_core: bool = False,
    g8_scale: int | None = None,
    chunk_size: int | None = None,
) -> tuple[int, int, int, bool]:
    """Adapts workers, chunk_size, G8 scale, and G10 (competition-only) to host RAM & CPU."""
    norm_mode = normalize_mode_name(mode)
    ini = load_global_config()
    avail_ram, total_ram = _get_ram_stats_bytes()
    phys_cores, _, _ = _detect_hardware_topology()


    if single_core or norm_mode == "competition":
        workers = 1
    elif ini["max_cores"] is not None:
        workers = min(phys_cores, ini["max_cores"])
    else:
        workers = max(1, phys_cores - 2) if phys_cores >= 6 else phys_cores

    eff_scale_hint = g8_scale if g8_scale in (1, 2, 4, 16) else ini["g8_scale"]
    if eff_scale_hint in (1, 2, 4, 16):
        sc = eff_scale_hint
    elif norm_mode in ("max", "competition"):
        sc = 16 if avail_ram >= 5 * 1024 * 1024 * 1024 else (4 if avail_ram >= 1536 * 1024 * 1024 else 1)
    else:
        ram_per_worker = avail_ram // max(1, workers)
        sc = 16 if ram_per_worker >= 3200 * 1024 * 1024 else (4 if ram_per_worker >= 850 * 1024 * 1024 else 1)

    shark_worker_mb = {1: 240, 2: 420, 4: 760, 16: 2800} if HAS_SHARK_CORE else {1: 32, 2: 56, 4: 96, 16: 320}
    per_worker_bytes = (32 if norm_mode == "fast" else shark_worker_mb.get(sc, 760)) * 1024 * 1024
    ram_ceiling = min(int(avail_ram * 0.55), int(total_ram * 0.50))
    safe_worker_cap = max(1, ram_ceiling // per_worker_bytes)
    workers = max(1, min(workers, safe_worker_cap))


    if chunk_size is None:
        min_floor = ini["min_chunk_mb"] * 1024 * 1024
        if orig_len <= 0:
            c_sz = DEFAULT_CHUNK_SIZE
        elif norm_mode == "fast":
            c_sz = max(2 * 1024 * 1024, min(8 * 1024 * 1024, orig_len // workers))
        elif norm_mode == "competition":
            c_sz = MAX_SAFE_CHUNK_SIZE
        elif norm_mode == "max":
            max_floor = max(min_floor, 8 * 1024 * 1024)
            target = orig_len // workers
            c_sz = max(max_floor, min(32 * 1024 * 1024, target)) if orig_len >= max_floor else orig_len
        else:
            target = orig_len // workers
            c_sz = max(min_floor, min(32 * 1024 * 1024, target)) if orig_len >= min_floor else orig_len
    else:
        c_sz = chunk_size

    allow_g10 = (norm_mode == "competition") and HAS_COMP_CORE and (avail_ram >= 10 * 1024 * 1024 * 1024)
    return workers, max(1, min(MAX_SAFE_CHUNK_SIZE, c_sz)), sc, allow_g10


def get_hardware_telemetry(
    workers: int,
    mode: str,
    g8_scale: int,
    allow_g10: bool,
    use_vram: bool,
) -> dict:
    """Returns formatted English RAM, GPU VRAM, CPU Topology, and Pipeline telemetry."""
    norm_mode = normalize_mode_name(mode)
    avail_ram, total_ram = _get_ram_stats_bytes()
    phys_cores, logical_threads, cache_str = _detect_hardware_topology()
    shark_worker_mb = {1: 240, 2: 420, 4: 760, 16: 2800} if HAS_SHARK_CORE else {1: 32, 2: 56, 4: 96, 16: 320}
    per_worker_mb = 32 if norm_mode == "fast" else shark_worker_mb.get(g8_scale, 760)
    ram_budget_mb = (7372 + per_worker_mb) if allow_g10 else (workers * per_worker_mb)
    ram_str = (
        f"~{ram_budget_mb / 1024.0:.2f} GB" if ram_budget_mb >= 1024 else f"~{ram_budget_mb} MB ({workers}x {per_worker_mb} MB)"
    ) + f" | Free: {avail_ram / (1024**3):.1f} / {total_ram / (1024**3):.1f} GB"
    vram_budget_mb = 1075 if (HAS_VRAM_G9 and use_vram) else 0
    vram_str = "Not available (CPU Mode)"
    if HAS_VRAM_G9:
        try:
            import torch
            free_v, tot_v = torch.cuda.mem_get_info()
            state_lbl = f"Active (~{vram_budget_mb} MB / {vram_budget_mb / 1024.0:.2f} GB)" if use_vram else "Standby (0 MB active)"
            vram_str = f"{state_lbl} | Free: {free_v / (1024**3):.1f} / {tot_v / (1024**3):.1f} GB"
        except Exception:
            vram_str = "Active (~1.05 GB)" if use_vram else "Standby (0 MB active)"

    if norm_mode == "fast":
        pipe_str = "MDL G0..G7 (Fast 1D/3D/BWT Integer Gears)"
    elif allow_g10:
        pipe_str = "MDL G0..G8 + G11 Shark + G10 (Full 12-Gear Cascade)"
    elif HAS_SHARK_CORE:
        pipe_str = "MDL G0..G8 + G11 Shark + 2D-Sonar (C99 Native)"
    else:
        pipe_str = f"MDL G0..G8 ({'C99 Native Core' if HAS_C99_CORE else 'Pure-Integer Python'} + 3D/BWT)"
    if HAS_VRAM_G9 and use_vram:
        pipe_str += " + G9 VRAM"


    return {
        "phys_cores": phys_cores,
        "logical_threads": logical_threads,
        "ram_budget_mb": ram_budget_mb,
        "ram_line": ram_str,
        "vram_budget_mb": vram_budget_mb,
        "vram_line": vram_str,
        "cache_line": cache_str,
        "pipeline_line": pipe_str,
    }


def is_incompressible_noise(arr: np.ndarray) -> bool:
    """Fast 0-order and 1st-order entropy filter to bypass random/encrypted data via G0_RAW."""
    n = len(arr)
    if n < 256:
        return False
    counts = np.bincount(arr, minlength=256)
    nz = counts[counts > 0].astype(np.float64)
    p = nz / float(n)
    if float(-np.sum(p * np.log2(p))) < 7.95:
        return False
    diffs = (arr[1:].astype(np.int16) - arr[:-1].astype(np.int16)) & 0xFF
    d_counts = np.bincount(diffs, minlength=256)
    d_nz = d_counts[d_counts > 0].astype(np.float64)
    dp = d_nz / float(len(diffs))
    return float(-np.sum(dp * np.log2(dp))) >= 7.95


def _extract_probe_window(chunk: bytes) -> bytes:
    """Extracts a 32-KiB split window (16 KiB start + 16 KiB middle) for fast MDL screening."""
    n = len(chunk)
    if n <= PROBE_HALF_SIZE * 2:
        return chunk
    mid = (n // 2) & ~1023
    return chunk[:PROBE_HALF_SIZE] + chunk[mid : mid + PROBE_HALF_SIZE]


def compress_single_chunk_mdl(
    chunk: bytes,
    phase_anchor: int,
    mode: str = "balanced",
    g8_scale: int = 4,
    use_vram: bool = False,
    allow_g10: bool = False,
) -> tuple[int, bytes]:
    """Selects minimum-description-length gear across G0..G10 for a single chunk."""
    norm_mode = normalize_mode_name(mode)
    arr = np.frombuffer(chunk, dtype=np.uint8)
    best_g, best_p = 0, chunk
    if is_incompressible_noise(arr):
        return best_g, best_p

    p1 = g1_shark_turbo_zigzag.encode(chunk)
    if len(p1) < len(best_p):
        best_g, best_p = 1, p1

    probe = _extract_probe_window(chunk)
    fast_cands = (
        (2, g2_shark_nibble_transpose.encode),
        (3, g3_shark_tetra3d.encode),
        (4, g4_shark_bitplane_pascal.encode),
        (5, g5_shark_mtf_tetra.encode),
        (6, lambda b: g6_shark_wheel8_spiral.encode(b, phase_anchor, 8)),
        (7, g7_shark_bwt_context.encode),
    )

    if len(probe) < len(chunk):
        win_g, win_fn, win_len = None, None, min(len(probe), len(g1_shark_turbo_zigzag.encode(probe)))
        for g_id, fn in fast_cands:
            cl = len(fn(probe))
            if cl < win_len:
                win_len, win_g, win_fn = cl, g_id, fn
        if win_fn is not None:
            full_c = win_fn(chunk)
            if len(full_c) < len(best_p):
                best_g, best_p = win_g, full_c
    else:
        for g_id, fn in fast_cands:
            full_c = fn(chunk)
            if len(full_c) < len(best_p):
                best_g, best_p = g_id, full_c

    if norm_mode != "fast" and (HAS_C99_CORE or len(chunk) <= 262144):
        p8 = g8_shark_pocket_ai.encode(chunk, table_scale=g8_scale)
        if len(p8) < len(best_p):
            best_g, best_p = 8, p8

    if norm_mode != "fast" and HAS_SHARK_CORE and len(chunk) >= 4096:
        os.environ["EULNO_SHARK_QUIET"] = "1"
        p11 = g11_shark_resonator.encode(chunk, table_scale=g8_scale)
        if len(p11) < len(best_p):
            best_g, best_p = 11, p11

    if allow_g10 and HAS_COMP_CORE:
        p10 = g10_shark_log_depth.encode(chunk)
        if len(p10) < len(best_p):
            best_g, best_p = 10, p10

    if use_vram and HAS_VRAM_G9 and len(chunk) >= MIN_G9_BYTES and len(best_p) > int(len(chunk) * 0.55):
        p9 = g9_shark_vram_caravan.encode(chunk)
        if len(p9) < len(best_p):
            best_g, best_p = 9, p9

    return best_g, best_p
def _derive_aead_key(password: str, salt16: bytes) -> bytes:
    if not HAS_PYNACL:
        raise RuntimeError("PyNaCl is required for Argon2id + XChaCha20-Poly1305 encryption.")
    return crypto_pwhash_alg(
        crypto_secretstream_xchacha20poly1305_KEYBYTES,
        password.encode("utf-8"),
        salt16,
        crypto_pwhash_argon2id_OPSLIMIT_INTERACTIVE,
        crypto_pwhash_argon2id_MEMLIMIT_INTERACTIVE,
        crypto_pwhash_ALG_ARGON2ID13,
    )


def _set_office_background_priority() -> None:
    """Sets worker process priority below normal so desktop UI and Office stay 100% responsive."""
    try:
        if sys.platform == "win32":
            BELOW_NORMAL_PRIORITY_CLASS = 0x00004000
            handle = ctypes.windll.kernel32.GetCurrentProcess()
            ctypes.windll.kernel32.SetPriorityClass(handle, BELOW_NORMAL_PRIORITY_CLASS)
        elif hasattr(os, "nice"):
            os.nice(10)
    except Exception:
        pass


def _worker_encode_chunk(task: tuple) -> tuple[int, int, int, bytes]:
    _set_office_background_priority()
    idx, chunk, phase_anchor, mode, g8_scale = task
    g_id, comp = compress_single_chunk_mdl(chunk, phase_anchor, mode, g8_scale, False, False)
    return idx, g_id, len(chunk), comp

def _worker_decode_chunk(task: tuple) -> tuple[int, int, bytes]:
    _set_office_background_priority()
    os.environ["EULNO_SHARK_QUIET"] = "1"
    idx, g_id, payload, expected_len, phase_anchor = task
    plain = decode_gear_payload(g_id, payload, expected_len, phase_anchor=phase_anchor, modulus=8)
    return idx, g_id, plain

def compress_file_stream(
    in_stream,
    out_stream,
    orig_len: int,
    anchor_hash: bytes,
    chunk_size: int | None = None,
    auth_key: bytes | None = None,
    password: str | None = None,
    single_core: bool = False,
    use_vram: bool = False,
    progress_cb=None,
    mode: str = "balanced",
    g8_scale: int | None = None,
    cancel_event=None,
) -> dict:
    """Compresses stream into RFC-compliant 88/152B ELP8 container with O(1)-RAM multi-core."""
    if normalize_mode_name(mode) == "competition":
        use_vram = False
    if not getattr(out_stream, "seekable", lambda: False)():
        raise ValueError("Output stream must be seekable for ELP8 header finalization.")

    norm_mode = normalize_mode_name(mode)
    ini_cfg = load_global_config()
    if hasattr(out_stream, "name") and isinstance(out_stream.name, str):
        parent_dir = os.path.dirname(os.path.abspath(out_stream.name))
        if os.path.exists(parent_dir):
            free_disk = shutil.disk_usage(parent_dir).free
            req_disk = orig_len + ini_cfg["disk_safety_buffer_mb"] * 1024 * 1024
            if free_disk < req_disk:
                raise ValueError(
                    f"Insufficient disk space: {free_disk // (1024**2)} MB free, requires >= {req_disk // (1024**2)} MB (incl. safety buffer)."
                )

    workers, c_sz, resolved_sc, allow_g10 = resolve_office_hardware_plan(
        orig_len, mode=norm_mode, single_core=single_core, g8_scale=g8_scale, chunk_size=chunk_size
    )
    hw_tel = get_hardware_telemetry(workers, norm_mode, resolved_sc, allow_g10, use_vram)
    flags = FLAG_MULTI_CHUNK
    if auth_key:
        flags |= FLAG_AUTH_HMAC
    if password:
        flags |= FLAG_ENCRYPTED

    num_chunks = (orig_len + c_sz - 1) // c_sz if orig_len > 0 else 0
    if progress_cb is not None and num_chunks > 0:
        init_gear = "G8_POCKET_AI_V63" if norm_mode != "fast" else "G7_BWT_CONTEXT"
        progress_cb(0, num_chunks, 0, orig_len, init_gear)
    salt16 = os.urandom(16) if password else b""
    hdr_anchor = (salt16 + os.urandom(48)) if password else anchor_hash

    hdr_start = out_stream.tell()
    aad_hdr = struct.pack(ELP8_BASE_HDR_FMT, ELP8_MAGIC, ELP8_VERSION, flags, 8, 2, orig_len, 0) + hdr_anchor
    out_stream.write(aad_hdr)
    if auth_key:
        out_stream.write(b"\x00" * 64)

    payload_start = out_stream.tell()
    enc_state = None
    if password:
        key = _derive_aead_key(password, salt16)
        enc_state = crypto_secretstream_xchacha20poly1305_state()
        out_stream.write(crypto_secretstream_xchacha20poly1305_init_push(enc_state, key))
        ct0 = crypto_secretstream_xchacha20poly1305_push(
            enc_state, anchor_hash, aad_hdr, crypto_secretstream_xchacha20poly1305_TAG_MESSAGE
        )
        out_stream.write(struct.pack(">I", len(ct0)) + ct0)

    count_frame = struct.pack(">I", num_chunks)
    if enc_state is not None:
        tag_c = crypto_secretstream_xchacha20poly1305_TAG_FINAL if num_chunks == 0 else crypto_secretstream_xchacha20poly1305_TAG_MESSAGE
        ct_c = crypto_secretstream_xchacha20poly1305_push(enc_state, count_frame, None, tag_c)
        out_stream.write(struct.pack(">I", len(ct_c)) + ct_c)
    else:
        out_stream.write(count_frame)

    s0 = compute_s0_sector(anchor_hash, 8)
    used_modes = {}
    done_bytes = 0

    def _emit_chunk(idx: int, g_id: int, c_orig: int, comp: bytes) -> None:
        nonlocal done_bytes
        g_name = GANG_NAMES.get(g_id, f"G{g_id}")
        used_modes[g_name] = used_modes.get(g_name, 0) + 1
        frame = struct.pack(">BII", g_id, c_orig, len(comp)) + comp
        if enc_state is not None:
            tag = crypto_secretstream_xchacha20poly1305_TAG_FINAL if idx == num_chunks - 1 else crypto_secretstream_xchacha20poly1305_TAG_MESSAGE
            ct = crypto_secretstream_xchacha20poly1305_push(enc_state, frame, None, tag)
            out_stream.write(struct.pack(">I", len(ct)) + ct)
        else:
            out_stream.write(frame)
        done_bytes += c_orig
        if progress_cb is not None:
            progress_cb(idx + 1, num_chunks, done_bytes, orig_len, g_name)

    if workers <= 1 or num_chunks <= 1 or allow_g10:
        for idx in range(num_chunks):
            if cancel_event is not None and cancel_event.is_set():
                raise InterruptedError("Operation cancelled by user.")
            chunk = in_stream.read(c_sz)
            g_id, comp = compress_single_chunk_mdl(chunk, (s0 + idx) % 8, norm_mode, resolved_sc, use_vram, allow_g10)
            _emit_chunk(idx, g_id, len(chunk), comp)
    else:
        max_in_flight = workers + 2
        next_submit = next_write = 0
        in_flight, ready = {}, {}
        with ProcessPoolExecutor(max_workers=workers) as pool:
            while next_write < num_chunks:
                if cancel_event is not None and cancel_event.is_set():
                    raise InterruptedError("Operation cancelled by user.")
                while next_submit < num_chunks and len(in_flight) < max_in_flight:
                    chunk = in_stream.read(c_sz)
                    fut = pool.submit(_worker_encode_chunk, (next_submit, chunk, (s0 + next_submit) % 8, norm_mode, resolved_sc))
                    in_flight[fut] = (next_submit, chunk)
                    next_submit += 1
                done_futs, _ = wait(in_flight.keys(), return_when=FIRST_COMPLETED)
                for df in done_futs:
                    r_idx, r_chunk = in_flight.pop(df)
                    _, g_id, c_orig, comp = df.result()
                    if use_vram and HAS_VRAM_G9 and len(r_chunk) >= MIN_G9_BYTES and len(comp) > int(c_orig * 0.55):
                        p9 = g9_shark_vram_caravan.encode(r_chunk)
                        if len(p9) < len(comp):
                            g_id, comp = 9, p9
                    ready[r_idx] = (g_id, c_orig, comp)
                while next_write in ready:
                    g_id, c_orig, comp = ready.pop(next_write)
                    _emit_chunk(next_write, g_id, c_orig, comp)
                    next_write += 1

    payload_len = out_stream.tell() - payload_start
    end_pos = out_stream.tell()
    final_hdr = struct.pack(ELP8_BASE_HDR_FMT, ELP8_MAGIC, ELP8_VERSION, flags, 8, 2, orig_len, payload_len) + hdr_anchor
    out_stream.seek(hdr_start)
    out_stream.write(final_hdr)
    if auth_key:
        out_stream.write(hmac.new(auth_key, final_hdr, hashlib.sha512).digest())
    out_stream.seek(end_pos)

    return {
        "modes": used_modes,
        "s0": s0,
        "num_chunks": num_chunks,
        "workers": workers,
        "g8_scale": resolved_sc,
        "encrypted": bool(password),
        "hmac": bool(auth_key),
        "hdr_bytes": 152 if auth_key else 88,
        "telemetry": hw_tel,
    }
def _read_exact_stream(stream, size: int) -> bytes:
    buf = stream.read(size)
    if len(buf) != size:
        raise ValueError("Unexpected EOF / truncated ELP8 stream.")
    return buf


def _pull_encrypted_frame(in_stream, dec_state, aad: bytes | None, expected_tag: int) -> bytes:
    (enc_len,) = struct.unpack(">I", _read_exact_stream(in_stream, 4))
    if enc_len < crypto_secretstream_xchacha20poly1305_ABYTES or enc_len > MAX_SAFE_CHUNK_SIZE + 262144:
        raise ValueError("Encrypted ELP8 frame size out of safe bounds.")
    ct = _read_exact_stream(in_stream, enc_len)
    plain, tag = crypto_secretstream_xchacha20poly1305_pull(dec_state, ct, aad)
    if tag != expected_tag:
        raise ValueError("AEAD stream tag mismatch (truncation or tampering detected).")
    return plain


def decompress_file_stream(
    in_stream,
    out_stream,
    auth_key: bytes | None = None,
    password: str | None = None,
    single_core: bool = False,
    progress_cb=None,
    cancel_event=None,
) -> dict:
    """Decompresses RFC 88/152B ELP8 stream using O(1)-RAM multi-core worker pool."""
    full_hdr = _read_exact_stream(in_stream, ELP8_FULL_HDR_LEN)
    base_hdr = full_hdr[:ELP8_BASE_HDR_LEN]
    hdr_anchor = full_hdr[ELP8_BASE_HDR_LEN:]
    magic, ver, flags, mod_val, hash_id, orig_len, payload_len = struct.unpack(ELP8_BASE_HDR_FMT, base_hdr)

    if magic != ELP8_MAGIC or ver != ELP8_VERSION or mod_val != 8 or hash_id != 2:
        raise ValueError("Invalid RFC ELP8 container header.")
    if (flags & FLAG_AUTH_HMAC) and not auth_key:
        raise ValueError("Archive requires --key-file for HMAC-SHA512 verification.")
    if (flags & FLAG_ENCRYPTED) and not password:
        raise ValueError("Archive is encrypted and requires a password.")

    if flags & FLAG_AUTH_HMAC:
        sig = _read_exact_stream(in_stream, 64)
        if not hmac.compare_digest(sig, hmac.new(auth_key, full_hdr, hashlib.sha512).digest()):
            raise ValueError("HMAC-SHA512 authentication failed (invalid key or tampered header).")

    dec_state = None
    if flags & FLAG_ENCRYPTED:
        if not HAS_PYNACL:
            raise RuntimeError("PyNaCl is required to decrypt this archive.")
        salt16 = hdr_anchor[:16]
        key = _derive_aead_key(password, salt16)
        stream_hdr = _read_exact_stream(in_stream, crypto_secretstream_xchacha20poly1305_HEADERBYTES)
        dec_state = crypto_secretstream_xchacha20poly1305_state()
        crypto_secretstream_xchacha20poly1305_init_pull(dec_state, stream_hdr, key)
        aad_base = struct.pack(ELP8_BASE_HDR_FMT, magic, ver, flags, mod_val, hash_id, orig_len, 0)
        aad_hdr = aad_base + hdr_anchor
        anchor_hash = _pull_encrypted_frame(in_stream, dec_state, aad_hdr, crypto_secretstream_xchacha20poly1305_TAG_MESSAGE)
        if len(anchor_hash) != ELP8_ANCHOR_LEN:
            raise ValueError("Invalid decrypted anchor hash length.")
    else:
        anchor_hash = hdr_anchor

    if flags & FLAG_MULTI_CHUNK:
        if dec_state is not None:
            cnt_raw = _pull_encrypted_frame(
                in_stream, dec_state, None,
                crypto_secretstream_xchacha20poly1305_TAG_MESSAGE if orig_len > 0 else crypto_secretstream_xchacha20poly1305_TAG_FINAL
            )
        else:
            cnt_raw = _read_exact_stream(in_stream, 4)
        if len(cnt_raw) != 4:
            raise ValueError("Invalid chunk count frame.")
        (num_chunks,) = struct.unpack(">I", cnt_raw)
    else:
        num_chunks = 1 if orig_len > 0 else 0

    if (orig_len == 0) != (num_chunks == 0):
        raise ValueError("Header inconsistency between orig_len and num_chunks.")

    s0 = compute_s0_sector(anchor_hash, mod_val)
    hasher = hashlib.sha512()
    written = 0
    used_modes = {}
    os.environ["EULNO_SHARK_QUIET"] = "1"
    workers, _, _, _ = resolve_office_hardware_plan(orig_len, mode="max", single_core=single_core)
    if progress_cb is not None and num_chunks > 0:
        progress_cb(0, num_chunks, 0, orig_len, "MDL Decoding")

    def _read_next_frame(idx: int) -> tuple[int, int, bytes]:
        if dec_state is not None:
            exp_tag = (
                crypto_secretstream_xchacha20poly1305_TAG_FINAL
                if idx == num_chunks - 1
                else crypto_secretstream_xchacha20poly1305_TAG_MESSAGE
            )
            frame = _pull_encrypted_frame(in_stream, dec_state, None, exp_tag)
            if len(frame) < 9:
                raise ValueError("Truncated decrypted chunk frame.")
            g_id, c_orig, c_comp = struct.unpack(">BII", frame[:9])
            if c_orig == 0 or c_orig > MAX_SAFE_CHUNK_SIZE or 9 + c_comp != len(frame):
                raise ValueError("Invalid decrypted chunk frame dimensions.")
            return g_id, c_orig, frame[9:]
        g_id, c_orig, c_comp = struct.unpack(">BII", _read_exact_stream(in_stream, 9))
        if c_orig == 0 or c_orig > MAX_SAFE_CHUNK_SIZE or c_comp > MAX_SAFE_CHUNK_SIZE + 262144:
            raise ValueError("Chunk frame bounds exceeded.")
        return g_id, c_orig, _read_exact_stream(in_stream, c_comp)

    def _commit_plain(idx: int, g_id: int, plain: bytes) -> None:
        nonlocal written
        g_name = GANG_NAMES.get(g_id, f"G{g_id}")
        used_modes[g_name] = used_modes.get(g_name, 0) + 1
        out_stream.write(plain)
        hasher.update(plain)
        written += len(plain)
        if progress_cb is not None:
            progress_cb(idx + 1, num_chunks, written, orig_len, g_name)

    if workers <= 1 or num_chunks <= 1:
        for idx in range(num_chunks):
            if cancel_event is not None and cancel_event.is_set():
                raise InterruptedError("Operation cancelled by user.")
            g_id, c_orig, pay = _read_next_frame(idx)
            plain = decode_gear_payload(g_id, pay, c_orig, phase_anchor=(s0 + idx) % mod_val, modulus=mod_val)
            _commit_plain(idx, g_id, plain)
    else:
        max_in_flight = workers + 2
        next_read = next_write = 0
        in_flight, ready = {}, {}
        with ProcessPoolExecutor(max_workers=workers) as pool:
            while next_write < num_chunks:
                if cancel_event is not None and cancel_event.is_set():
                    raise InterruptedError("Operation cancelled by user.")
                while next_read < num_chunks and len(in_flight) < max_in_flight:
                    g_id, c_orig, pay = _read_next_frame(next_read)
                    fut = pool.submit(_worker_decode_chunk, (next_read, g_id, pay, c_orig, (s0 + next_read) % mod_val))
                    in_flight[fut] = next_read
                    next_read += 1
                done_futs, _ = wait(in_flight.keys(), return_when=FIRST_COMPLETED)
                for df in done_futs:
                    in_flight.pop(df)
                    r_idx, g_id, plain = df.result()
                    ready[r_idx] = (g_id, plain)
                while next_write in ready:
                    g_id, plain = ready.pop(next_write)
                    _commit_plain(next_write, g_id, plain)
                    next_write += 1

    if written != orig_len or not hmac.compare_digest(hasher.digest(), anchor_hash):
        raise ValueError("SHA-512 integrity check failed after full-stream reconstruction!")

    return {
        "orig_len": written,
        "num_chunks": num_chunks,
        "workers": workers,
        "s0": s0,
        "modes": used_modes,
        "encrypted": bool(flags & FLAG_ENCRYPTED),
        "hmac": bool(flags & FLAG_AUTH_HMAC),
        "hdr_bytes": 152 if (flags & FLAG_AUTH_HMAC) else 88,
        "sha512": anchor_hash.hex(),
    }
