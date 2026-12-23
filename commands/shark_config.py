# ==============================================================================
# FILE:         commands/shark_config.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     EULNO
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       v2.1.0 Central Policy Tables, SBW2 Governance & CLI String Index
# VERSION:      v2.1.0-beta
# DATE:         2026-12-23 06:25
#
# DESCRIPTION:  Single source of truth for enshark v2.1.0-beta operating modes (fast,
#               balanced, max, competition), canonical models/ governance & single
#               official SBW2 SHA-512 release anchor, the 6 symmetric CORE_* stream
#               classes, hardware RAM footprints, INI loader, and CLI string index.
# ==============================================================================

from __future__ import annotations

import configparser
import hashlib
import os


class SharkUserError(Exception):
    """Expected user, validation, or container error (suppressed traceback without --debug)."""


MODELS_DIR_NAME: str = "models"
OFFICIAL_SBW2_BRAIN_SHA512: str = (
    "e221e08eedee92e962db7fa025361b2bc3a5396dfff0b33af7dc33aee8309ac8"
    "72b49e4c2397929e1d97775cf6aa8cd9409441d4c8b0268e5b5570a19af0955f"
)

def resolve_and_verify_brain_model(
    fp16: str, allow_unverified: bool = False
) -> tuple[str, str, bool] | None:
    """Resolves canonical <root>/models/shark_brain_<FP16>.bin with symlink/traversal & SHA-512 guard."""
    if not fp16 or len(fp16) != 16 or not all(c in "0123456789abcdef" for c in fp16):
        raise SharkUserError(f"Invalid architecture fingerprint: {fp16!r}")
    root_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    models_dir = os.path.join(root_dir, MODELS_DIR_NAME)
    if os.path.islink(models_dir):
        raise SharkUserError("Symlink rejected for canonical models/ directory.")
    models_real = os.path.realpath(models_dir)
    cand_path = os.path.join(models_dir, f"shark_brain_{fp16}.bin")
    if os.path.islink(cand_path):
        raise SharkUserError(f"Symlink rejected for brain model: {cand_path}")
    canon_path = os.path.realpath(cand_path)
    if os.path.dirname(canon_path) != models_real or not os.path.isfile(canon_path):
        return None
    with open(canon_path, "rb") as bf:
        actual_sha = hashlib.sha512(bf.read()).hexdigest().lower()
    official_ref = OFFICIAL_SBW2_BRAIN_SHA512.strip().lower()
    is_official = bool(official_ref) and (actual_sha == official_ref)
    if not is_official and not allow_unverified:
        return None
    return canon_path, actual_sha, is_official


VALID_MODES: tuple[str, ...] = ("fast", "balanced", "max", "competition")
SHARK_CLI_BANNER: str = "enshark (.elp8) v2.1.0-beta — Pure-Integer 3D-Tetrahedron Pyramid Compression & Vault"


def normalize_mode_name(mode: str | None) -> str:
    """Normalizes mode names to canonical v2.1.0-beta operating profiles."""

    m = (mode or "balanced").strip().lower()
    if m == "turbo":
        return "fast"
    return m if m in VALID_MODES else "balanced"

MODE_AUTONOMY_BUDGETS: dict[str, dict[str, int]] = {
    "fast": {
        "max_depth": 4,            # Maximal 4 Stockwerke (D = 0..3)
        "enc_latency_weight": 260, # Starke Latenz-Wertung -> KI bevorzugt schnelles Werkzeug
        "dec_latency_weight": 140,
        "min_step_gain_bytes": 8,  # Früher MDL-Stopp bei < 8 B Restgewinn
    },
    "balanced": {
        "max_depth": 8,            # Maximal 8 Stockwerke (D = 0..7)
        "enc_latency_weight": 18,  # Ausgeglichene Bewertung -> KI wägt Zeit vs. Ersparnis ab
        "dec_latency_weight": 16,
        "min_step_gain_bytes": 2,  # Ausgewogener MDL-Stopp bei < 2 B Restgewinn
    },
    "max": {
        "max_depth": 16,           # Volle 16 Stockwerke (D = 0..15)
        "enc_latency_weight": 4,   # Minimale Latenz-Strafe -> KI gibt alles (inkl. LDR22/RANS64)
        "dec_latency_weight": 6,
        "min_step_gain_bytes": 2,  # Maximaler MDL-Ausbau bis >= 2 B Netto-Gewinn
    },
    "competition": {
        "max_depth": 16,           # Volle 16 Stockwerke (D = 0..15)
        "enc_latency_weight": 0,   # 0 Latenz-Strafe -> 100 % Fokus auf kleinste Byte-Größe
        "dec_latency_weight": 0,
        "min_step_gain_bytes": 1,  # Jedes einzelne eingesparte Netto-Byte zählt
    },
}

ENGINE_POLICY: dict = {
    "default_chunk_mb": 16,
    "max_safe_chunk_mb": 128,
    "modes": {
        "fast":        {"chunk_mb": 8,  "rans_scale": 16, "single_core_only": False, "max_pipeline_depth": MODE_AUTONOMY_BUDGETS["fast"]["max_depth"],        "use_b2": False},
        "balanced":    {"chunk_mb": 16, "rans_scale": 16, "single_core_only": False, "max_pipeline_depth": MODE_AUTONOMY_BUDGETS["balanced"]["max_depth"],    "use_b2": True},
        "max":         {"chunk_mb": 32, "rans_scale": 64, "single_core_only": False, "max_pipeline_depth": MODE_AUTONOMY_BUDGETS["max"]["max_depth"],         "use_b2": True},
        "competition": {"chunk_mb": 64, "rans_scale": 64, "single_core_only": True,  "max_pipeline_depth": MODE_AUTONOMY_BUDGETS["competition"]["max_depth"], "use_b2": True},
    },
}


def get_mode_profile(mode: str | None) -> dict:
    """Returns the canonical central profile dictionary for the requested mode."""
    return ENGINE_POLICY["modes"][normalize_mode_name(mode)]


def get_mode_autonomy_budget(mode: str | None) -> dict[str, int]:
    """Returns the canonical central depth & Q10 utility budget for the requested mode."""
    return MODE_AUTONOMY_BUDGETS[normalize_mode_name(mode)]

SYMMETRIC_CORE_CLASS_NAMES: dict[int, str] = {
    0: "CORE_00_RAW_ENTROPY",
    1: "CORE_01_TEXT",
    2: "CORE_02_BINARY",
    3: "CORE_03_TENSOR",
    4: "CORE_04_STRUCT",
    5: "CORE_05_MIXDATA",
}

CORE_DESCRIPTIONS: dict[str, str] = {
    "CORE_00_RAW_ENTROPY": "Shannon-Incompressible Identity Pass-Through (0-Byte Overhead Bypass)",
    "CORE_01_TEXT":        "Symbolic Text/Markup Ring Transform + Context-rANS Collector",
    "CORE_02_BINARY":      "Executable/Binary Stride & Offset Transform + Pyramid-LZ Collector",
    "CORE_03_TENSOR":      "Simplex/Tetrahedron/Bitplane Geometry Transform + Entropy Collector",
    "CORE_04_STRUCT":      "Helix-Cylinder/Nibble/ZigZag Structure Transform + Entropy Collector",
    "CORE_05_MIXDATA":     "Adaptive 32-KiB L1 Cache-Blocked Multi-Operator Pipeline + Collector",
    "B2_HOLO_DEDUP":       "Macro-Stream Bi-Directional Deduplicator (PYR3)",
}

MEMORY_POLICY: dict = {
    "runtime_log_name": "shark_runtime.log",
    "memory_log_name": "shark_memory.log",
    "os_free_reserve_pct": 15,
    "office_16gb_threshold_gb": 18,
    "worker_process_base_mb": 220,
    "min_chunk_mb": 4,
    "max_chunk_mb": 128,
    "acquire_timeout_sec": 600.0,
    "poll_interval_sec": 0.02,
}

CORE_RAM_PROFILES: dict[int, dict] = {
    0: {"name": "CORE_00_RAW_ENTROPY", "base_mb": 32,  "chunk_mult": 2},
    1: {"name": "CORE_01_TEXT",        "base_mb": 320, "chunk_mult": 3},
    2: {"name": "CORE_02_BINARY",      "base_mb": 140, "chunk_mult": 3},
    3: {"name": "CORE_03_TENSOR",      "base_mb": 240, "chunk_mult": 3},
    4: {"name": "CORE_04_STRUCT",      "base_mb": 240, "chunk_mult": 3},
    5: {"name": "CORE_05_MIXDATA",     "base_mb": 340, "chunk_mult": 4},
}

EXTRACT_CORE_RAM_PROFILES: dict[int, dict] = {
    0: {"name": "CORE_00_RAW_ENTROPY", "base_mb": 16,  "chunk_mult": 2},
    1: {"name": "CORE_01_TEXT",        "base_mb": 180, "chunk_mult": 2},
    2: {"name": "CORE_02_BINARY",      "base_mb": 72,  "chunk_mult": 2},
    3: {"name": "CORE_03_TENSOR",      "base_mb": 140, "chunk_mult": 2},
    4: {"name": "CORE_04_STRUCT",      "base_mb": 140, "chunk_mult": 2},
    5: {"name": "CORE_05_MIXDATA",     "base_mb": 190, "chunk_mult": 2},
}

CORE_SCALE_BONUS_MB: dict[int, dict[int, int]] = {
    1: {1: 40, 2: 80, 4: 160, 16: 340, 32: 460, 64: 620},
    5: {1: 40, 2: 80, 4: 160, 16: 340, 32: 460, 64: 620},
}

SCOUT_B2_CONFIG: dict = {
    "enabled": True,
    "min_stream_bytes": 16 * 1024 * 1024,
    "min_node_bytes": 4096,
    "max_node_bytes": 262144,
    "anchor_mask": 0x0FFF,
    "local_horizon_bytes": 4096,
    "scan_block_bytes": 16 * 1024 * 1024,
    "max_atlas_entries": 12582912,
    "atlas_table_slots": 16777216,
    "min_net_gain_permille": 25,
    "stream_magic": b"PYR3",
}

ANCHOR_DIFF_POLICY: dict = {
    "enabled": True,
    "min_file_bytes": 8 * 1024 * 1024,
    "max_file_bytes": 512 * 1024 * 1024,
    "cdc_mask": 0x1FFF,
    "min_copy_bytes": 16384,
    "min_net_saved_bytes": 1 * 1024 * 1024,
    "min_net_saved_pct": 5,
    "max_sources": 32,
}

PE_BCJ_POLICY: dict = {
    "enabled": True,
    "min_file_bytes": 4096,
    "max_file_bytes": 256 * 1024 * 1024,
    "max_audit_samples_per_run": 0,
}

TELEMETRY_POLICY: dict = {
    "refresh_interval_sec": 0.5,
    "inflight_cap_ratio": 0.92,
    "mode_mbps_per_core": {
        "fast": 16.0,
        "balanced": 4.5,
        "max": 3.5,
        "competition": 1.2,
        "extract": 22.0,
    },
    "core_mbps_per_core": {
        "CORE_00_RAW_ENTROPY": 150.0,
        "CORE_01_TEXT": 1.2,
        "CORE_02_BINARY": 16.0,
        "CORE_03_TENSOR": 6.0,
        "CORE_04_STRUCT": 8.0,
        "CORE_05_MIXDATA": 4.0,
        "B2_HOLO_DEDUP": 35.0,
        "Prepare Files": 50.0,
        "Restore Files": 75.0,
    },
}

DEFAULT_CONFIG_INI: str = (
    "[GENERAL]\ndefault_mode = balanced\nbsi_password_policy = true\n"
    "[HARDWARE]\nphysical_cores = auto\nram_gb = auto\nmax_cores = auto\n"
    "[ENGINE]\nrans_scale = auto\nmin_chunk_mb = 4\ndisk_safety_buffer_mb = 64\nworker_priority = normal\n"
)


def load_global_config(hw_hash: str = "") -> dict:
    """Reads shark_config.ini from the commands directory with portable USB hardware reset."""
    ini_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "shark_config.ini")
    if not os.path.isfile(ini_path):
        try:
            with open(ini_path, "w", encoding="utf-8") as f:
                f.write(DEFAULT_CONFIG_INI)
        except OSError:
            pass
    cfg = configparser.ConfigParser()
    try:
        cfg.read(ini_path, encoding="utf-8")
    except (configparser.Error, OSError):
        pass
    saved_hw = cfg.get("HARDWARE", "hw_fingerprint", fallback="").strip()
    hw_changed = bool(hw_hash and saved_hw and saved_hw != hw_hash)
    if hw_hash and saved_hw != hw_hash:
        try:
            if not cfg.has_section("HARDWARE"):
                cfg.add_section("HARDWARE")
            cfg.set("HARDWARE", "hw_fingerprint", hw_hash)
            if hw_changed:
                cfg.set("HARDWARE", "physical_cores", "auto")
                cfg.set("HARDWARE", "ram_gb", "auto")
                cfg.set("HARDWARE", "max_cores", "auto")
            with open(ini_path, "w", encoding="utf-8") as f:
                cfg.write(f)
        except OSError:
            pass

    def _opt_int(sec: str, key: str, lo: int, hi: int) -> int | None:
        raw = cfg.get(sec, key, fallback="auto").strip().lower()
        if raw.isdigit():
            v = int(raw)
            if lo <= v <= hi:
                return v
        return None

    raw_prio = cfg.get("ENGINE", "worker_priority", fallback="normal").strip().lower()
    if raw_prio == "hardcore":
        raw_prio = "high"
    raw_scale = _opt_int("ENGINE", "rans_scale", 1, 64)
    return {
        "default_mode": normalize_mode_name(cfg.get("GENERAL", "default_mode", fallback="balanced")),
        "bsi_password_policy": cfg.get("GENERAL", "bsi_password_policy", fallback="true").strip().lower() not in ("0", "false", "no", "off"),
        "physical_cores": None if hw_changed else _opt_int("HARDWARE", "physical_cores", 1, 256),
        "ram_gb": None if hw_changed else _opt_int("HARDWARE", "ram_gb", 2, 4096),
        "max_cores": None if hw_changed else _opt_int("HARDWARE", "max_cores", 1, 256),
        "rans_scale": raw_scale,
        "min_chunk_mb": max(1, min(64, _opt_int("ENGINE", "min_chunk_mb", 1, 64) or 4)),
        "disk_safety_buffer_mb": max(16, min(4096, _opt_int("ENGINE", "disk_safety_buffer_mb", 16, 4096) or 64)),
        "worker_priority": raw_prio if raw_prio in ("low", "below_normal", "normal", "above_normal", "high") else "normal",
    }

# ==============================================================================
# IMMUTABLE INDEXED CLI STRING REGISTRY (0..N per Program Phase, Max 76 Columns)
# ==============================================================================
CLI_MAX_LINE_WIDTH: int = 78

CLI_STRINGS: dict[str, tuple[str, ...]] = {
    "PHASE_HEADER": (
        "==============================================================================",  # [0]
        " enshark v2.1.0-beta (.elp8) | License: GNU AGPLv3 / Commercial Enterprise",    # [1]
        " Timestamp         : {0}",                                                      # [2]
        " Task              : {0}",                                                      # [3]
        " Engine/Cores      : {0}",                                                      # [4]
        " CPU Cache         : {0}",                                                      # [5]
        " AI-Binary         : {0}",                                                      # [6]
        " Memory Pool       : {0}",                                                      # [7]
        " Source            : {0}",                                                      # [8]
        " Output            : {0}",                                                      # [9]
        " Current File      : {0}",                                                      # [10]
        " Engine Kernels    : {0}",                                                      # [11]
        " AI Cortex         : {0}",                                                      # [12]
    ),
    "PHASE_SELFTEST": (
        " [1/6] Native Engine (AVX-Safe x86-64 Kernel | 6 Collectors)          : PASS",  # [0]
        " [2/6] RFC 88B Container & SHA-512 Integrity Anchor                   : PASS",  # [1]
        " [3/6] Vault AEAD (Argon2id + XChaCha20-Poly1305)                     : PASS",  # [2]
        " [4/6] Zero-Byte Atomic Stream Invariant (0 B -> 0 B)                 : PASS",  # [3]
        " [5/6] Directory Bundler (ENSH v1 + Dedup + EZIP, 5 entries)          : PASS",  # [4]
        " [6/6] AI Binary (SBW2 v4 | FP={0} | IQ={1:<3})             : PASS",            # [5]
    ),
    "PHASE_SUMMARY": (
        " Status            : {0}",                                                      # [0]
        " Original size     : {0:,} Bytes",                                              # [1]
        " ELP8 size         : {0:,} Bytes ({1:.2f}% | Saved: {2:+.2f}%)",                # [2]
        " Total time        : {0:.2f} s ({1:.2f} MB/s)",                                 # [3]
        " AI Brain Cortex   : {0}",                                                      # [4]
        " Wheel-8 Anchor    : S0 = Sector {0} | Chunks: {1} | SHA-512 Verified",         # [5]
    ),
    "PHASE_VERIFY": (
        " [1/5] RFC 88B Container & Big-Endian Framing     : PASS",                      # [0]
        " [2/5] Vault & Cryptographic Integrity            : PASS ({0})",                # [1]
        " [3/5] {0:<42} : PASS",                                                         # [2]
        " [4/5] Boundary & Size Invariant                  : PASS ({0:,} B | 0B)",       # [3]
        " [5/5] {0:<42} : PASS",                                                         # [4]
    ),
}


def render_cli_line(phase: str, index: int, *args: object) -> str:
    """Renders a fixed-index CLI string and enforces the 76-column right-edge guard."""
    tpl = CLI_STRINGS[phase][index]
    line = tpl.format(*args) if args else tpl
    if len(line) > CLI_MAX_LINE_WIDTH:
        return line[: CLI_MAX_LINE_WIDTH - 2] + ".."
    return line


