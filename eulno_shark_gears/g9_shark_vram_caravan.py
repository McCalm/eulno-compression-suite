# ==============================================================================
# FILE:         eulno_gears/g9_shark_vram_caravan.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       Gear 9 (G9_VRAM_CARAVAN) - GPU VRAM Big-Memory Lockstep Caravan
# PROJECT:      EULNO (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.2.1 (CLEAN_MODULAR)
# DATE:         2026-11-28 21:15
#
# DESCRIPTION:  Modular adapter for the deterministic, race-free 1,024-lane GPU
#               VRAM context mixer (eulno_vram_bigmem_lab.py). Activated only for
#               blocks >= 8 MiB when explicitly requested via --use-vram.
# ==============================================================================

GEAR_ID = 9
GEAR_NAME = "G9_VRAM_CARAVAN"

try:
    from eulno_vram_bigmem_lab import (
        HAS_CUDA,
        MIN_G9_BYTES,
        g9_vram_encode,
        g9_vram_decode,
    )
    HAS_VRAM_G9 = bool(HAS_CUDA)
except Exception:
    HAS_VRAM_G9 = False
    MIN_G9_BYTES = 8 * 1024 * 1024
    g9_vram_encode = None
    g9_vram_decode = None


def encode(chunk: bytes) -> bytes:
    """Encodes a >= 8 MiB chunk using the race-free GPU VRAM caravan."""
    if not HAS_VRAM_G9 or g9_vram_encode is None:
        raise RuntimeError("CUDA GPU and eulno_vram_bigmem_lab.py required for G9.")
    if len(chunk) < MIN_G9_BYTES:
        raise ValueError(f"G9_VRAM_CARAVAN requires chunk >= {MIN_G9_BYTES} bytes.")
    return g9_vram_encode(chunk)


def decode(blob: bytes, expected_len: int) -> bytes:
    """Decodes a Gear 9 VRAM caravan payload and verifies byte length."""
    if not HAS_VRAM_G9 or g9_vram_decode is None:
        raise RuntimeError("CUDA GPU and eulno_vram_bigmem_lab.py required to decode G9.")
    plain = g9_vram_decode(blob)
    if len(plain) != expected_len:
        raise ValueError("G9_VRAM_CARAVAN decoded length mismatch.")
    return plain
