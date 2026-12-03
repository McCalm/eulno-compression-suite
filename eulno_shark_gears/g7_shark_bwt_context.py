# ==============================================================================
# FILE:         eulno_gears/g7_shark_bwt_context.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       Gear 7 (G7_BWT_CONTEXT) - 32-KiB Prefix-Doubling BWT + MTF + Ctx2-rANS
# PROJECT:      EULNO (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.2.4 (CLEAN_MODULAR)
# DATE:         2026-11-28 23:10
#
# DESCRIPTION:  Static O(1)-arena 32-KiB Burrows-Wheeler Transform via O(N log N)
#               prefix-doubling suffix sorting, Move-To-Front recency coding, and
#               2-state Markov context rANS (prev==0 vs prev>0) with primary index guard.
# ==============================================================================

import ctypes
import struct
import numpy as np
from .rans_codec import MAX_SAFE_CHUNK_SIZE, rans256_ctx2_encode, rans256_ctx2_decode, load_shark_c_gear

GEAR_ID = 7
GEAR_NAME = "G7_BWT_CONTEXT"

_G7_LIB = load_shark_c_gear("eulno_shark_bwt_context")
if _G7_LIB is not None:
    _G7_LIB.eulno_g7_encode.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
    _G7_LIB.eulno_g7_encode.restype = ctypes.c_int32
    _G7_LIB.eulno_g7_decode.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
    _G7_LIB.eulno_g7_decode.restype = ctypes.c_int32
HAS_G7_C99 = _G7_LIB is not None



_BWT_MAX = 32768
_ARENA_SA = np.zeros(_BWT_MAX, dtype=np.int32)
_ARENA_RANK = np.zeros(_BWT_MAX, dtype=np.int32)
_ARENA_TMP = np.zeros(_BWT_MAX, dtype=np.int32)
_ARENA_COUNTS = np.zeros(256, dtype=np.int32)
_ARENA_STARTS = np.zeros(256, dtype=np.int32)


def _bwt_mtf_block_fwd(sub: bytes) -> tuple[int, bytes]:
    """Computes BWT + MTF on a subblock <= 32 KiB using static O(1) arena buffers."""
    n = len(sub)
    if n <= 1:
        return 0, sub
    arr = np.frombuffer(sub, dtype=np.uint8)
    rank = _ARENA_RANK[:n]
    sa = _ARENA_SA[:n]
    tmp = _ARENA_TMP[:n]
    rank[:] = arr.astype(np.int32)
    k = 1
    while k < n:
        r2 = np.roll(rank, -k)
        sa[:] = np.lexsort((r2, rank))
        diffs = (rank[sa[1:]] != rank[sa[:-1]]) | (r2[sa[1:]] != r2[sa[:-1]])
        tmp[sa] = 0
        tmp[sa[1:]] = np.cumsum(diffs, dtype=np.int32)
        rank[:] = tmp
        if rank[sa[-1]] == n - 1:
            break
        k <<= 1
    i0 = int(np.flatnonzero(sa == 0).item())
    last_col = arr[(sa - 1) % n].tolist()
    alphabet = list(range(256))
    mtf = bytearray(n)
    for idx, sym in enumerate(last_col):
        pos = alphabet.index(sym)
        mtf[idx] = pos
        if pos > 0:
            del alphabet[pos]
            alphabet.insert(0, sym)
    return i0, bytes(mtf)
def _bwt_mtf_block_inv(i0: int, mtf_bytes: bytes) -> bytes:
    """Inverts MTF + BWT via LF-mapping in O(N) integer time."""
    n = len(mtf_bytes)
    if n == 0:
        if i0 != 0:
            raise ValueError("Invalid BWT primary index for empty block.")
        return b""
    if i0 < 0 or i0 >= n:
        raise ValueError("Corrupt BWT primary index (out of bounds).")
    alphabet = list(range(256))
    last_col = _ARENA_TMP[:n]
    for idx, pos in enumerate(mtf_bytes):
        sym = alphabet[pos]
        last_col[idx] = sym
        if pos > 0:
            del alphabet[pos]
            alphabet.insert(0, sym)
    counts = _ARENA_COUNTS
    starts = _ARENA_STARTS
    counts.fill(0)
    np.add.at(counts, last_col, 1)
    starts.fill(0)
    np.cumsum(counts[:-1], out=starts[1:])
    occ = np.zeros(256, dtype=np.int32)
    lc_list = last_col.tolist()
    lf_list = list(0 for _ in range(n))
    for i, c in enumerate(lc_list):
        lf_list[i] = int(starts[c]) + int(occ[c])
        occ[c] += 1
    out = bytearray(n)
    cur = i0
    for i in range(n - 1, -1, -1):
        out[i] = lc_list[cur]
        cur = lf_list[cur]
    return bytes(out)


def encode(chunk: bytes) -> bytes:
    """Encodes chunk in 32-KiB BWT+MTF subblocks with 2-state Markov rANS."""
    n = len(chunk)
    if n == 0:
        return struct.pack("<I", 0)
    if _G7_LIB is not None and n <= MAX_SAFE_CHUNK_SIZE:
        num_blocks = (n + _BWT_MAX - 1) // _BWT_MAX
        dst_cap = n + num_blocks * 1200 + 4096
        dst = ctypes.create_string_buffer(dst_cap)
        rc = _G7_LIB.eulno_g7_encode(chunk, n, dst, dst_cap)
        if rc > 0:
            return dst.raw[:rc]
    out = bytearray(struct.pack("<I", n))
    for off in range(0, n, _BWT_MAX):
        sub = chunk[off : off + _BWT_MAX]
        i0, mtf = _bwt_mtf_block_fwd(sub)
        arr = np.frombuffer(mtf, dtype=np.uint8)
        ctx0_mask = np.ones(len(arr), dtype=bool)
        if len(arr) > 1:
            ctx0_mask[1:] = (arr[:-1] == 0)
        s0_bytes = arr[ctx0_mask].tobytes()
        s1_bytes = arr[~ctx0_mask].tobytes()
        c_blob = rans256_ctx2_encode(s0_bytes, s1_bytes, ctx0_mask)
        out.extend(struct.pack("<HHI", len(sub), i0, len(c_blob)))
        out.extend(c_blob)
    return bytes(out)


def decode(blob: bytes, expected_len: int) -> bytes:
    """Decodes Gear 7 BWT+MTF+Ctx2-rANS stream with primary index & length guards."""
    if len(blob) < 4:
        raise ValueError("Truncated G7_BWT_CONTEXT header.")
    (orig_n,) = struct.unpack("<I", blob[:4])
    if orig_n != expected_len:
        raise ValueError("G7_BWT_CONTEXT length mismatch.")
    if orig_n == 0:
        if len(blob) != 4:
            raise ValueError("Trailing bytes in empty G7 stream.")
        return b""
    if orig_n > MAX_SAFE_CHUNK_SIZE:
        raise ValueError("G7_BWT_CONTEXT chunk exceeds MAX_SAFE_CHUNK_SIZE.")
    if _G7_LIB is not None:
        out = ctypes.create_string_buffer(orig_n)
        rc = _G7_LIB.eulno_g7_decode(blob, len(blob), out, orig_n)
        if rc != 0:
            raise ValueError(f"C99 G7_BWT_CONTEXT decode failed ({rc}).")
        return out.raw
    pos = 4
    out = bytearray()
    while len(out) < orig_n:
        if pos + 8 > len(blob):
            raise ValueError("Truncated G7 subblock header.")
        sub_n, i0, c_len = struct.unpack("<HHI", blob[pos : pos + 8])
        pos += 8
        if sub_n <= 0 or sub_n > _BWT_MAX or i0 >= sub_n or pos + c_len > len(blob):
            raise ValueError("Invalid G7 subblock bounds or primary index.")
        mtf = rans256_ctx2_decode(blob[pos : pos + c_len])
        pos += c_len
        if len(mtf) != sub_n:
            raise ValueError("G7 decoded MTF length mismatch.")
        out.extend(_bwt_mtf_block_inv(i0, mtf))
    if pos != len(blob) or len(out) != orig_n:
        raise ValueError("G7 trailing byte or total length mismatch.")
    return bytes(out)
