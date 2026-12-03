# ==============================================================================
# FILE:         eulno_gears/g3_shark_tetra3d.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       Gear 3 (G3_TETRA3D) - 3D-Tetrahedron Causal Gradient & Macro-Run Codec
# PROJECT:      EULNO (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.2.4 (CLEAN_MODULAR)
# DATE:         2026-11-28 23:05
#
# DESCRIPTION:  Standalone modular restoration of the 3D-Tetrahedron (4-bit nibble
#               A4/mirror) spatial volume predictor (32x32xZ) with causal X/Y/Z
#               gradient axis selection, hierarchical zero-runs (32/512/4096/32768),
#               and integer rANS-256 coding.
# ==============================================================================


import ctypes
import struct
import numpy as np
from .rans_codec import MAX_SAFE_CHUNK_SIZE, rans256_encode, rans256_decode, load_shark_c_gear

GEAR_ID = 3
GEAR_NAME = "G3_TETRA3D"

_G3_LIB = load_shark_c_gear("eulno_shark_tetra3d")
if _G3_LIB is not None:
    _G3_LIB.eulno_g3_encode.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
    _G3_LIB.eulno_g3_encode.restype = ctypes.c_int32
    _G3_LIB.eulno_g3_decode.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
    _G3_LIB.eulno_g3_decode.restype = ctypes.c_int32
HAS_G3_C99 = _G3_LIB is not None

SYM_RUN_32 = 16
SYM_RUN_512 = 17
SYM_RUN_4K = 18
SYM_RUN_32K = 19


def _bytes_to_3d_nibbles(data: bytes) -> tuple[np.ndarray, int]:
    """Maps bytes into a 3D volume (Z, 32, 32) of 4-bit tetrahedron states."""
    n = len(data)
    nib_len = n * 2
    plane_sz = 32 * 32
    z_dim = (nib_len + plane_sz - 1) // plane_sz
    padded = np.zeros(z_dim * plane_sz, dtype=np.uint8)
    arr = np.frombuffer(data, dtype=np.uint8)
    padded[0 : nib_len : 2] = arr >> 4
    padded[1 : nib_len : 2] = arr & 0x0F
    return padded.reshape(z_dim, 32, 32), nib_len


def _3d_nibbles_to_bytes(vol: np.ndarray, nib_len: int) -> bytes:
    """Reconstructs exact original bytes from a (Z, 32, 32) nibble volume."""
    flat = vol.reshape(-1)[:nib_len]
    out = ((flat[0::2] << 4) | flat[1::2]).astype(np.uint8)
    return out.tobytes()


def _predict_3d_gradient_fwd(vol: np.ndarray) -> np.ndarray:
    """Vectorized causal 3D axis-gradient predictor in Z/16Z (0 float)."""
    v = vol.astype(np.int16)

    vx = np.zeros_like(v); vx[:, :, 1:] = v[:, :, :-1]
    vy = np.zeros_like(v); vy[:, 1:, :] = v[:, :-1, :]
    vz = np.zeros_like(v); vz[1:, :, :] = v[:-1, :, :]

    vxy = np.zeros_like(v); vxy[:, 1:, 1:] = v[:, :-1, :-1]
    vxz = np.zeros_like(v); vxz[1:, :, 1:] = v[:-1, :, :-1]
    vyz = np.zeros_like(v); vyz[1:, 1:, :] = v[:-1, :-1, :]

    gx = np.abs(vy - vxy) + np.abs(vz - vxz)
    gy = np.abs(vx - vxy) + np.abs(vz - vyz)
    gz = np.abs(vx - vxz) + np.abs(vy - vyz)

    pred = np.where((gz <= gx) & (gz <= gy), vz, np.where(gy <= gx, vy, vx))
    res = (v ^ pred).astype(np.uint8)
    return res.reshape(-1)
def _predict_3d_gradient_inv(res_flat: np.ndarray, z_dim: int) -> np.ndarray:
    """Exact sequential/plane-wise inverse of causal 3D gradient predictor."""
    res = res_flat.reshape(z_dim, 32, 32).astype(np.int16)
    v = np.zeros_like(res)
    for z in range(z_dim):
        vz_p = v[z - 1] if z > 0 else np.zeros((32, 32), dtype=np.int16)
        for y in range(32):
            vy_p = v[z, y - 1] if y > 0 else np.zeros(32, dtype=np.int16)
            vyz_p = vz_p[y - 1] if y > 0 else np.zeros(32, dtype=np.int16)
            for x in range(32):
                vx = int(v[z, y, x - 1]) if x > 0 else 0
                vy = int(vy_p[x])
                vz = int(vz_p[y, x])
                vxy = int(vy_p[x - 1]) if x > 0 else 0
                vxz = int(vz_p[y, x - 1]) if x > 0 else 0
                vyz = int(vyz_p[x])


                gx = abs(vy - vxy) + abs(vz - vxz)
                gy = abs(vx - vxy) + abs(vz - vyz)
                gz = abs(vx - vxz) + abs(vy - vyz)

                if gz <= gx and gz <= gy:
                    p = vz
                elif gy <= gx:
                    p = vy
                else:
                    p = vx
                v[z, y, x] = int(res[z, y, x]) ^ p
    return v.astype(np.uint8)


def _pack_macro_runs(syms: np.ndarray) -> bytes:
    """Compresses long zero-residual runs into hierarchical tokens (32..32768)."""
    out = bytearray()
    arr = syms.tolist()
    n = len(arr)
    i = 0
    while i < n:
        if arr[i] == 0:
            run = 1
            while i + run < n and arr[i + run] == 0 and run < 32768:
                run += 1
            if run == 32768:
                out.append(SYM_RUN_32K); i += 32768
            elif run >= 4096:
                out.append(SYM_RUN_4K); i += 4096
            elif run >= 512:
                out.append(SYM_RUN_512); i += 512
            elif run >= 32:
                out.append(SYM_RUN_32); i += 32
            else:
                out.extend(b"\x00" * run); i += run
        else:
            out.append(arr[i])
            i += 1
    return bytes(out)


def _unpack_macro_runs(tokens: bytes, expected_nibbles: int) -> np.ndarray:
    """Expands hierarchical zero-run tokens back to exact nibble residual vector."""
    out = bytearray()
    for t in tokens:
        if t < 16:
            out.append(t)
        elif t == SYM_RUN_32:
            out.extend(b"\x00" * 32)
        elif t == SYM_RUN_512:
            out.extend(b"\x00" * 512)
        elif t == SYM_RUN_4K:
            out.extend(b"\x00" * 4096)
        elif t == SYM_RUN_32K:
            out.extend(b"\x00" * 32768)
        else:
            raise ValueError(f"Invalid G3_TETRA3D run token: {t}")
        if len(out) > expected_nibbles:
            raise ValueError("G3_TETRA3D expanded run exceeds volume size.")
    if len(out) != expected_nibbles:
        raise ValueError("G3_TETRA3D volume size mismatch.")
    return np.frombuffer(bytes(out), dtype=np.uint8)


def encode(chunk: bytes) -> bytes:
    """Encodes chunk as a 3D-Tetrahedron volume with causal gradient & macro-runs."""
    n = len(chunk)
    if n == 0:
        return struct.pack("<I", 0)
    if _G3_LIB is not None and n <= MAX_SAFE_CHUNK_SIZE:
        dst_cap = n * 2 + 4096
        dst = ctypes.create_string_buffer(dst_cap)
        rc = _G3_LIB.eulno_g3_encode(chunk, n, dst, dst_cap)
        if rc > 0:
            return dst.raw[:rc]
    vol, nib_len = _bytes_to_3d_nibbles(chunk)
    res_flat = _predict_3d_gradient_fwd(vol)[:nib_len]
    tok_bytes = _pack_macro_runs(res_flat)
    return struct.pack("<I", n) + rans256_encode(tok_bytes)


def decode(blob: bytes, expected_len: int) -> bytes:
    """Decodes Gear 3 3D-Tetrahedron volume back to exact original bytes."""
    if len(blob) < 4:
        raise ValueError("Truncated G3_TETRA3D header.")
    (orig_n,) = struct.unpack("<I", blob[:4])
    if orig_n != expected_len:
        raise ValueError("G3_TETRA3D length header mismatch.")
    if orig_n == 0:
        if len(blob) != 4:
            raise ValueError("Trailing bytes in empty G3 stream.")
        return b""
    if _G3_LIB is not None and expected_len <= MAX_SAFE_CHUNK_SIZE:
        out = ctypes.create_string_buffer(expected_len)
        rc = _G3_LIB.eulno_g3_decode(blob, len(blob), out, expected_len)
        if rc != 0:
            raise ValueError(f"C99 G3_TETRA3D decode failed ({rc}).")
        return out.raw
    tok_bytes = rans256_decode(blob[4:])
    nib_len = orig_n * 2
    plane_sz = 1024
    z_dim = (nib_len + plane_sz - 1) // plane_sz
    res_valid = _unpack_macro_runs(tok_bytes, nib_len)
    res_padded = np.zeros(z_dim * plane_sz, dtype=np.uint8)
    res_padded[:nib_len] = res_valid
    vol = _predict_3d_gradient_inv(res_padded, z_dim)
    return _3d_nibbles_to_bytes(vol, nib_len)
