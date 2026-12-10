# ==============================================================================
# FILE:         eulno_beta_engine.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       ELP8 Core Engine (RFC-88/152B Container, Auto-Config & MDL)
# PROJECT:      EULNO (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.4.2-beta (G12_EZF2_RESONATOR + 995_MDL_THRESHOLD)
# DATE:         2026-12-10 02:28
#
# DESCRIPTION:  Implements the IETF RFC draft-heilos-eulno-elp8-00 Big-Endian
#               container (88B / 152B header), Argon2id + XChaCha20-Poly1305 AEAD,
#               automatic config.ini creation, pure-integer Office RAM/CPU scaling,
#               MDL routing across G0..G11 + B1_SHARK_VORTEX, and zero-spawn
#               multi-threaded GIL-free C99 stream decompression.
# ==============================================================================


import os
import sys
import hmac
import shutil
import struct
import ctypes
import hashlib
import configparser
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor, FIRST_COMPLETED, wait
import numpy as np

from eulno_shark_gears import (
    MAX_SAFE_CHUNK_SIZE,
    GANG_NAMES,
    HAS_C99_CORE,
    HAS_COMP_CORE,
    HAS_SHARK_CORE,
    HAS_VRAM_G9,
    MIN_G9_BYTES,
    HAS_B1_VORTEX,
    b1_shark_vortex,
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
    g12_ezf2_resonator,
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
    "G12_EZF2_RESONATOR": "Multi-Stride Z-Resonance + Byte-rANS",
    "B1_SHARK_VORTEX": "Auto-Stride 4-Lane Helix + Wave Boost",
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
worker_priority = normal
default_mode = balanced
balanced_g8_fallback = off
g8_scale = auto
min_chunk_mb = 4

[Security]
bsi_password_policy = on
disk_safety_buffer_mb = 2048
"""


def normalize_mode_name(mode: str | None) -> str:
    """Normalizes mode names to fast, balanced, max, competition, or extract."""
    m = (mode or "balanced").strip().lower()
    if m == "fast":
        return "fast"
    if m == "extract":
        return "extract"
    if m == "max":
        return "max"
    if m in ("competition", "comp"):
        return "competition"
    return "balanced"


def _compute_local_hw_hash() -> str:
    """Computes a deterministic 16-char hardware fingerprint (CPU, Cache & RAM) for USB portability."""
    phys, logi, cache_str = _detect_hardware_topology()
    _, tot_ram = _get_ram_stats_bytes()
    sig = f"{sys.platform}|{phys}|{logi}|{cache_str}|{tot_ram // (1024**2)}"
    return hashlib.sha256(sig.encode("utf-8")).hexdigest()[:16]


def load_global_config() -> dict:
    """Reads global config.ini, auto-creates defaults, and recalibrates on hardware change (USB portable)."""
    cfg_out = {
        "language": "en",
        "max_cores": None,
        "worker_priority": "normal",
        "g8_scale": None,
        "default_mode": "balanced",
        "balanced_g8_fallback": "off",
        "min_chunk_mb": 4,
        "disk_safety_buffer_mb": 2048,
        "bsi_password_policy": True,
        "hw_hash": "",
    }
    cur_hash = _compute_local_hw_hash()
    cfg_out["hw_hash"] = cur_hash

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
    try:
        parser = configparser.ConfigParser()
        parser.read(ini_path, encoding="utf-8")
        if not parser.has_section("Hardware"):
            parser.add_section("Hardware")
        saved_hash = parser.get("Hardware", "hw_hash", fallback="auto").strip().lower()
        hw_changed = (saved_hash not in ("", "auto", cur_hash))
        if saved_hash != cur_hash:
            parser.set("Hardware", "hw_hash", cur_hash)
            if hw_changed and parser.has_section("Performance"):
                parser.set("Performance", "worker_threads", "auto")
                parser.set("Performance", "g8_scale", "auto")
            try:
                with open(ini_path, "w", encoding="utf-8") as wf:
                    parser.write(wf)
            except OSError:
                pass

        if parser.has_section("General"):
            lg = parser.get("General", "language", fallback="en").strip().lower()
            if lg:
                cfg_out["language"] = lg
        if parser.has_section("Performance") and not hw_changed:
            wt = parser.get("Performance", "worker_threads", fallback="auto").strip().lower()
            if wt.isdigit() and int(wt) >= 1:
                cfg_out["max_cores"] = int(wt)
            gs = parser.get("Performance", "g8_scale", fallback="auto").strip().lower()
            if gs.isdigit() and int(gs) in (1, 2, 4, 16):
                cfg_out["g8_scale"] = int(gs)
        if parser.has_section("Performance"):
            wp = parser.get("Performance", "worker_priority", fallback="normal").strip().lower()
            if wp in ("low", "below_normal", "normal", "above_normal", "high"):
                cfg_out["worker_priority"] = wp
            dm = parser.get("Performance", "default_mode", fallback="balanced").strip().lower()
            if dm in ("fast", "balanced", "max", "competition", "comp"):
                cfg_out["default_mode"] = normalize_mode_name(dm)
            bg8 = parser.get("Performance", "balanced_g8_fallback", fallback="off").strip().lower()
            if bg8 in ("auto", "off", "on"):
                cfg_out["balanced_g8_fallback"] = bg8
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
    env_prio = os.environ.get("EULNO_WORKER_PRIORITY", "").strip().lower()
    if env_prio in ("low", "below_normal", "normal", "above_normal", "high", "hardcore"):
        cfg_out["worker_priority"] = "high" if env_prio == "hardcore" else env_prio
    return cfg_out


def sha512_bytes(data: bytes) -> bytes:
    return hashlib.sha512(data).digest()


def compute_s0_sector(anchor_hash: bytes, modulus: int = 8) -> int:
    (val,) = struct.unpack(">Q", anchor_hash[:8])
    return val % modulus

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
    l1_per_core = l2_per_core = l3_total = 0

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
                    seen_l3_masks = set()
                    for off in range(0, buf_len.value, step):
                        item = SLPI.from_buffer_copy(raw.raw[off : off + step])
                        if item.Relationship == 0:
                            phys_cores += 1
                        elif item.Relationship == 2:
                            lvl = item.u.Cache.Level
                            sz = int(item.u.Cache.Size)
                            ctype = item.u.Cache.Type
                            if ctype == 1:
                                continue
                            if lvl == 1:
                                l1_per_core = max(l1_per_core, sz)
                            elif lvl == 2:
                                l2_per_core = max(l2_per_core, sz)
                            elif lvl == 3 and item.ProcessorMask not in seen_l3_masks:
                                seen_l3_masks.add(item.ProcessorMask)
                                l3_total += sz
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
                            if cid:
                                core_ids.add((pid, cid))
            if len(core_ids) >= 1:
                phys_cores = len(core_ids)

            base = "/sys/devices/system/cpu/cpu0/cache"
            if os.path.isdir(base):
                for entry in os.listdir(base):
                    cdir = os.path.join(base, entry)
                    lvl_p = os.path.join(cdir, "level")
                    sz_p = os.path.join(cdir, "size")
                    tp_p = os.path.join(cdir, "type")
                    if os.path.isfile(lvl_p) and os.path.isfile(sz_p):
                        if os.path.isfile(tp_p):
                            with open(tp_p, "r", encoding="utf-8") as ft:
                                if ft.read().strip().lower() == "instruction":
                                    continue
                        with open(lvl_p, "r", encoding="utf-8") as fl:
                            lvl = int(fl.read().strip())
                        with open(sz_p, "r", encoding="utf-8") as fs:
                            s_txt = fs.read().strip().upper()
                        mult = 1024 if s_txt.endswith("K") else (1048576 if s_txt.endswith("M") else 1)
                        val = int("".join(ch for ch in s_txt if ch.isdigit()) or "0") * mult
                        if lvl == 1:
                            l1_per_core = max(l1_per_core, val)
                        elif lvl == 2:
                            l2_per_core = max(l2_per_core, val)
                        elif lvl == 3:
                            l3_total = max(l3_total, val)
    except Exception:
        pass

    if phys_cores <= 0 or (logical >= 4 and phys_cores == 1):
        phys_cores = max(1, logical // 2)

    if l1_per_core == 0 and l2_per_core == 0 and l3_total == 0:
        cache_str = "Auto (Hardware-Managed)"
    else:
        def _fmt(b: int) -> str:
            return f"{b / 1048576.0:.1f} MB" if b >= 1048576 else f"{b // 1024} KB"
        cache_str = f"L1d: {_fmt(l1_per_core)}/core | L2: {_fmt(l2_per_core)}/core | L3: {_fmt(l3_total)}"

    return phys_cores, logical, cache_str

def resolve_office_hardware_plan(
    orig_len: int,
    mode: str = "balanced",
    single_core: bool = False,
    g8_scale: int | None = None,
    chunk_size: int | None = None,
) -> tuple[int, int, int, bool]:
    """Adapts chunk_size, active workers, table scale, and G10 to host RAM & CPU."""
    norm_mode = normalize_mode_name(mode)
    ini = load_global_config()
    avail_ram, _ = _get_ram_stats_bytes()
    phys_cores, _, _ = _detect_hardware_topology()

    try:
        base_dir = os.path.dirname(os.path.abspath(__file__))
        ini_path = os.path.join(base_dir, "config.ini")
        if not os.path.isfile(ini_path):
            parent_ini = os.path.join(os.path.dirname(base_dir), "config.ini")
            if os.path.isfile(parent_ini):
                ini_path = parent_ini
        if os.path.isfile(ini_path):
            parser = configparser.ConfigParser()
            parser.read(ini_path, encoding="utf-8")
            if parser.has_section("Hardware"):
                pc_raw = parser.get("Hardware", "physical_cores", fallback="auto").strip().lower()
                ram_raw = parser.get("Hardware", "ram_gb", fallback="auto").strip().lower()
                if pc_raw.isdigit() and int(pc_raw) >= 1:
                    phys_cores = int(pc_raw)
                if ram_raw.isdigit() and int(ram_raw) >= 1:
                    avail_ram = min(avail_ram, int(ram_raw) * (1024 ** 3))
    except Exception:
        pass

    if single_core or norm_mode == "competition":
        max_workers = 1
    elif ini["max_cores"] is not None:
        max_workers = min(phys_cores, ini["max_cores"])
    else:
        max_workers = phys_cores

    if sys.platform == "win32":
        max_workers = min(60, max_workers)
    max_workers = max(1, max_workers)

    # 1. Determine optimal chunk_size FIRST so all 16 cores stay inside L3 cache (max 64 MiB)
    if chunk_size is None:
        min_floor = ini["min_chunk_mb"] * 1024 * 1024
        if orig_len <= 0:
            c_sz = DEFAULT_CHUNK_SIZE
        elif norm_mode == "fast":
            target = orig_len // max_workers
            c_sz = max(2 * 1024 * 1024, min(8 * 1024 * 1024, target)) if orig_len >= 2 * 1024 * 1024 else orig_len
        elif norm_mode == "competition":
            c_sz = MAX_SAFE_CHUNK_SIZE
        elif norm_mode == "max":
            max_floor = max(min_floor, 48 * 1024 * 1024)
            target = orig_len // max(1, min(max_workers, 4))
            c_sz = max(max_floor, min(MAX_SAFE_CHUNK_SIZE, target)) if orig_len >= max_floor else orig_len
        else:  # balanced
            bal_floor = max(min_floor, 6 * 1024 * 1024)
            target = orig_len // max_workers
            c_sz = max(bal_floor, min(MAX_SAFE_CHUNK_SIZE, target)) if orig_len >= bal_floor else orig_len
    else:
        c_sz = chunk_size

    c_sz = max(1, min(MAX_SAFE_CHUNK_SIZE, c_sz))

    # 2. Helper: strict RAM footprint per worker for a given table scale
    def _calc_worker_bytes(scale_val: int) -> int:
        if norm_mode == "fast":
            return 48 * 1024 * 1024 + (2 * c_sz)
        if norm_mode == "extract":
            return 64 * 1024 * 1024 + (2 * c_sz)
        if norm_mode == "balanced":
            table_mb = {1: 18, 2: 34, 4: 68, 16: 260}.get(scale_val, 68) if HAS_C99_CORE else 0
            return (128 + table_mb) * 1024 * 1024 + (2 * c_sz)
        if norm_mode in ("max", "competition") and HAS_SHARK_CORE:
            table_mb = 96 + (scale_val * 135)
        else:
            table_mb = {1: 18, 2: 34, 4: 68, 16: 260, 32: 520, 64: 1040}.get(scale_val, 68)
        return (96 + table_mb) * 1024 * 1024 + (2 * c_sz)

    # 3. Select highest table scale that fits BOTH chunk size and active worker RAM budget
    safe_ram_budget = (avail_ram * 3) // 4
    eff_scale_hint = g8_scale if g8_scale in (1, 2, 4, 16, 32, 64) else ini["g8_scale"]

    if norm_mode in ("fast", "extract"):
        sc = 1
    elif eff_scale_hint in (1, 2, 4, 16, 32, 64):
        sc = min(16, eff_scale_hint) if norm_mode == "balanced" else eff_scale_hint
    else:
        if c_sz < 4 * 1024 * 1024:
            allowed_scales = (1,)
        elif norm_mode == "balanced":
            allowed_scales = (16, 4, 2, 1) if c_sz >= 6 * 1024 * 1024 else (4, 2, 1)
        elif norm_mode == "max":
            allowed_scales = (64, 32, 16, 4, 2, 1) if c_sz >= 16 * 1024 * 1024 else (16, 4, 2, 1)
        else:
            allowed_scales = (64, 32, 16, 4, 2, 1)
        sc = 1
        for cand_sc in allowed_scales:
            needed = max_workers * _calc_worker_bytes(cand_sc)
            eff_needed = needed if norm_mode in ("max", "competition") else ((needed * 27) // 20)
            if eff_needed <= safe_ram_budget:
                sc = cand_sc
                break


    # 4. Final hard RAM safety cap on workers (prevents OOM even with manual scale override)
    per_worker_bytes = _calc_worker_bytes(sc)
    safe_worker_cap = max(1, safe_ram_budget // max(1, per_worker_bytes))
    workers = max(1, min(max_workers, safe_worker_cap))


    # 5. G10 requires ~7.4 GB + table + chunk buffer
    g10_required_bytes = (7400 * 1024 * 1024) + per_worker_bytes
    allow_g10 = (norm_mode == "competition") and HAS_COMP_CORE and (avail_ram >= g10_required_bytes)

    return workers, c_sz, sc, allow_g10


def get_hardware_telemetry(
    workers: int,
    mode: str,
    g8_scale: int,
    allow_g10: bool,
    use_vram: bool,
    chunk_size: int = DEFAULT_CHUNK_SIZE,
) -> dict:
    """Returns formatted English RAM, GPU VRAM, CPU Topology, and Pipeline telemetry."""
    norm_mode = normalize_mode_name(mode)
    avail_ram, total_ram = _get_ram_stats_bytes()
    phys_cores, logical_threads, cache_str = _detect_hardware_topology()

    base_mb = 48 if norm_mode == "fast" else (64 if norm_mode == "extract" else (128 if norm_mode == "balanced" else 96))
    if norm_mode in ("fast", "extract"):
        table_mb = 0
    elif norm_mode == "balanced":
        table_mb = {1: 18, 2: 34, 4: 68, 16: 260}.get(g8_scale, 68) if HAS_C99_CORE else 0
    elif norm_mode in ("max", "competition") and HAS_SHARK_CORE:
        table_mb = 96 + (g8_scale * 135)
    else:
        table_mb = {1: 18, 2: 34, 4: 68, 16: 260, 32: 520, 64: 1040}.get(g8_scale, 68)
    chunk_mb = (2 * max(0, chunk_size)) // (1024 * 1024)
    per_worker_mb = base_mb + table_mb + chunk_mb
    ram_budget_mb = (7400 + per_worker_mb) if allow_g10 else (workers * per_worker_mb)

    ram_str = (
        f"~{ram_budget_mb / 1024.0:.2f} GB"
        if ram_budget_mb >= 1024
        else f"~{ram_budget_mb} MB ({workers}x {per_worker_mb} MB)"
    ) + f" | Free: {avail_ram / (1024**3):.1f} / {total_ram / (1024**3):.1f} GB"

    vram_budget_mb = 1075 if (HAS_VRAM_G9 and use_vram) else 0
    if not HAS_VRAM_G9:
        vram_str = "Not available (CPU Mode)"
    elif not use_vram:
        vram_str = "Standby (0 MB active — GPU idle)"
    else:
        try:
            import torch
            free_v, tot_v = torch.cuda.mem_get_info()
            vram_str = (
                f"Active (~{vram_budget_mb} MB / {vram_budget_mb / 1024.0:.2f} GB)"
                f" | Free: {free_v / (1024**3):.1f} / {tot_v / (1024**3):.1f} GB"
            )
        except Exception:
            vram_str = "Active (~1.05 GB)"

    if norm_mode == "fast":
        pipe_str = "MDL G0..G7 (Fast 1D/3D/BWT Integer Gears)"
    elif allow_g10:
        pipe_str = "MDL G0..G8 + G10 + G11 (C99 Neural + Order-12 + Shark)"
    elif norm_mode == "max":
        pipe_str = f"MDL G0..G8 + G11 ({'C99 Native Core' if HAS_C99_CORE else 'Pure-Integer Python'} + Shark)"
    else:
        pipe_str = f"MDL G0..G8 ({'C99 Native Core' if HAS_C99_CORE else 'Pure-Integer Python'} + 3D/BWT)"

    if HAS_B1_VORTEX and norm_mode in ("max", "competition"):
        pipe_str += " + B1 Vortex"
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
    """
    Pure-integer (Z) 0-order & 1st-order coincidence filter across start, middle,
    and end windows to bypass uniform random/encrypted data via G0_RAW.
    """
    n = len(arr)
    if n < 1024:
        return False
    if n <= 32768:
        probe = arr
    else:
        step = (n - 8192) // 3
        probe = np.concatenate((arr[0:8192], arr[step : step + 8192], arr[step * 2 : step * 2 + 8192], arr[-8192:]))
    m = len(probe)
    counts = np.bincount(probe, minlength=256).astype(np.int64)
    coinc0 = int(np.sum(counts * counts))
    if (25600 * coinc0) >= (104 * m * m):
        return False

    diffs = (probe[1:].astype(np.int16) - probe[:-1].astype(np.int16)) & 0xFF
    md = len(diffs)
    d_counts = np.bincount(diffs, minlength=256).astype(np.int64)
    coinc1 = int(np.sum(d_counts * d_counts))
    return (25600 * coinc1) < (104 * md * md)


def _extract_probe_window(chunk: bytes) -> bytes:
    """Extracts a 32-KiB split window (16 KiB start + 16 KiB middle) for fast MDL screening."""
    n = len(chunk)
    if n <= PROBE_HALF_SIZE * 2:
        return chunk
    mid = (n // 2) & ~1023
    return chunk[:PROBE_HALF_SIZE] + chunk[mid : mid + PROBE_HALF_SIZE]


def _classify_split_window(arr: np.ndarray) -> tuple[str, int]:
    """Analyzes start and middle windows separately & combined in 100% Z (§ 1) to route G1..G11 + B1."""
    n = len(arr)
    if n < 256:
        return "MIXED_GENERAL", 1

    half = min(PROBE_HALF_SIZE, n // 2)
    mid = (n // 2) & ~1023
    if mid + half > n:
        mid = max(0, n - half)
    w_start = arr[:half]
    w_mid = arr[mid : mid + half] if n > half * 2 else w_start

    def _analyze_slice(sl: np.ndarray) -> tuple[str, int]:
        m = len(sl)
        is_text_byte = ((sl >= 32) & (sl <= 126)) | (sl == 9) | (sl == 10) | (sl == 13) | (sl >= 128)
        nul_cnt = int(np.count_nonzero(sl == 0))
        text_cnt = int(np.count_nonzero(is_text_byte))

        is_struct_tok = (
            (sl == 60) | (sl == 62) | (sl == 123) | (sl == 125) |
            (sl == 91) | (sl == 93) | (sl == 10) | (sl == 9) |
            (sl == 59) | (sl == 44) | (sl == 61) | (sl == 58)
        )
        tok_cnt = int(np.count_nonzero(is_struct_tok))
        stride = g8_shark_pocket_ai.detect_dominant_stride(sl)

        # Pure integer cross-multiplications (§ 1: nul < 2%, text >= 78%, tok >= 2.5% or text >= 90%)
        if (nul_cnt * 50) < m and (text_cnt * 100) >= (78 * m) and ((tok_cnt * 1000) >= (25 * m) or (text_cnt * 100) >= (90 * m)):
            return "TEXT_MARKUP_TABLE", stride
        if stride > 1:
            return "STRUCTURED_BINARY", stride
        diff_sum = int(np.sum(np.abs(np.diff(sl.astype(np.int32))))) if m > 1 else 0
        if (nul_cnt * 50) >= (9 * m) or (m > 1 and diff_sum < (18 * (m - 1))):
            return "SPATIAL_BITPLANE", 1
        return ("STRUCTURED_BINARY" if (text_cnt * 100) < (55 * m) else "MIXED_GENERAL"), 1

    sig_s, str_s = _analyze_slice(w_start)
    sig_m, str_m = _analyze_slice(w_mid)
    dom_stride = str_s if str_s == str_m else g8_shark_pocket_ai.detect_dominant_stride(
        np.concatenate((w_start, w_mid)) if w_mid is not w_start else w_start
    )

    if sig_s == sig_m:
        return sig_s, dom_stride
    if {sig_s, sig_m} <= {"STRUCTURED_BINARY", "SPATIAL_BITPLANE"}:
        return "STRUCTURED_BINARY", dom_stride
    return "MIXED_GENERAL", dom_stride

def _set_live_gear(active_gear_val, gear_id: int) -> None:
    if active_gear_val is not None:
        try:
            active_gear_val.value = gear_id
        except Exception:
            pass

def compress_single_chunk_mdl(
    chunk: bytes,
    phase_anchor: int,
    mode: str = "balanced",
    g8_scale: int = 4,
    use_vram: bool = False,
    allow_g10: bool = False,
    active_gear_val=None,
    ledger_out: dict | None = None,
) -> tuple[int, bytes]:


    """Routes chunk across G0..G11 + B1_SHARK_VORTEX with Work-Ledger duplicate-pass guard."""
    norm_mode = normalize_mode_name(mode)
    _set_live_gear(active_gear_val, 7 if norm_mode == "fast" else 1)
    arr = np.frombuffer(chunk, dtype=np.uint8)
    best_g, best_p = 0, chunk
    ran_gears = []
    blocked_passes = 0

    def _finish(g_win: int, p_win: bytes) -> tuple[int, bytes]:
        if ledger_out is not None:
            ledger_out["ran"] = ran_gears
            ledger_out["blocked"] = blocked_passes
            ledger_out["winner"] = g_win
            ledger_out["wasted"] = [g for g in ran_gears if g != g_win and g != 0]
        return g_win, p_win

    if is_incompressible_noise(arr):
        if norm_mode != "fast" and len(chunk) >= 256:
            _set_live_gear(active_gear_val, 12)
            ran_gears.append(12)
            try:
                p12 = g12_ezf2_resonator.encode(chunk)
                if len(p12) < len(best_p):
                    return _finish(12, p12)
            except Exception:
                pass
        blocked_passes += 7  # G1..G7 bypassed via noise guard
        _set_live_gear(active_gear_val, 0)
        return _finish(best_g, best_p)

    sig_type, dom_stride = _classify_split_window(arr)

    # 1. Fast C99 Distance & Stride Resonance (G12 first across balanced/max/competition)
    if norm_mode != "fast" and len(chunk) >= 256:
        _set_live_gear(active_gear_val, 12)
        ran_gears.append(12)
        try:
            p12 = g12_ezf2_resonator.encode(chunk)
            if len(p12) < len(best_p):
                best_g, best_p = 12, p12
        except Exception:
            pass

    # Stamp Check 1: if G12 ran on binary data and could not save > 0.5%, keep G0_RAW
    if norm_mode != "fast" and len(chunk) >= 65536 and sig_type != "TEXT_MARKUP_TABLE" and (len(best_p) * 1000) > (len(chunk) * 995):
        blocked_passes += 7
        _set_live_gear(active_gear_val, 0)
        return _finish(0, chunk)

    # Stamp Check 2: in balanced mode, G12 already ran full resonance -> run only ultra-fast G1 fallback, skip G2..G7
    skip_fast_chain = (norm_mode == "balanced" and best_g in (0, 12))
    if skip_fast_chain:
        blocked_passes += 6
        ran_gears.append(1)
        p1 = g1_shark_turbo_zigzag.encode(chunk)
        if len(p1) < len(best_p):
            best_g, best_p = 1, p1

    # 2. Fast integer baseline (G1..G7) filtered by split-window signature
    if not skip_fast_chain:
        ran_gears.append(1)
        p1 = g1_shark_turbo_zigzag.encode(chunk)
        if len(p1) < len(best_p):
            best_g, best_p = 1, p1
        all_fast = {
            2: g2_shark_nibble_transpose.encode,
            3: g3_shark_tetra3d.encode,
            4: g4_shark_bitplane_pascal.encode,
            5: g5_shark_mtf_tetra.encode,
            6: lambda b: g6_shark_wheel8_spiral.encode(b, phase_anchor, 8),
            7: g7_shark_bwt_context.encode,
        }
        if norm_mode == "competition":
            cand_ids = (2, 3, 4, 5, 6, 7)
        elif sig_type == "TEXT_MARKUP_TABLE":
            cand_ids = (7,) if norm_mode == "fast" else (7, 5)
        elif sig_type == "SPATIAL_BITPLANE":
            cand_ids = (3, 4, 5)
        elif sig_type == "STRUCTURED_BINARY":
            cand_ids = (2, 6) if norm_mode == "fast" else (2, 6, 7)
        else:  # MIXED_GENERAL
            cand_ids = (2, 7) if norm_mode == "fast" else (2, 5, 7)

        probe = _extract_probe_window(chunk)
        if len(probe) < len(chunk):
            win_g, win_fn = None, None
            win_len = min(len(probe), len(g1_shark_turbo_zigzag.encode(probe)))
            for g_id in cand_ids:
                _set_live_gear(active_gear_val, g_id)
                fn = all_fast[g_id]
                cl = len(fn(probe))
                if cl < win_len:
                    win_len, win_g, win_fn = cl, g_id, fn
            if win_fn is not None:
                _set_live_gear(active_gear_val, win_g)
                ran_gears.append(win_g)
                full_c = win_fn(chunk)
                if len(full_c) < len(best_p):
                    best_g, best_p = win_g, full_c
        else:
            for g_id in cand_ids:
                _set_live_gear(active_gear_val, g_id)
                ran_gears.append(g_id)
                full_c = all_fast[g_id](chunk)
                if len(full_c) < len(best_p):
                    best_g, best_p = g_id, full_c

    # 3. Heavy Bit-Level Neural Specialists (G12 acts as full-chunk Scout for C99 G8 in balanced)
    ini_mdl = load_global_config()
    bal_fb = ini_mdl.get("balanced_g8_fallback", "off")
    is_elnd_stream = (os.environ.get("EULNO_DIR_STREAM") == "1") or (len(chunk) >= 5 and chunk[:5] == b"ELND\x02")
    bal_escalate = (
        norm_mode == "balanced"
        and (HAS_C99_CORE or len(chunk) <= 262144)
        and ((sig_type == "TEXT_MARKUP_TABLE" and not is_elnd_stream) or bal_fb == "on")
    )

    can_g8 = ((norm_mode in ("max", "competition")) and (HAS_C99_CORE or len(chunk) <= 262144)) or bal_escalate
    can_g11 = (norm_mode in ("max", "competition")) and HAS_SHARK_CORE and (len(chunk) >= 4096)

    g8_eff_scale = (min(4, g8_scale) if norm_mode == "balanced" else min(16, g8_scale)) if g8_scale in (1, 2, 4, 16, 32, 64) else 4
    g11_eff_scale = g8_scale if g8_scale in (1, 2, 4, 8, 16, 32, 64) else 16

    def _run_g8(buf: bytes, sc_override: int | None = None) -> bytes:
        _set_live_gear(active_gear_val, 8)
        ran_gears.append(8)
        try:
            return g8_shark_pocket_ai.encode(buf, table_scale=(sc_override or g8_eff_scale))
        except Exception:
            return buf

    def _run_g11(buf: bytes, sc_override: int | None = None) -> bytes:
        _set_live_gear(active_gear_val, 11)
        ran_gears.append(11)
        os.environ["EULNO_SHARK_QUIET"] = "1"
        try:
            return g11_shark_resonator.encode(buf, table_scale=(sc_override or g11_eff_scale), stride=dom_stride)
        except Exception:
            return buf


    if can_g8 and can_g11:
        if norm_mode == "max":
            # Run primary specialist first; invoke second specialist only on mixed or tough chunks (< 40% saved)
            if sig_type == "TEXT_MARKUP_TABLE":
                p11 = _run_g11(chunk)
                if len(p11) < len(best_p):
                    best_g, best_p = 11, p11
                if (len(best_p) * 5) > (len(chunk) * 3):
                    p8 = _run_g8(chunk)
                    if len(p8) < len(best_p):
                        best_g, best_p = 8, p8
            elif sig_type in ("STRUCTURED_BINARY", "SPATIAL_BITPLANE"):
                p8 = _run_g8(chunk)
                if len(p8) < len(best_p):
                    best_g, best_p = 8, p8
                if (len(best_p) * 5) > (len(chunk) * 3):
                    p11 = _run_g11(chunk)
                    if len(p11) < len(best_p):
                        best_g, best_p = 11, p11
            else:
                p8 = _run_g8(chunk)
                if len(p8) < len(best_p):
                    best_g, best_p = 8, p8
                p11 = _run_g11(chunk)
                if len(p11) < len(best_p):
                    best_g, best_p = 11, p11
        else:  # competition
            p8 = _run_g8(chunk)
            if len(p8) < len(best_p):
                best_g, best_p = 8, p8
            p11 = _run_g11(chunk)
            if len(p11) < len(best_p):
                best_g, best_p = 11, p11
    else:
        if can_g8:
            p8 = _run_g8(chunk)
            if len(p8) < len(best_p):
                best_g, best_p = 8, p8
        if can_g11:
            p11 = _run_g11(chunk)
            if len(p11) < len(best_p):
                best_g, best_p = 11, p11

    # 3. Booster 1 (B1_SHARK_VORTEX): Exclusive to max/competition (self-guards against text)
    if (
        HAS_B1_VORTEX
        and b1_shark_vortex is not None
        and norm_mode in ("max", "competition")
    ):
        try:
            _set_live_gear(active_gear_val, 13)
            ran_gears.append(13)
            p13 = b1_shark_vortex.encode(chunk)
            if len(p13) < len(best_p):
                best_g, best_p = 13, p13
        except Exception:
            pass

    if allow_g10 and HAS_COMP_CORE:
        try:
            _set_live_gear(active_gear_val, 10)
            ran_gears.append(10)
            p10 = g10_shark_log_depth.encode(chunk)
            if len(p10) < len(best_p):
                best_g, best_p = 10, p10
        except Exception:
            pass

    if use_vram and HAS_VRAM_G9 and len(chunk) >= MIN_G9_BYTES and ((len(best_p) * 20) > (len(chunk) * 11)):
        try:
            _set_live_gear(active_gear_val, 9)
            ran_gears.append(9)
            p9 = g9_shark_vram_caravan.encode(chunk)
            if len(p9) < len(best_p):
                best_g, best_p = 9, p9
        except Exception:
            pass

    return _finish(best_g, best_p)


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


def _apply_worker_priority(prio_mode: str) -> None:
    p = (prio_mode or "normal").strip().lower()
    if p == "hardcore":
        p = "high"
    try:
        if sys.platform == "win32":
            k32 = ctypes.windll.kernel32
            h_proc = k32.GetCurrentProcess()
            win_classes = {
                "low": 0x00000040,           # IDLE_PRIORITY_CLASS
                "below_normal": 0x00004000,  # BELOW_NORMAL_PRIORITY_CLASS
                "normal": 0x00000020,        # NORMAL_PRIORITY_CLASS
                "above_normal": 0x00008000,  # ABOVE_NORMAL_PRIORITY_CLASS
                "high": 0x00000080,          # HIGH_PRIORITY_CLASS
            }
            if p in win_classes:
                k32.SetPriorityClass(h_proc, win_classes[p])
        else:
            posix_nice = {"low": 10, "below_normal": 5, "above_normal": -5, "high": -10}
            if p in posix_nice:
                os.nice(posix_nice[p])
    except Exception:
        pass


def _terminate_pool_workers(pool: ProcessPoolExecutor) -> None:
    """Immediately terminates active worker processes on user cancellation."""
    try:
        procs = getattr(pool, "_processes", None)
        if isinstance(procs, dict):
            for proc in list(procs.values()):
                try:
                    if proc.is_alive():
                        proc.terminate()
                except Exception:
                    pass
    except Exception:
        pass
    try:
        pool.shutdown(wait=False, cancel_futures=True)
    except Exception:
        pass

_WORKER_LIVE_GEAR = None

def _init_worker_status(shared_gear_val) -> None:
    global _WORKER_LIVE_GEAR
    _WORKER_LIVE_GEAR = shared_gear_val

def _worker_encode_chunk(task: tuple) -> tuple[int, int, int, bytes, dict]:
    idx, chunk, phase_anchor, mode, g8_scale, prio_mode = task
    _apply_worker_priority(prio_mode)
    ledger = {}
    g_id, comp = compress_single_chunk_mdl(
        chunk, phase_anchor, mode, g8_scale, False, False, active_gear_val=_WORKER_LIVE_GEAR, ledger_out=ledger
    )
    return idx, g_id, len(chunk), comp, ledger

def _worker_decode_chunk(task: tuple) -> tuple[int, int, bytes]:
    idx, g_id, payload, expected_len, phase_anchor, prio_mode = task
    _apply_worker_priority(prio_mode)
    os.environ["EULNO_SHARK_QUIET"] = "1"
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
    active_gear_val=None,
    chunk_plan: list[int] | None = None,
) -> dict:



    """Compresses stream into RFC-compliant 88/152B ELP8 container with strict O(1)-RAM multi-core."""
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

    use_plan = (
        chunk_plan is not None
        and len(chunk_plan) > 0
        and sum(chunk_plan) == orig_len
        and all(1 <= s <= MAX_SAFE_CHUNK_SIZE for s in chunk_plan)
    )
    num_chunks = len(chunk_plan) if use_plan else ((orig_len + c_sz - 1) // c_sz if orig_len > 0 else 0)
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
    ledger_stats = {"blocked": 0, "wasted": 0, "ran_total": 0}
    done_chunks = 0
    done_bytes = 0

    def _report_done(c_orig: int, g_name: str) -> None:
        nonlocal done_chunks, done_bytes
        done_chunks += 1
        done_bytes += c_orig
        if progress_cb is not None:
            progress_cb(done_chunks, num_chunks, done_bytes, orig_len, g_name)

    def _emit_chunk(idx: int, g_id: int, c_orig: int, comp: bytes, report: bool = True) -> None:
        g_name = GANG_NAMES.get(g_id, f"G{g_id}")
        used_modes[g_name] = used_modes.get(g_name, 0) + 1
        frame = struct.pack(">BII", g_id, c_orig, len(comp)) + comp
        if enc_state is not None:
            tag = crypto_secretstream_xchacha20poly1305_TAG_FINAL if idx == num_chunks - 1 else crypto_secretstream_xchacha20poly1305_TAG_MESSAGE
            ct = crypto_secretstream_xchacha20poly1305_push(enc_state, frame, None, tag)
            out_stream.write(struct.pack(">I", len(ct)) + ct)
        else:
            out_stream.write(frame)
        if report:
            _report_done(c_orig, g_name)
    if workers <= 1 or num_chunks <= 1 or allow_g10:
        for idx in range(num_chunks):
            if cancel_event is not None and cancel_event.is_set():
                raise InterruptedError("Operation cancelled by user.")
            read_sz = chunk_plan[idx] if use_plan else c_sz
            chunk = in_stream.read(read_sz)
            c_led = {}
            g_id, comp = compress_single_chunk_mdl(
                chunk, (s0 + idx) % 8, norm_mode, resolved_sc, use_vram, allow_g10,
                active_gear_val=active_gear_val, ledger_out=c_led
            )
            ledger_stats["blocked"] += c_led.get("blocked", 0)
            ledger_stats["wasted"] += len(c_led.get("wasted", []))
            ledger_stats["ran_total"] += len(c_led.get("ran", []))
            _emit_chunk(idx, g_id, len(chunk), comp, report=True)
    else:
        max_in_flight = workers + 2
        next_submit = next_write = 0
        in_flight, ready = {}, {}
        prio_mode = ini_cfg.get("worker_priority", "normal")
        pool = ProcessPoolExecutor(max_workers=workers, initializer=_init_worker_status, initargs=(active_gear_val,))

        try:
            while next_write < num_chunks:
                if cancel_event is not None and cancel_event.is_set():
                    raise InterruptedError("Operation cancelled by user.")
                # Strict O(1) RAM backpressure: cap total (in_flight + ready) buffers (§ 4)
                while next_submit < num_chunks and (len(in_flight) + len(ready)) < max_in_flight:
                    read_sz = chunk_plan[next_submit] if use_plan else c_sz
                    chunk = in_stream.read(read_sz)
                    fut = pool.submit(
                        _worker_encode_chunk,
                        (next_submit, chunk, (s0 + next_submit) % 8, norm_mode, resolved_sc, prio_mode),
                    )
                    in_flight[fut] = (next_submit, chunk)
                    next_submit += 1
                done_futs, _ = wait(in_flight.keys(), timeout=0.25, return_when=FIRST_COMPLETED)
                if not done_futs:
                    continue
                for df in done_futs:
                    r_idx, r_chunk = in_flight.pop(df)
                    _, g_id, c_orig, comp, c_led = df.result()
                    ledger_stats["blocked"] += c_led.get("blocked", 0)
                    ledger_stats["wasted"] += len(c_led.get("wasted", []))
                    ledger_stats["ran_total"] += len(c_led.get("ran", []))
                    if use_vram and HAS_VRAM_G9 and len(r_chunk) >= MIN_G9_BYTES and ((len(comp) * 20) > (c_orig * 11)):
                        _set_live_gear(active_gear_val, 9)
                        p9 = g9_shark_vram_caravan.encode(r_chunk)
                        if len(p9) < len(comp):
                            g_id, comp = 9, p9
                    ready[r_idx] = (g_id, c_orig, comp)
                    _report_done(c_orig, GANG_NAMES.get(g_id, f"G{g_id}"))
                while next_write in ready:
                    g_id, c_orig, comp = ready.pop(next_write)
                    _emit_chunk(next_write, g_id, c_orig, comp, report=False)
                    next_write += 1
        except BaseException:
            _terminate_pool_workers(pool)
            raise
        else:
            pool.shutdown(wait=True)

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
        "ledger": ledger_stats,
    }

def _read_exact_stream(stream, size: int) -> bytes:
    buf = stream.read(size)
    if len(buf) != size:
        raise ValueError("Unexpected EOF / truncated ELP8 stream.")
    return buf


def _pull_encrypted_frame(in_stream, dec_state, aad: bytes | None, expected_tag: int) -> bytes:
    (enc_len,) = struct.unpack(">I", _read_exact_stream(in_stream, 4))
    if enc_len < crypto_secretstream_xchacha20poly1305_ABYTES or enc_len > (256 * 1024 * 1024) + 262144:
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
    """Decompresses RFC 88/152B ELP8 stream using strict O(1)-RAM multi-core worker pool."""
    full_hdr = _read_exact_stream(in_stream, ELP8_FULL_HDR_LEN)
    base_hdr = full_hdr[:ELP8_BASE_HDR_LEN]
    hdr_anchor = full_hdr[ELP8_BASE_HDR_LEN:]
    magic, ver, flags, mod_val, hash_id, orig_len, payload_len = struct.unpack(ELP8_BASE_HDR_FMT, base_hdr)

    if magic != ELP8_MAGIC:
        raise ValueError(
            "Not a valid ELP8 archive (missing ELP8 signature). "
            "Did you forget the '.elp8' file extension?"
        )
    if ver != ELP8_VERSION or mod_val != 8 or hash_id != 2:
        raise ValueError("Corrupted or unsupported RFC ELP8 container header.")
    if (flags & FLAG_AUTH_HMAC) and not auth_key:
        raise ValueError("Archive requires --key-file for HMAC-SHA512 verification.")
    if (flags & FLAG_ENCRYPTED) and not password:
        raise ValueError("Archive is encrypted and requires a password.")

    if flags & FLAG_AUTH_HMAC:
        sig = _read_exact_stream(in_stream, 64)
        if not hmac.compare_digest(sig, hmac.new(auth_key, full_hdr, hashlib.sha512).digest()):
            raise ValueError("HMAC-SHA512 authentication failed (invalid key or tampered header).")

    is_seekable = hasattr(in_stream, "tell") and hasattr(in_stream, "seekable") and in_stream.seekable()
    payload_start_pos = in_stream.tell() if is_seekable else 0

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
    ini_cfg = load_global_config()
    _apply_worker_priority(ini_cfg.get("worker_priority", "normal"))
    avail_b, _ = _get_ram_stats_bytes()
    phys_cores, _, _ = _detect_hardware_topology()
    if single_core:
        workers = 1
    else:
        max_w = min(phys_cores, ini_cfg["max_cores"]) if ini_cfg["max_cores"] is not None else phys_cores
        if sys.platform == "win32":
            max_w = min(60, max_w)
        est_chunk = max(4 * 1024 * 1024, orig_len // max(1, num_chunks)) if num_chunks > 0 else DEFAULT_CHUNK_SIZE
        table_guard_b = (1700 * 1024 * 1024) if est_chunk >= (16 * 1024 * 1024) else (256 * 1024 * 1024)
        per_thread_b = max(32 * 1024 * 1024, (3 * est_chunk) + table_guard_b)
        ram_cap_w = max(1, ((avail_b * 3) // 4) // per_thread_b)
        workers = max(1, min(max_w, num_chunks, ram_cap_w))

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
            max_f = (256 * 1024 * 1024) if g_id == 12 else MAX_SAFE_CHUNK_SIZE
            if c_orig == 0 or c_orig > max_f or 9 + c_comp != len(frame):
                raise ValueError("Invalid decrypted chunk frame dimensions.")
            return g_id, c_orig, frame[9:]
        g_id, c_orig, c_comp = struct.unpack(">BII", _read_exact_stream(in_stream, 9))
        max_f = (256 * 1024 * 1024) if g_id == 12 else MAX_SAFE_CHUNK_SIZE
        if c_orig == 0 or c_orig > max_f or c_comp > max_f + 262144:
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

    def _decode_one_thread(idx: int, g_id: int, pay: bytes, c_orig: int, anchor: int) -> tuple[int, int, bytes]:
        plain = decode_gear_payload(g_id, pay, c_orig, phase_anchor=anchor, modulus=mod_val)
        return idx, g_id, plain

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
        pool = ThreadPoolExecutor(max_workers=workers)
        try:
            while next_write < num_chunks:
                if cancel_event is not None and cancel_event.is_set():
                    raise InterruptedError("Operation cancelled by user.")
                # Strict O(1) RAM backpressure: cap total (in_flight + ready) buffers (§ 4)
                while next_read < num_chunks and (len(in_flight) + len(ready)) < max_in_flight:
                    g_id, c_orig, pay = _read_next_frame(next_read)
                    fut = pool.submit(
                        _decode_one_thread,
                        next_read, g_id, pay, c_orig, (s0 + next_read) % mod_val,
                    )
                    in_flight[fut] = next_read
                    next_read += 1
                done_futs, _ = wait(in_flight.keys(), timeout=0.25, return_when=FIRST_COMPLETED)
                if not done_futs:
                    continue
                for df in done_futs:
                    in_flight.pop(df)
                    r_idx, g_id, plain = df.result()
                    ready[r_idx] = (g_id, plain)
                while next_write in ready:
                    g_id, plain = ready.pop(next_write)
                    _commit_plain(next_write, g_id, plain)
                    next_write += 1
        except BaseException:
            pool.shutdown(wait=False, cancel_futures=True)
            raise
        else:
            pool.shutdown(wait=True)

    # Verify payload_len framing invariant (§ 6)
    if is_seekable:
        actual_payload_bytes = in_stream.tell() - payload_start_pos
        if actual_payload_bytes != payload_len:
            raise ValueError("Container payload_len mismatch (trailing or truncated stream).")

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


