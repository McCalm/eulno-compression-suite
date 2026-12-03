# ==============================================================================
# FILE:         eulno_gears/g1_shark_turbo_zigzag.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       Gear 1 (G1_TURBO_ZIGZAG) - Stride-Order Delta & Parity Ring-ZigZag
# PROJECT:      EULNO (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.2.4 (CLEAN_MODULAR)
# DATE:         2026-11-28 23:05
#
# DESCRIPTION:  Unified integer Stride-Order difference operator (s in {1, 32,
#               512, 1024}, k in {1, 2}) in Z/256Z with branchless parity Ring-
#               ZigZag bijection and 256-symbol rANS entropy coding.
# ==============================================================================

import ctypes
import struct
import numpy as np
from .rans_codec import MAX_SAFE_CHUNK_SIZE, rans256_encode, rans256_decode, load_shark_c_gear

GEAR_ID = 1
GEAR_NAME = "G1_TURBO_ZIGZAG"

_G1_LIB = load_shark_c_gear("eulno_shark_turbo_zigzag")
if _G1_LIB is not None:
    _G1_LIB.eulno_g1_encode.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
    _G1_LIB.eulno_g1_encode.restype = ctypes.c_int32
    _G1_LIB.eulno_g1_decode.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
    _G1_LIB.eulno_g1_decode.restype = ctypes.c_int32
HAS_G1_C99 = _G1_LIB is not None


def _zigzag_fwd_u8(d_signed: np.ndarray) -> np.ndarray:
    d16 = d_signed.astype(np.int16)
    return ((d16 << 1) ^ (d16 >> 7)).astype(np.uint8)


def _zigzag_inv_u8(zz: np.ndarray) -> np.ndarray:
    z16 = zz.astype(np.int16)
    return ((z16 >> 1) ^ -(z16 & 1)).astype(np.int8)


def encode(chunk: bytes) -> bytes:
    """Encodes chunk using best (stride s, derivative order k) delta + rANS-256."""
    n = len(chunk)
    if n == 0:
        return struct.pack("<HB", 1, 1)
    if _G1_LIB is not None and n <= MAX_SAFE_CHUNK_SIZE:
        dst_cap = n + 4096
        dst = ctypes.create_string_buffer(dst_cap)
        rc = _G1_LIB.eulno_g1_encode(chunk, n, dst, dst_cap)
        if rc > 0:
            return dst.raw[:rc]
    arr = np.frombuffer(chunk, dtype=np.uint8)
    best_s, best_k, best_res = 1, 1, arr
    best_z = int(np.count_nonzero(arr == 0))
    for s in (1, 32, 512, 1024):
        if n <= s * 2:
            continue
        d1 = (arr[s:].astype(np.int16) - arr[:-s].astype(np.int16)).astype(np.int8)
        r1 = np.concatenate((arr[:s], _zigzag_fwd_u8(d1)))
        z1 = int(np.count_nonzero(r1 == 0))
        if z1 > best_z:
            best_s, best_k, best_res, best_z = s, 1, r1, z1
        if n > s * 3:
            d2 = (d1[s:].astype(np.int16) - d1[:-s].astype(np.int16)).astype(np.int8)
            r2 = np.concatenate((arr[:s], d1[:s].view(np.uint8), _zigzag_fwd_u8(d2)))
            z2 = int(np.count_nonzero(r2 == 0))
            if z2 > best_z:
                best_s, best_k, best_res, best_z = s, 2, r2, z2
    return struct.pack("<HB", best_s, best_k) + rans256_encode(best_res.tobytes())


def decode(blob: bytes, expected_len: int) -> bytes:
    """Decodes Gear 1 payload back to exact original bytes in Z/256Z."""
    if len(blob) < 3:
        raise ValueError("Truncated G1_TURBO_ZIGZAG header.")
    s, k = struct.unpack("<HB", blob[:3])
    if s not in (1, 32, 512, 1024) or k not in (1, 2):
        raise ValueError("Invalid G1_TURBO_ZIGZAG parameters.")
    if expected_len == 0:
        if len(blob) != 3:
            raise ValueError("Trailing bytes in empty G1 stream.")
        return b""
    if _G1_LIB is not None and expected_len <= MAX_SAFE_CHUNK_SIZE:
        out = ctypes.create_string_buffer(expected_len)
        rc = _G1_LIB.eulno_g1_decode(blob, len(blob), out, expected_len)
        if rc != 0:
            raise ValueError(f"C99 G1_TURBO_ZIGZAG decode failed ({rc}).")
        return out.raw
    raw = rans256_decode(blob[3:])
    if len(raw) != expected_len:
        raise ValueError("G1_TURBO_ZIGZAG length mismatch.")
    if expected_len <= s:
        return raw
    arr = np.frombuffer(raw, dtype=np.uint8).copy()
    if k == 1:
        d1 = _zigzag_inv_u8(arr[s:]).astype(np.int16)
        out = arr.astype(np.int16)
        for i in range(s, expected_len):
            out[i] = (out[i - s] + d1[i - s]) & 0xFF
        return out.astype(np.uint8).tobytes()
    if expected_len <= 2 * s:
        raise ValueError("Corrupt G1 k=2 stream length.")
    d1 = np.empty(expected_len - s, dtype=np.int16)
    d1[:s] = arr[s : 2 * s].view(np.int8).astype(np.int16)
    d2 = _zigzag_inv_u8(arr[2 * s :]).astype(np.int16)
    for i in range(s, expected_len - s):
        d1[i] = ((d1[i - s] + d2[i - s] + 128) & 0xFF) - 128
    out = arr.astype(np.int16)
    for i in range(s, expected_len):
        out[i] = (out[i - s] + d1[i - s]) & 0xFF
    return out.astype(np.uint8).tobytes()
