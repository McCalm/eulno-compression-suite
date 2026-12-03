# ==============================================================================
# FILE:         eulno_gears/g5_shark_mtf_tetra.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       Gear 5 (G5_MTF_TETRA) - 3D-Tetrahedron Residuals + Move-To-Front
# PROJECT:      EULNO (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.2.4 (CLEAN_MODULAR)
# DATE:         2026-11-28 23:10
#
# DESCRIPTION:  Combines the causal 3D-Tetrahedron volume gradient predictor with
#               a 16-symbol Move-To-Front (MTF) recency filter and hierarchical
#               zero-run rANS-256 coding for drifting 3D/sensor fields.
# ==============================================================================


import ctypes
import struct
import numpy as np
from .rans_codec import MAX_SAFE_CHUNK_SIZE, rans256_encode, rans256_decode, load_shark_c_gear

from .g3_shark_tetra3d import (
    _bytes_to_3d_nibbles,
    _3d_nibbles_to_bytes,
    _predict_3d_gradient_fwd,
    _predict_3d_gradient_inv,
    _pack_macro_runs,
    _unpack_macro_runs,
)


GEAR_ID = 5
GEAR_NAME = "G5_MTF_TETRA"

_G5_LIB = load_shark_c_gear("eulno_shark_mtf_tetra")
if _G5_LIB is not None:
    _G5_LIB.eulno_g5_encode.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
    _G5_LIB.eulno_g5_encode.restype = ctypes.c_int32
    _G5_LIB.eulno_g5_decode.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
    _G5_LIB.eulno_g5_decode.restype = ctypes.c_int32
HAS_G5_C99 = _G5_LIB is not None



def _mtf16_fwd(syms: np.ndarray) -> np.ndarray:
    """Applies 16-symbol Move-To-Front transform to nibble residuals."""
    alphabet = list(range(16))
    arr = syms.tolist()
    out = bytearray(len(arr))
    for i, sym in enumerate(arr):
        pos = alphabet.index(sym)
        out[i] = pos
        if pos > 0:
            del alphabet[pos]
            alphabet.insert(0, sym)
    return np.frombuffer(bytes(out), dtype=np.uint8)


def _mtf16_inv(mtf_syms: np.ndarray) -> np.ndarray:
    """Inverts 16-symbol Move-To-Front transform back to nibble residuals."""
    alphabet = list(range(16))
    arr = mtf_syms.tolist()
    out = bytearray(len(arr))
    for i, pos in enumerate(arr):
        if pos >= 16:
            raise ValueError("Invalid G5_MTF_TETRA symbol > 15.")
        sym = alphabet[pos]
        out[i] = sym
        if pos > 0:
            del alphabet[pos]
            alphabet.insert(0, sym)
    return np.frombuffer(bytes(out), dtype=np.uint8)


def encode(chunk: bytes) -> bytes:
    """Encodes chunk via 3D-Tetrahedron gradient + 16-symbol MTF + macro-run rANS."""
    n = len(chunk)
    if n == 0:
        return struct.pack("<I", 0)
    if _G5_LIB is not None and n <= MAX_SAFE_CHUNK_SIZE:
        dst_cap = n * 2 + 4096
        dst = ctypes.create_string_buffer(dst_cap)
        rc = _G5_LIB.eulno_g5_encode(chunk, n, dst, dst_cap)
        if rc > 0:
            return dst.raw[:rc]
    vol, nib_len = _bytes_to_3d_nibbles(chunk)
    res_flat = _predict_3d_gradient_fwd(vol)[:nib_len]
    mtf_flat = _mtf16_fwd(res_flat)
    tok_bytes = _pack_macro_runs(mtf_flat)
    return struct.pack("<I", n) + rans256_encode(tok_bytes)


def decode(blob: bytes, expected_len: int) -> bytes:
    """Decodes Gear 5 MTF-Tetra3D stream back to exact original bytes."""
    if len(blob) < 4:
        raise ValueError("Truncated G5_MTF_TETRA header.")
    (orig_n,) = struct.unpack("<I", blob[:4])
    if orig_n != expected_len:
        raise ValueError("G5_MTF_TETRA length mismatch.")
    if orig_n == 0:
        if len(blob) != 4:
            raise ValueError("Trailing bytes in empty G5 stream.")
        return b""
    if _G5_LIB is not None and expected_len <= MAX_SAFE_CHUNK_SIZE:
        out = ctypes.create_string_buffer(expected_len)
        rc = _G5_LIB.eulno_g5_decode(blob, len(blob), out, expected_len)
        if rc != 0:
            raise ValueError(f"C99 G5_MTF_TETRA decode failed ({rc}).")
        return out.raw
    tok_bytes = rans256_decode(blob[4:])
    nib_len = orig_n * 2
    plane_sz = 1024
    z_dim = (nib_len + plane_sz - 1) // plane_sz
    mtf_valid = _unpack_macro_runs(tok_bytes, nib_len)
    res_valid = _mtf16_inv(mtf_valid)
    res_padded = np.zeros(z_dim * plane_sz, dtype=np.uint8)
    res_padded[:nib_len] = res_valid
    vol = _predict_3d_gradient_inv(res_padded, z_dim)
    return _3d_nibbles_to_bytes(vol, nib_len)
