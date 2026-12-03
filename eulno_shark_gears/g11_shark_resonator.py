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
import os
import platform
import struct
import subprocess
from .rans_codec import MAX_SAFE_CHUNK_SIZE

GEAR_ID = 11
GEAR_NAME = "G11_SHARK_RESONATOR"
G11_VALID_STRIDES = (1, 2, 4, 8, 16, 32, 64)
G11_VALID_SCALES = (1, 2, 4, 8, 16, 32, 64)


def _auto_build_if_missing(base_dirs: tuple[str, ...], stem: str, lib_name: str, sys_name: str) -> str | None:
    found_lib = None
    found_src = None
    for base in base_dirs:
        lp = os.path.join(base, lib_name)
        if os.path.isfile(lp) and found_lib is None:
            found_lib = lp
        sp = os.path.join(base, f"{stem}.c")
        if os.path.isfile(sp) and found_src is None:
            found_src = sp

    if found_lib is None and found_src is not None:
        target_lib = os.path.join(os.path.dirname(found_src), lib_name)
        cmd = ["gcc", "-O3", "-shared", "-static", "-Wall", "-Wextra"]
        if sys_name != "Windows":
            cmd.append("-fPIC")
        cmd.extend(["-o", target_lib, found_src, "-lm"])
        try:
            subprocess.run(cmd, check=True)
            if os.path.isfile(target_lib):
                found_lib = target_lib
        except Exception:
            return None
    return found_lib


def _load_shark_core():
    gear_dir = os.path.dirname(os.path.abspath(__file__))
    cmd_dir = os.path.dirname(gear_dir)
    root_dir = os.path.dirname(cmd_dir)
    dll_dir = os.path.join(root_dir, "dll")
    local_dll_dir = os.path.join(os.getcwd(), "dll")
    lab_dir = os.path.join(cmd_dir, "lab")
    sys_name = platform.system()
    ext = ".dll" if sys_name == "Windows" else (".dylib" if sys_name == "Darwin" else ".so")

    base_dirs = (dll_dir, local_dll_dir, cmd_dir, gear_dir, lab_dir, os.getcwd())
    _auto_build_if_missing(base_dirs, "eulno_shark_sonar", f"eulno_shark_sonar{ext}", sys_name)
    found_lib = _auto_build_if_missing(base_dirs, "eulno_shark_resonator", f"eulno_shark_resonator{ext}", sys_name)
    if found_lib is None:
        return None

    try:
        lib = ctypes.CDLL(found_lib)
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
    except Exception:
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
