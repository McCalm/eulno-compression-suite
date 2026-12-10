# ==============================================================================
# FILE:         eulno_shark_gears/g11_shark_resonator.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       Gear 11 (G11_SHARK_RESONATOR) - 32,796 Vault + 64D FWHT + 2D Sonar
# PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.3.1-beta (SHARK_SONAR_DUAL)
# DATE:         2026-12-02 06:31
#
# DESCRIPTION:  External C99 native bridge (eulno_shark_resonator.dll/.so v1.3.1
#               coupled with eulno_shark_sonar.dll/.so v1.0.0) with automatic
#               open-source gcc auto-build fallback, adaptive chunk RAM scaling,
#               and 18-byte strict frame verification (0 VRAM, SHA-512 verified).
# ==============================================================================

import ctypes
import struct
from .rans_codec import MAX_SAFE_CHUNK_SIZE, load_canonical_c99_lib

GEAR_ID = 11
GEAR_NAME = "G11_SHARK_RESONATOR"
G11_VALID_STRIDES = (1, 2, 4, 8, 16, 32, 64)
G11_VALID_SCALES = (1, 2, 4, 8, 16, 32, 64)

def _load_shark_core():
    lib = load_canonical_c99_lib("eulno_shark_resonator")
    if lib is None:
        return None
    try:
        lib.eulno_shark_encode.argtypes = (
            ctypes.c_char_p, ctypes.c_int64, ctypes.c_uint8, ctypes.c_uint8,
            ctypes.c_char_p, ctypes.c_int64, ctypes.POINTER(ctypes.c_uint32),
        )
        lib.eulno_shark_encode.restype = ctypes.c_int64
        lib.eulno_shark_decode.argtypes = (
            ctypes.c_char_p, ctypes.c_int64, ctypes.c_uint8, ctypes.c_uint8,
            ctypes.c_uint32, ctypes.c_char_p, ctypes.c_int64,
        )
        lib.eulno_shark_decode.restype = ctypes.c_int32
        return lib
    except AttributeError:
        return None


_SHARK_LIB = _load_shark_core()
HAS_SHARK_CORE = _SHARK_LIB is not None


def encode(chunk: bytes, table_scale: int = 16, stride: int = 1) -> bytes:
    """Encodes chunk via G11_SHARK_RESONATOR (v7.8.0 C99 + 2D Sonar Raster Predictor)."""
    if not HAS_SHARK_CORE or _SHARK_LIB is None:
        raise RuntimeError("C99 eulno_shark_resonator core not available for G11.")
    n = len(chunk)
    if n == 0:
        return struct.pack("<QBBII", 0, 1, 1, 0, 0)
    if n > MAX_SAFE_CHUNK_SIZE:
        raise ValueError("G11 chunk exceeds MAX_SAFE_CHUNK_SIZE.")

    sc = table_scale if table_scale in G11_VALID_SCALES else 16
    if n < 262144:
        sc = 1
    elif n < 1048576 and sc > 4:
        sc = 4

    st = stride if stride in G11_VALID_STRIDES else 1
    dst_cap = int(n * 1.15) + 65536
    dst = ctypes.create_string_buffer(dst_cap)
    st_val = ctypes.c_uint32(0)

    rc = _SHARK_LIB.eulno_shark_encode(
        chunk, n, st, sc, dst, dst_cap, ctypes.byref(st_val)
    )
    if rc <= 0:
        raise RuntimeError(f"C99 G11_SHARK_RESONATOR encode failed ({rc})")

    hdr = struct.pack("<QBBII", n, st, sc, st_val.value, rc)
    return hdr + dst.raw[:rc]


def decode(blob: bytes, expected_len: int) -> bytes:
    """Decodes Gear 11 payload back to exact original bytes."""
    if not HAS_SHARK_CORE or _SHARK_LIB is None:
        raise RuntimeError("C99 eulno_shark_resonator core not available to decode G11.")
    if len(blob) < 18:
        raise ValueError("Truncated G11_SHARK_RESONATOR header.")

    orig_n, stride, sc, init_st, comp_len = struct.unpack("<QBBII", blob[:18])
    if orig_n != expected_len:
        raise ValueError("G11_SHARK_RESONATOR length mismatch.")
    if orig_n == 0:
        if len(blob) != 18 or comp_len != 0:
            raise ValueError("Trailing bytes in empty G11 stream.")
        return b""
    if (
        orig_n > MAX_SAFE_CHUNK_SIZE
        or stride not in G11_VALID_STRIDES
        or sc not in G11_VALID_SCALES
        or 18 + comp_len != len(blob)
    ):
        raise ValueError("Invalid G11_SHARK_RESONATOR frame bounds or parameters.")

    out = ctypes.create_string_buffer(orig_n)
    rc = _SHARK_LIB.eulno_shark_decode(
        blob[18:], comp_len, stride, sc, init_st, out, orig_n
    )
    if rc != 0:
        raise ValueError(f"C99 G11 decode integrity failed ({rc})")
    return out.raw
