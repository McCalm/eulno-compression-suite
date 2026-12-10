# ==============================================================================
# FILE:         eulno_shark_gears/g12_ezf2_resonator.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       Gear 12: Pure-Z Multi-Stride, 3D-Layer & 64-KiB Hash Byte Engine
# PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.4.2-beta (G12_EZF2_RESONATOR + PYRAMID_MIXER)
# DATE:         2026-12-10 05:25
#
# DESCRIPTION:  Pure-integer (Z / Z_256Z) byte-level resonance engine combining
#               multi-stride XOR/SUB folding, 3D-layer permutation (z_order),
#               and a fixed-arena 64-KiB multiplicative rolling-hash matcher
#               coupled with native C99 rans256 entropy coding.
# ==============================================================================

import ctypes
import struct
import time
import numpy as np

if __package__:
    from .rans_codec import (
        MAX_SAFE_CHUNK_SIZE,
        rans256_encode,
        rans256_decode,
        load_canonical_c99_lib,
        HAS_VORTEX_C99,
    )
else:
    from rans_codec import (
        MAX_SAFE_CHUNK_SIZE,
        rans256_encode,
        rans256_decode,
        load_canonical_c99_lib,
        HAS_VORTEX_C99,
    )

def _load_g12_c99():
    lib = load_canonical_c99_lib("eulno_shark_pyramid_mixer")
    if lib is None:
        return None
    try:
        lib.eulno_g12_encode.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
        lib.eulno_g12_encode.restype = ctypes.c_int32
        lib.eulno_g12_decode.argtypes = (ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32)
        lib.eulno_g12_decode.restype = ctypes.c_int32
        return lib
    except AttributeError:
        return None

_G12_LIB = _load_g12_c99()
HAS_G12_C99 = _G12_LIB is not None

G12_MAGIC = b"EZF2"
G12_HDR_FMT = "<4sBHI"
G12_HDR_LEN = 11
CANDIDATE_STRIDES = (1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 4096)
HASH_BITS = 15
HASH_SIZE = 1 << HASH_BITS
HASH_MULT = 2654435761
WINDOW_MASK = 0xFFFF


def _int_coincidence_score(arr: np.ndarray) -> int:
    """Computes pure-integer symbol coincidence sum (sum of squared byte counts)."""
    if arr.size == 0:
        return 0
    counts = np.bincount(arr, minlength=256).astype(np.uint64)
    return int(np.sum(counts * counts, dtype=np.uint64))


def _select_best_stride(arr: np.ndarray) -> tuple[int, int, int]:
    """Selects optimal integer stride transform: (mode 0/1/2, stride, coincidence_score)."""
    n = arr.size
    probe_len = min(n, 65536)
    start = (n - probe_len) // 2
    probe = arr[start : start + probe_len]

    best_mode = 0
    best_stride = 0
    best_score = _int_coincidence_score(probe)

    for st in CANDIDATE_STRIDES:
        if st >= probe_len // 2:
            break
        diff_xor = np.bitwise_xor(probe[st:], probe[:-st])
        sc_xor = _int_coincidence_score(diff_xor)
        if sc_xor > best_score:
            best_score = sc_xor
            best_mode = 1
            best_stride = st

        diff_sub = (probe[st:].astype(np.int16) - probe[:-st].astype(np.int16)) & 0xFF
        sc_sub = _int_coincidence_score(diff_sub.astype(np.uint8))
        if sc_sub > best_score:
            best_score = sc_sub
            best_mode = 2
            best_stride = st

    return best_mode, best_stride, best_score

def _fold_3d_layers(arr: np.ndarray) -> tuple[bytes, int]:
    """Applies bijective 3D Z-layer permutation and Y-axis delta-XOR on 64-byte rows."""
    n = arr.size
    dim_z = 64
    dim_y = 64
    plane_sz = dim_y * dim_z
    dim_x = n // plane_sz
    usable = dim_x * plane_sz
    if dim_x < 4:
        return b"", 0

    cube = arr[:usable].reshape((dim_x, dim_y, dim_z))
    cx = dim_x // 2
    half = min(8, cx)
    probe = cube[cx - half : cx + half, :32, :]
    energy = np.sum(np.bitwise_xor(probe[1:, :, :], probe[:-1, :, :]), axis=(0, 1), dtype=np.uint64)
    z_order = np.argsort(energy).astype(np.uint8)

    sorted_cube = cube[:, :, z_order]
    res = np.empty_like(sorted_cube)
    res[:, 0, :] = sorted_cube[:, 0, :]
    res[:, 1:, :] = np.bitwise_xor(sorted_cube[:, 1:, :], sorted_cube[:, :-1, :])

    flat_res = res.ravel()
    score = _int_coincidence_score(flat_res)
    packed = z_order.tobytes() + flat_res.tobytes() + arr[usable:].tobytes()
    return packed, score


def _hash_match_encode(data: bytes) -> bytes:
    """Fixed-arena 64-KiB multiplicative rolling-hash LZ tokenizer (pure Z)."""
    n = len(data)
    if n < 32:
        return b""
    head = [-1] * HASH_SIZE
    flags = bytearray()
    tokens = bytearray()
    pos = 0
    limit = n - 4

    while pos < n:
        flag_byte = 0
        flag_pos = len(flags)
        flags.append(0)
        for bit in range(8):
            if pos >= n:
                break
            best_len = 0
            best_dist = 0
            if pos <= limit:
                v = (
                    data[pos]
                    | (data[pos + 1] << 8)
                    | (data[pos + 2] << 16)
                    | (data[pos + 3] << 24)
                )
                h = ((v * HASH_MULT) & 0xFFFFFFFF) >> (32 - HASH_BITS)
                cand = head[h]
                head[h] = pos
                dist = pos - cand
                if cand >= 0 and 1 <= dist <= 65535:
                    max_l = min(258, n - pos)
                    ml = 0
                    while ml < max_l and data[cand + ml] == data[pos + ml]:
                        ml += 1
                    if ml >= 4:
                        best_len = ml
                        best_dist = dist
            if best_len >= 4:
                flag_byte |= 1 << bit
                tokens.append(best_dist & 0xFF)
                tokens.append((best_dist >> 8) & 0xFF)
                tokens.append(best_len - 4)
                pos += best_len
            else:
                tokens.append(data[pos])
                pos += 1
        flags[flag_pos] = flag_byte

    return struct.pack("<I", len(flags)) + bytes(flags) + bytes(tokens)

def _hash_match_decode(blob: bytes, orig_len: int) -> bytes:
    """Inverts the fixed-arena 64-KiB rolling-hash token stream strictly in Z."""
    if len(blob) < 4:
        raise ValueError("Truncated G12 hash-match header.")
    (flags_len,) = struct.unpack("<I", blob[:4])
    if 4 + flags_len > len(blob):
        raise ValueError("Truncated G12 hash-match flag table.")
    flags = blob[4 : 4 + flags_len]
    t_pos = 4 + flags_len
    t_end = len(blob)
    out = bytearray()

    for f_byte in flags:
        for bit in range(8):
            if len(out) >= orig_len:
                break
            if (f_byte >> bit) & 1:
                if t_pos + 3 > t_end:
                    raise ValueError("Truncated G12 match token.")
                dist = blob[t_pos] | (blob[t_pos + 1] << 8)
                mlen = blob[t_pos + 2] + 4
                t_pos += 3
                if dist == 0 or dist > len(out) or len(out) + mlen > orig_len:
                    raise ValueError("Invalid G12 match back-reference.")
                start = len(out) - dist
                for k in range(mlen):
                    out.append(out[start + k])
            else:
                if t_pos >= t_end:
                    raise ValueError("Truncated G12 literal token.")
                out.append(blob[t_pos])
                t_pos += 1

    if len(out) != orig_len or t_pos != t_end:
        raise ValueError("G12 hash-match reconstruction length invariant failed.")
    return bytes(out)


def encode(data: bytes) -> bytes:
    """
    Bijective pure-integer byte-level encoder (Phi).
    Header (11 Bytes): [MAGIC 4B 'EZF2'] [MODE uint8] [STRIDE uint16] [ORIG_LEN uint32]
    """
    n = len(data)
    if n == 0:
        return struct.pack(G12_HDR_FMT, G12_MAGIC, 0, 0, 0)

    if _G12_LIB is not None and n <= (256 * 1024 * 1024):
        dst_cap = n + 262144
        dst = ctypes.create_string_buffer(dst_cap)
        rc = _G12_LIB.eulno_g12_encode(data, n, dst, dst_cap)
        if rc > 0:
            return dst.raw[:rc]


    arr = np.frombuffer(data, dtype=np.uint8)
    best_out = struct.pack(G12_HDR_FMT, G12_MAGIC, 255, 0, n) + data

    # Candidate B: Best of Multi-Stride (0/1/2) vs. 3D-Layer Permutation (3) + C99 rans256
    mode, stride, sc_stride = _select_best_stride(arr)
    packed_3d, sc_3d = _fold_3d_layers(arr) if n >= 16384 else (b"", 0)

    if packed_3d and sc_3d > sc_stride:
        cand_b = struct.pack(G12_HDR_FMT, G12_MAGIC, 3, 64, n) + rans256_encode(packed_3d)
    else:
        if mode == 1 and 0 < stride < n:
            folded = np.empty(n, dtype=np.uint8)
            folded[:stride] = arr[:stride]
            folded[stride:] = np.bitwise_xor(arr[stride:], arr[:-stride])
            payload_in = folded.tobytes()
        elif mode == 2 and 0 < stride < n:
            folded = np.empty(n, dtype=np.uint8)
            folded[:stride] = arr[:stride]
            diff = (arr[stride:].astype(np.int16) - arr[:-stride].astype(np.int16)) & 0xFF
            folded[stride:] = diff.astype(np.uint8)
            payload_in = folded.tobytes()
        else:
            mode, stride = 0, 0
            payload_in = data
        cand_b = struct.pack(G12_HDR_FMT, G12_MAGIC, mode, stride, n) + rans256_encode(payload_in)

    return cand_b if len(cand_b) < len(best_out) else best_out


def decode(blob: bytes, expected_n: int | None = None) -> bytes:
    """Strict inverse (Phi^-1) in Z / Z_256Z: guarantees decode(encode(X)) == X."""
    if len(blob) < G12_HDR_LEN:
        raise ValueError("Truncated G12 EZF2 header.")
    magic, mode, stride, orig_len = struct.unpack(G12_HDR_FMT, blob[:G12_HDR_LEN])
    if magic != G12_MAGIC:
        raise ValueError("Invalid G12 EZF2 magic bytes.")
    if expected_n is not None and int(orig_len) != int(expected_n):
        raise ValueError(f"G12 length mismatch: expected {expected_n}, got {orig_len}.")
    if orig_len == 0:
        if len(blob) != G12_HDR_LEN:
            raise ValueError("Trailing bytes in empty G12 stream.")
        return b""

    if _G12_LIB is not None and orig_len <= (256 * 1024 * 1024):
        out = ctypes.create_string_buffer(orig_len)
        rc = _G12_LIB.eulno_g12_decode(blob, len(blob), out, orig_len)
        if rc != 0:
            raise ValueError(f"C99 G12 decode failed ({rc}).")
        return out.raw


    body = blob[G12_HDR_LEN:]
    if mode == 255:
        if len(body) != orig_len:
            raise ValueError("Raw G12 payload length mismatch.")
        return body

    unpacked = rans256_decode(body)
    if mode == 4:
        return _hash_match_decode(unpacked, orig_len)
    if mode == 3:
        if len(unpacked) != orig_len + 64:
            raise ValueError("Decoded 3D rANS length mismatch.")
        arr = np.frombuffer(unpacked, dtype=np.uint8)
        z_order = arr[:64]
        dim_x = orig_len // 4096
        usable = dim_x * 4096
        res = arr[64 : 64 + usable].reshape((dim_x, 64, 64))
        rec = np.empty_like(res)
        rec[:, 0, :] = res[:, 0, :]
        for y in range(1, 64):
            rec[:, y, :] = np.bitwise_xor(res[:, y, :], rec[:, y - 1, :])
        inv_z = np.argsort(z_order)
        return rec[:, :, inv_z].tobytes() + arr[64 + usable :].tobytes()

    if len(unpacked) != orig_len:
        raise ValueError("Decoded rANS length mismatch.")
    if mode == 0 or stride == 0:
        return unpacked

    arr = np.frombuffer(unpacked, dtype=np.uint8).copy()
    if mode == 1:
        for offset in range(stride):
            arr[offset::stride] = np.bitwise_xor.accumulate(arr[offset::stride])
        return arr.tobytes()
    if mode == 2:
        for offset in range(stride):
            lane = arr[offset::stride].astype(np.uint32)
            arr[offset::stride] = (np.cumsum(lane) & 0xFF).astype(np.uint8)
        return arr.tobytes()
    raise ValueError(f"Unknown G12 resonance mode: {mode}")


if __name__ == "__main__":
    print(f"--- G12 EZF2 V2 TEST | C99 VORTEX rANS256 ACTIVE: {HAS_VORTEX_C99} ---")
    assert decode(encode(b""), 0) == b"", "L=0 invariant failed!"

    sz = 16 * 1024 * 1024
    rng = np.random.default_rng(42)
    sample = rng.integers(0, 256, size=sz, dtype=np.uint8)
    pat = np.array([0x48, 0x89, 0x5C, 0x24, 0x08, 0x00, 0x00, 0x90], dtype=np.uint8)
    for i in range(0, sz, 32):
        sample[i : i + 8] = pat
    raw = sample.tobytes()

    t0 = time.perf_counter_ns()
    enc = encode(raw)
    t_enc_ms = max(1, (time.perf_counter_ns() - t0) // 1_000_000)

    t1 = time.perf_counter_ns()
    dec = decode(enc, sz)
    t_dec_ms = max(1, (time.perf_counter_ns() - t1) // 1_000_000)

    assert dec == raw, "Bijectivity check failed!"
    print(f"  Original : {sz:,} B | G12 EZF2 v2: {len(enc):,} B")
    print(f"  Encode   : {t_enc_ms} ms (~{(16 * 1000) // t_enc_ms} MB/s)")
    print(f"  Decode   : {t_dec_ms} ms (~{(16 * 1000) // t_dec_ms} MB/s) | 100% Bijective: True")
