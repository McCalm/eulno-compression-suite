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

import ctypes
import os
import sys

GEAR_ID = 9
GEAR_NAME = "G9_VRAM_CARAVAN"
MIN_G9_BYTES = 8 * 1024 * 1024


def _load_gpu_dll():
    """Loads optional enshark_gpu.dll via canonical paths (§ 7)."""
    lib_name = "enshark_gpu.dll" if sys.platform == "win32" else "enshark_gpu.so"
    onefile_bin = os.environ.get("NUITKA_ONEFILE_BINARY")
    is_frozen = bool(onefile_bin) or getattr(sys, "frozen", False) or ("__compiled__" in globals())
    exe_path = onefile_bin or (sys.argv[0] if is_frozen and sys.argv and sys.argv[0] else sys.executable)
    exe_dir = os.path.dirname(os.path.realpath(exe_path))
    gear_dir = os.path.dirname(os.path.realpath(__file__))
    cmd_dir = os.path.dirname(gear_dir)
    root_dir = os.path.dirname(cmd_dir)

    search_dirs = (exe_dir,) if is_frozen else (
        exe_dir,
        os.path.join(root_dir, "dll"),
        os.path.join(os.path.realpath(os.getcwd()), "dll"),
        cmd_dir,
        gear_dir,
    )
    for base in search_dirs:
        if not os.path.isdir(base):
            continue
        cand = os.path.realpath(os.path.join(base, lib_name))
        if os.path.dirname(cand) != os.path.realpath(base) or not os.path.isfile(cand):
            continue
        dll_handle = None
        try:
            if os.name == "nt" and hasattr(os, "add_dll_directory"):
                dll_handle = os.add_dll_directory(os.path.realpath(base))
            lib = ctypes.CDLL(cand, winmode=0) if os.name == "nt" else ctypes.CDLL(cand)
            lib.eulno_g9_cuda_available.argtypes = ()
            lib.eulno_g9_cuda_available.restype = ctypes.c_int32
            lib.eulno_g9_vram_encode.argtypes = (
                ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32,
            )
            lib.eulno_g9_vram_encode.restype = ctypes.c_int32
            lib.eulno_g9_vram_decode.argtypes = (
                ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32,
            )
            lib.eulno_g9_vram_decode.restype = ctypes.c_int32
            if lib.eulno_g9_cuda_available() == 1:
                return lib
        except Exception:
            continue
        finally:
            if dll_handle is not None:
                dll_handle.close()
    return None


_GPU_LIB = _load_gpu_dll()
HAS_VRAM_G9 = _GPU_LIB is not None


def encode(chunk: bytes) -> bytes:
    """Encodes a >= 8 MiB chunk using native CUDA enshark_gpu.dll."""
    if not HAS_VRAM_G9 or _GPU_LIB is None:
        raise RuntimeError("CUDA GPU and enshark_gpu.dll required for G9.")
    n = len(chunk)
    if n < MIN_G9_BYTES:
        raise ValueError(f"G9_VRAM_CARAVAN requires chunk >= {MIN_G9_BYTES} bytes.")
    dst_cap = n + (n >> 6) + 65536
    dst = ctypes.create_string_buffer(dst_cap)
    rc = _GPU_LIB.eulno_g9_vram_encode(chunk, n, dst, dst_cap)
    if rc <= 0:
        raise RuntimeError(f"CUDA G9_VRAM_CARAVAN encode failed ({rc}).")
    return dst.raw[:rc]


def decode(blob: bytes, expected_len: int) -> bytes:
    """Decodes a Gear 9 VRAM caravan payload via native CUDA enshark_gpu.dll."""
    if not HAS_VRAM_G9 or _GPU_LIB is None:
        raise RuntimeError("CUDA GPU and enshark_gpu.dll required to decode G9.")
    if expected_len == 0:
        return b""
    out = ctypes.create_string_buffer(expected_len)
    rc = _GPU_LIB.eulno_g9_vram_decode(blob, len(blob), out, expected_len)
    if rc != 0:
        raise ValueError(f"CUDA G9_VRAM_CARAVAN decode failed ({rc}).")
    return out.raw

