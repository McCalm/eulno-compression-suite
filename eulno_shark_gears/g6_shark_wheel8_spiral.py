# ==============================================================================
# FILE:         eulno_gears/g6_shark_wheel8_spiral.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       Gear 6 (G6_WHEEL8_SPIRAL) - RFC Counter-Rotating Wheel-8 Geometry
# PROJECT:      EULNO (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.2.4 (CLEAN_MODULAR)
# DATE:         2026-11-28 23:10
#
# DESCRIPTION:  Implements the RFC draft-heilos-eulno-elp8-00 Section 4 counter-
#               rotating modulo-M wheel geometry with inward-mirror stream
#               bisection, phase anchor S_i = (S_0 + i) mod M, and rANS-256.
# ==============================================================================

import numpy as np
from .rans_codec import rans256_encode, rans256_decode

GEAR_ID = 6
GEAR_NAME = "G6_WHEEL8_SPIRAL"


def encode(chunk: bytes, phase_anchor: int, modulus: int = 8) -> bytes:
    """Applies counter-rotating wheel phase XOR with inward-mirror bisection."""
    n = len(chunk)
    if n == 0:
        return b""
    arr = np.frombuffer(chunk, dtype=np.uint8)
    mid = n // 2
    step = max(1, 255 // max(1, modulus))
    idx_l = (((phase_anchor + np.arange(mid, dtype=np.int64)) % modulus) * step).astype(np.uint8)
    idx_r = (((phase_anchor - np.arange(n - mid, dtype=np.int64)) % modulus) * step).astype(np.uint8)
    transformed = np.concatenate((arr[:mid] ^ idx_l, arr[mid:][::-1] ^ idx_r))
    return rans256_encode(transformed.tobytes())


def decode(blob: bytes, expected_len: int, phase_anchor: int, modulus: int = 8) -> bytes:
    """Reverses counter-rotating wheel phase XOR and inward-mirror bisection."""
    if expected_len == 0:
        if len(blob) != 0:
            raise ValueError("Trailing bytes in empty G6 stream.")
        return b""
    raw = rans256_decode(blob)
    if len(raw) != expected_len:
        raise ValueError("G6_WHEEL8_SPIRAL length mismatch.")
    arr = np.frombuffer(raw, dtype=np.uint8)
    mid = expected_len // 2
    step = max(1, 255 // max(1, modulus))
    idx_l = (((phase_anchor + np.arange(mid, dtype=np.int64)) % modulus) * step).astype(np.uint8)
    idx_r = (((phase_anchor - np.arange(expected_len - mid, dtype=np.int64)) % modulus) * step).astype(np.uint8)
    return np.concatenate((arr[:mid] ^ idx_l, (arr[mid:] ^ idx_r)[::-1])).tobytes()
