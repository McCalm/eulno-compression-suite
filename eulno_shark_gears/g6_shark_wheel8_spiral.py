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

import ctypes
import numpy as np
from .rans_codec import MAX_SAFE_CHUNK_SIZE, rans256_encode, rans256_decode, load_shark_c_gear

GEAR_ID = 6
GEAR_NAME = "G6_WHEEL8_SPIRAL"

_G6_LIB = load_shark_c_gear("eulno_shark_wheel8_spiral")
if _G6_LIB is not None:
    _G6_LIB.eulno_g6_encode.argtypes = (
        ctypes.c_char_p, ctypes.c_int32, ctypes.c_int32, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32
    )
    _G6_LIB.eulno_g6_encode.restype = ctypes.c_int32
    _G6_LIB.eulno_g6_decode.argtypes = (
        ctypes.c_char_p, ctypes.c_int32, ctypes.c_int32, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32
    )
    _G6_LIB.eulno_g6_decode.restype = ctypes.c_int32
HAS_G6_C99 = _G6_LIB is not None


def encode(chunk: bytes, phase_anchor: int, modulus: int = 8) -> bytes:
    """Applies counter-rotating wheel phase XOR with inward-mirror bisection."""
    n = len(chunk)
    if n == 0:
        return b""
    if _G6_LIB is not None and n <= MAX_SAFE_CHUNK_SIZE:
        dst_cap = n + 4096
        dst = ctypes.create_string_buffer(dst_cap)
        rc = _G6_LIB.eulno_g6_encode(chunk, n, int(phase_anchor), int(modulus), dst, dst_cap)
        if rc > 0:
            return dst.raw[:rc]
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
    if _G6_LIB is not None and expected_len <= MAX_SAFE_CHUNK_SIZE:
        out = ctypes.create_string_buffer(expected_len)
        rc = _G6_LIB.eulno_g6_decode(blob, len(blob), int(phase_anchor), int(modulus), out, expected_len)
        if rc != 0:
            raise ValueError(f"C99 G6_WHEEL8_SPIRAL decode failed ({rc}).")
        return out.raw
    raw = rans256_decode(blob)
    if len(raw) != expected_len:
        raise ValueError("G6_WHEEL8_SPIRAL length mismatch.")
    arr = np.frombuffer(raw, dtype=np.uint8)
    mid = expected_len // 2
    step = max(1, 255 // max(1, modulus))
    idx_l = (((phase_anchor + np.arange(mid, dtype=np.int64)) % modulus) * step).astype(np.uint8)
    idx_r = (((phase_anchor - np.arange(expected_len - mid, dtype=np.int64)) % modulus) * step).astype(np.uint8)
    return np.concatenate((arr[:mid] ^ idx_l, (arr[mid:] ^ idx_r)[::-1])).tobytes()
