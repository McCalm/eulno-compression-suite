# ==============================================================================
# FILE:         eulno_shark_gears/__init__.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       Central Gear Registry (G0..G12 + B1_SHARK_VORTEX) & Unified Dispatch
# PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.3.3-beta (G12_EZF2_RESONATOR)
# DATE:         2026-12-08 00:50
#
# DESCRIPTION:  Centralizes all 13 modular compression gears (G0..G12) plus the
#               optional B1_SHARK_VORTEX booster (ID 13) in a clean dispatch
#               registry so every module remains independently testable and
#               100% backward-compatible during extraction.
# ==============================================================================

from .rans_codec import MAX_SAFE_CHUNK_SIZE
from . import g1_shark_turbo_zigzag
from . import g2_shark_nibble_transpose
from . import g3_shark_tetra3d
from . import g4_shark_bitplane_pascal
from . import g5_shark_mtf_tetra
from . import g6_shark_wheel8_spiral
from . import g7_shark_bwt_context
from . import g8_shark_pocket_ai
from . import g9_shark_vram_caravan
from . import g10_shark_log_depth
from . import g11_shark_resonator
from . import g12_ezf2_resonator


try:
    from . import b1_shark_vortex
    HAS_B1_VORTEX = True
except ImportError:
    b1_shark_vortex = None
    HAS_B1_VORTEX = False

GANG_NAMES = {
    0: "G0_RAW",
    1: "G1_TURBO_ZIGZAG",
    2: "G2_NIBBLE_TRANSPOSE",
    3: "G3_TETRA3D",
    4: "G4_BITPLANE_PASCAL",
    5: "G5_MTF_TETRA",
    6: "G6_WHEEL8_SPIRAL",
    7: "G7_BWT_CONTEXT",
    8: "G8_POCKET_AI_V63",
    9: "G9_VRAM_CARAVAN",
    10: "G10_LOG_DEPTH_COMP",
    11: "G11_SHARK_RESONATOR",
    12: "G12_EZF2_RESONATOR",
    13: "B1_SHARK_VORTEX",
}


HAS_C99_CORE = g8_shark_pocket_ai.HAS_C99_CORE
HAS_COMP_CORE = g10_shark_log_depth.HAS_COMP_CORE
HAS_SHARK_CORE = g11_shark_resonator.HAS_SHARK_CORE
HAS_VRAM_G9 = g9_shark_vram_caravan.HAS_VRAM_G9
MIN_G9_BYTES = g9_shark_vram_caravan.MIN_G9_BYTES


def decode_gear_payload(
    g_id: int,
    payload: bytes,
    expected_len: int,
    phase_anchor: int = 0,
    modulus: int = 8,
    force_python: bool = False,
) -> bytes:

    """Dispatches any Gear/Booster ID (0..13, plus legacy alias 14) to its decoder."""
    if expected_len > MAX_SAFE_CHUNK_SIZE or len(payload) > MAX_SAFE_CHUNK_SIZE + 262144:
        raise ValueError("Chunk exceeds MAX_SAFE_CHUNK_SIZE (64 MiB).")
    if g_id == 0:
        if len(payload) != expected_len:
            raise ValueError("G0_RAW length mismatch.")
        return payload
    if g_id == 1:
        return g1_shark_turbo_zigzag.decode(payload, expected_len)
    if g_id == 2:
        return g2_shark_nibble_transpose.decode(payload, expected_len)
    if g_id == 3:
        return g3_shark_tetra3d.decode(payload, expected_len)
    if g_id == 4:
        return g4_shark_bitplane_pascal.decode(payload, expected_len)
    if g_id == 5:
        return g5_shark_mtf_tetra.decode(payload, expected_len)
    if g_id == 6:
        return g6_shark_wheel8_spiral.decode(payload, expected_len, phase_anchor, modulus)
    if g_id == 7:
        return g7_shark_bwt_context.decode(payload, expected_len)
    if g_id == 8:
        return g8_shark_pocket_ai.decode(payload, expected_len, force_python=force_python)
    if g_id == 9:
        return g9_shark_vram_caravan.decode(payload, expected_len)
    if g_id in (10, 14):
        return g10_shark_log_depth.decode(payload, expected_len, force_python=force_python)
    if g_id == 11:
        return g11_shark_resonator.decode(payload, expected_len)
    if g_id == 12:
        return g12_ezf2_resonator.decode(payload, expected_len)
    if g_id == 13:
        if not HAS_B1_VORTEX or b1_shark_vortex is None:
            raise ValueError("B1_SHARK_VORTEX module not installed for booster ID 13.")
        return b1_shark_vortex.decode(payload, expected_len)
    raise ValueError(f"Unsupported EULNO gear ID: {g_id}")
