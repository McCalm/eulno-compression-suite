# ==============================================================================
# FILE:         eulno_gears/g4_shark_bitplane_pascal.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       Gear 4 (G4_BITPLANE_PASCAL) - 8-Bitplane Slicing & Enumerative C(64, k)
# PROJECT:      EULNO (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.2.4 (CLEAN_MODULAR)
# DATE:         2026-11-28 23:05
#
# DESCRIPTION:  Decomposes bytes into 8 orthogonal bitplanes, groups each plane into
#               64-bit words, encodes Hamming weights k via rANS-256 and combinatorial
#               ranks via exact Pascal triangle binomial coefficients C(pos, m).
# ==============================================================================

import ctypes
import math
import struct
import numpy as np
from .rans_codec import MAX_SAFE_CHUNK_SIZE, rans256_encode, rans256_decode, load_shark_c_gear

GEAR_ID = 4
GEAR_NAME = "G4_BITPLANE_PASCAL"

_G4_LIB = load_shark_c_gear("eulno_shark_bitplane_pascal")
if _G4_LIB is not None:
    _G4_LIB.eulno_g4_encode.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
    _G4_LIB.eulno_g4_encode.restype = ctypes.c_int32
    _G4_LIB.eulno_g4_decode.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
    _G4_LIB.eulno_g4_decode.restype = ctypes.c_int32
HAS_G4_C99 = _G4_LIB is not None


_PASCAL = list(list(math.comb(n, k) if k <= n else 0 for k in range(65)) for n in range(65))
_RANK_BITS = list(0 if k in (0, 64) else int(math.ceil(math.log2(math.comb(64, k)))) for k in range(65))


def _word64_to_rank(w: int) -> tuple[int, int]:
    """Maps a 64-bit integer to (Hamming weight k, binomial rank in 0..C(64,k)-1)."""
    k = 0
    rank = 0
    for pos in range(64):
        if (w >> pos) & 1:
            k += 1
            rank += _PASCAL[pos][k]
    return k, rank


def _rank_to_word64(k: int, rank: int) -> int:
    """Reconstructs exact 64-bit integer from (Hamming weight k, binomial rank)."""
    if k == 0:
        return 0
    if k == 64:
        return 0xFFFFFFFFFFFFFFFF
    w = 0
    rem = rank
    cur_k = k
    for pos in range(63, -1, -1):
        if cur_k == 0:
            break
        c = _PASCAL[pos][cur_k]
        if rem >= c:
            rem -= c
            w |= (1 << pos)
            cur_k -= 1
    if cur_k != 0 or rem != 0:
        raise ValueError("Invalid G4_BITPLANE_PASCAL combinatorial rank.")
    return w
    
    
def encode(chunk: bytes) -> bytes:
    """Encodes chunk across 8 bitplanes using Pascal enumerative coding + rANS-256."""
    n = len(chunk)
    if n == 0:
        return struct.pack("<I", 0)
    if _G4_LIB is not None and n <= MAX_SAFE_CHUNK_SIZE:
        dst_cap = n + 8192
        dst = ctypes.create_string_buffer(dst_cap)
        rc = _G4_LIB.eulno_g4_encode(chunk, n, dst, dst_cap)
        if rc > 0:
            return dst.raw[:rc]
    arr = np.frombuffer(chunk, dtype=np.uint8)
    pad_n = (n + 63) & ~63
    padded = np.zeros(pad_n, dtype=np.uint8)
    padded[:n] = arr
    num_words_per_plane = pad_n // 64

    k_list = bytearray()
    bit_acc = 0
    bit_cnt = 0
    rank_bytes = bytearray()

    for bit in range(7, -1, -1):
        plane_bits = ((padded >> bit) & 1).reshape(num_words_per_plane, 64)
        packed_u8 = np.packbits(plane_bits, axis=1, bitorder="little")
        words = packed_u8.view(np.uint64).reshape(-1).tolist()
        for w in words:
            k, rank = _word64_to_rank(int(w))
            k_list.append(k)
            rb = _RANK_BITS[k]
            if rb > 0:
                bit_acc |= (rank << bit_cnt)
                bit_cnt += rb
                while bit_cnt >= 8:
                    rank_bytes.append(bit_acc & 0xFF)
                    bit_acc >>= 8
                    bit_cnt -= 8

    if bit_cnt > 0:
        rank_bytes.append(bit_acc & 0xFF)

    enc_k = rans256_encode(bytes(k_list))
    return struct.pack("<II", n, len(enc_k)) + enc_k + bytes(rank_bytes)


def decode(blob: bytes, expected_len: int) -> bytes:
    """Decodes Gear 4 bitplane Pascal payload back to exact original bytes."""
    if len(blob) < 8:
        raise ValueError("Truncated G4_BITPLANE_PASCAL header.")
    orig_n, enc_k_len = struct.unpack("<II", blob[:8])
    if orig_n != expected_len:
        raise ValueError("G4_BITPLANE_PASCAL length mismatch.")
    if orig_n == 0:
        if len(blob) != 8 or enc_k_len != 0:
            raise ValueError("Invalid empty G4 stream.")
        return b""
    if 8 + enc_k_len > len(blob):
        raise ValueError("Truncated G4 k-stream.")
    if _G4_LIB is not None and expected_len <= MAX_SAFE_CHUNK_SIZE:
        out = ctypes.create_string_buffer(expected_len)
        rc = _G4_LIB.eulno_g4_decode(blob, len(blob), out, expected_len)
        if rc != 0:
            raise ValueError(f"C99 G4_BITPLANE_PASCAL decode failed ({rc}).")
        return out.raw

    k_bytes = rans256_decode(blob[8 : 8 + enc_k_len])
    rank_stream = blob[8 + enc_k_len :]
    pad_n = (orig_n + 63) & ~63
    num_words_per_plane = pad_n // 64
    if len(k_bytes) != 8 * num_words_per_plane:
        raise ValueError("G4_BITPLANE_PASCAL word count mismatch.")

    r_pos = 0
    bit_acc = 0
    bit_cnt = 0
    out_padded = np.zeros(pad_n, dtype=np.uint8)
    k_idx = 0

    for bit in range(7, -1, -1):
        words = np.zeros(num_words_per_plane, dtype=np.uint64)
        for wi in range(num_words_per_plane):
            k = k_bytes[k_idx]
            k_idx += 1
            if k > 64:
                raise ValueError("G4_BITPLANE_PASCAL invalid Hamming weight > 64.")
            rb = _RANK_BITS[k]
            while bit_cnt < rb:
                if r_pos >= len(rank_stream):
                    raise ValueError("G4_BITPLANE_PASCAL rank bitstream underflow.")
                bit_acc |= (rank_stream[r_pos] << bit_cnt)
                r_pos += 1
                bit_cnt += 8
            rank = bit_acc & ((1 << rb) - 1) if rb > 0 else 0
            bit_acc >>= rb
            bit_cnt -= rb
            words[wi] = _rank_to_word64(k, rank)
        plane_bits = np.unpackbits(words.view(np.uint8), bitorder="little")
        out_padded |= (plane_bits << bit)

    if r_pos != len(rank_stream):
        raise ValueError("Trailing bytes in G4_BITPLANE_PASCAL rank stream.")
    return out_padded[:orig_n].tobytes()
