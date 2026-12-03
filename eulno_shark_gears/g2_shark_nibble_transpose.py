# ==============================================================================
# FILE:         eulno_gears/g2_shark_nibble_transpose.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       Gear 2 (G2_NIBBLE_TRANSPOSE) - 16x64 Hex-Nibble Column Transposition
# PROJECT:      EULNO (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.2.4 (CLEAN_MODULAR)
# DATE:         2026-11-28 23:05
#
# DESCRIPTION:  Bijective decomposition of 16-byte aligned blocks (16x64 = 1 KiB)
#               into separate High-Nibble and Low-Nibble planes with column-major
#               transposition to exploit sub-byte and struct alignment redundancy.
# ==============================================================================

import ctypes
import numpy as np
from .rans_codec import MAX_SAFE_CHUNK_SIZE, rans256_encode, rans256_decode, load_shark_c_gear

GEAR_ID = 2
GEAR_NAME = "G2_NIBBLE_TRANSPOSE"

_G2_LIB = load_shark_c_gear("eulno_shark_nibble_transpose")
if _G2_LIB is not None:
    _G2_LIB.eulno_g2_encode.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
    _G2_LIB.eulno_g2_encode.restype = ctypes.c_int32
    _G2_LIB.eulno_g2_decode.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
    _G2_LIB.eulno_g2_decode.restype = ctypes.c_int32
HAS_G2_C99 = _G2_LIB is not None


def encode(chunk: bytes) -> bytes:
    """Separates Hi/Lo nibbles on 16x64 blocks, transposes columns, and packs via rANS."""
    n = len(chunk)
    if n == 0:
        return b""
    if _G2_LIB is not None and n <= MAX_SAFE_CHUNK_SIZE:
        dst_cap = n + 4096
        dst = ctypes.create_string_buffer(dst_cap)
        rc = _G2_LIB.eulno_g2_encode(chunk, n, dst, dst_cap)
        if rc > 0:
            return dst.raw[:rc]
    arr = np.frombuffer(chunk, dtype=np.uint8)
    blocks = n // 1024
    head = arr[: blocks * 1024].reshape(blocks, 64, 16)
    hi = (head >> 4).transpose(0, 2, 1).reshape(-1)
    lo = (head & 0x0F).transpose(0, 2, 1).reshape(-1)
    hi_p = ((hi[0::2] << 4) | hi[1::2]).tobytes()
    lo_p = ((lo[0::2] << 4) | lo[1::2]).tobytes()
    return rans256_encode(hi_p + lo_p + arr[blocks * 1024 :].tobytes())


def decode(blob: bytes, expected_len: int) -> bytes:
    """Reverses 16x64 nibble column transposition back to original byte order."""
    if expected_len == 0:
        if len(blob) != 0:
            raise ValueError("Trailing bytes in empty G2 stream.")
        return b""
    if _G2_LIB is not None and expected_len <= MAX_SAFE_CHUNK_SIZE:
        out = ctypes.create_string_buffer(expected_len)
        rc = _G2_LIB.eulno_g2_decode(blob, len(blob), out, expected_len)
        if rc != 0:
            raise ValueError(f"C99 G2_NIBBLE_TRANSPOSE decode failed ({rc}).")
        return out.raw
    raw = rans256_decode(blob)
    if len(raw) != expected_len:
        raise ValueError("G2_NIBBLE_TRANSPOSE length mismatch.")
    blocks = expected_len // 1024
    half = blocks * 512
    arr = np.frombuffer(raw, dtype=np.uint8)
    hi_b, lo_b = arr[:half], arr[half : 2 * half]
    hi = np.empty(blocks * 1024, dtype=np.uint8)
    lo = np.empty(blocks * 1024, dtype=np.uint8)
    hi[0::2], hi[1::2] = hi_b >> 4, hi_b & 0x0F
    lo[0::2], lo[1::2] = lo_b >> 4, lo_b & 0x0F
    blk = (
        (hi.reshape(blocks, 16, 64).transpose(0, 2, 1) << 4)
        | lo.reshape(blocks, 16, 64).transpose(0, 2, 1)
    ).reshape(-1)
    return blk.tobytes() + raw[2 * half :]
