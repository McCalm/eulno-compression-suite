# ==============================================================================
# FILE:         eulno_gears/rans_codec.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       Deterministic 256-Symbol & 2-State-Context rANS Entropy Core
# PROJECT:      EULNO (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.2.4 (CLEAN_MODULAR)
# DATE:         2026-11-28 23:00
#
# DESCRIPTION:  Pure-integer, patent-free range Asymmetric Numeral Systems (rANS)
#               encoder and decoder (M=4096, L=65536) with canonical frequency
#               normalization, sparse bitmask serialization, and strict bounds/state
#               invariant verification for Gears G1..G7.
# ==============================================================================

import struct
import numpy as np

MAX_SAFE_CHUNK_SIZE = 67108864  # 64 MiB RFC Section 5 ceiling
RANS256_BITS = 12
RANS256_M = 1 << RANS256_BITS
RANS256_L = 1 << 16


def normalize_freqs_256(counts: np.ndarray) -> np.ndarray:
    """Scales symbol counts purely in integer arithmetic to sum == RANS256_M (4096)."""
    freqs = np.zeros(256, dtype=np.int64)
    nz = np.flatnonzero(counts > 0)
    if len(nz) == 0:
        freqs.fill(RANS256_M // 256)
        return freqs
    total = int(counts.sum())
    scaled = np.maximum(1, (counts[nz].astype(np.int64) * RANS256_M) // total)
    freqs[nz] = scaled
    diff = RANS256_M - int(freqs.sum())
    if diff > 0:
        freqs[nz[int(np.argmax(counts[nz]))]] += diff
    elif diff < 0:
        rem = -diff
        for idx in nz[np.argsort(-freqs[nz])]:
            if freqs[idx] > 1:
                take = min(rem, int(freqs[idx]) - 1)
                freqs[idx] -= take
                rem -= take
                if rem == 0:
                    break
    return freqs


def pack_freq_table_256(freqs: np.ndarray) -> bytes:
    """Serializes active symbol frequencies using a 32-byte bitmask + uint16 entries."""
    mask = bytearray(32)
    vals = bytearray()
    for s in range(256):
        f = int(freqs[s])
        if f > 0:
            mask[s >> 3] |= (1 << (s & 7))
            vals.extend(struct.pack("<H", f))
    return bytes(mask) + bytes(vals)


def unpack_freq_table_256(blob: bytes, pos: int) -> tuple[np.ndarray, int]:
    """Deserializes and validates canonical 256-symbol rANS frequency table."""
    if pos + 32 > len(blob):
        raise ValueError("Truncated rANS-256 bitmask.")
    mask = blob[pos : pos + 32]
    pos += 32
    freqs = np.zeros(256, dtype=np.int64)
    for s in range(256):
        if (mask[s >> 3] >> (s & 7)) & 1:
            if pos + 2 > len(blob):
                raise ValueError("Truncated rANS-256 frequency entry.")
            (f,) = struct.unpack("<H", blob[pos : pos + 2])
            if f == 0:
                raise ValueError("Non-canonical zero frequency in rANS-256 table.")
            freqs[s] = f
            pos += 2
    if int(freqs.sum()) != RANS256_M:
        raise ValueError("Invalid rANS-256 frequency sum.")
    return freqs, pos


def rans256_encode(data: bytes) -> bytes:
    """Encodes a byte stream using static 0-order 256-symbol integer rANS."""
    n = len(data)
    if n == 0:
        return struct.pack("<I", 0)
    arr = np.frombuffer(data, dtype=np.uint8)
    freqs = normalize_freqs_256(np.bincount(arr, minlength=256))
    cum = np.zeros(257, dtype=np.int64)
    np.cumsum(freqs, out=cum[1:])
    state = RANS256_L
    out_words = bytearray()
    f_list = freqs.tolist()
    c_list = cum.tolist()
    syms = arr.tolist()
    for i in range(n - 1, -1, -1):
        s = syms[i]
        f, c = f_list[s], c_list[s]
        x_max = ((RANS256_L >> RANS256_BITS) << 16) * f
        while state >= x_max:
            out_words.extend(struct.pack("<H", state & 0xFFFF))
            state >>= 16
        state = ((state // f) << RANS256_BITS) + (state % f) + c
    return struct.pack("<II", n, state) + pack_freq_table_256(freqs) + bytes(out_words)
def rans256_decode(blob: bytes) -> bytes:
    """Decodes a 256-symbol integer rANS stream with strict bounds and state checks."""
    if len(blob) < 4:
        raise ValueError("Truncated rANS-256 header.")
    (n,) = struct.unpack("<I", blob[:4])
    if n == 0:
        if len(blob) != 4:
            raise ValueError("Trailing bytes in empty rANS-256 stream.")
        return b""
    if n > MAX_SAFE_CHUNK_SIZE or len(blob) < 8:
        raise ValueError("Invalid or truncated rANS-256 stream.")
    (state,) = struct.unpack("<I", blob[4:8])
    freqs, pos = unpack_freq_table_256(blob, 8)
    cum = np.zeros(257, dtype=np.int64)
    np.cumsum(freqs, out=cum[1:])
    slot2sym = np.repeat(np.arange(256, dtype=np.uint8), freqs).tolist()
    f_list = freqs.tolist()
    c_list = cum.tolist()
    stream = blob[pos:]
    s_pos = len(stream)
    out = bytearray(n)
    mask = RANS256_M - 1
    for i in range(n):
        slot = state & mask
        s = slot2sym[slot]
        out[i] = s
        state = f_list[s] * (state >> RANS256_BITS) + (slot - c_list[s])
        while state < RANS256_L and s_pos > 0:
            if s_pos < 2:
                raise ValueError("rANS-256 stream underflow.")
            s_pos -= 2
            state = (state << 16) | stream[s_pos] | (stream[s_pos + 1] << 8)
    if state != RANS256_L or s_pos != 0:
        raise ValueError("rANS-256 final state invariant failed.")
    return bytes(out)


def rans256_ctx2_encode(s0_bytes: bytes, s1_bytes: bytes, ctx_flags: np.ndarray) -> bytes:
    """Encodes two conditional symbol streams (prev==0 vs prev>0) in a single rANS state."""
    n = len(ctx_flags)
    if n == 0:
        return struct.pack("<I", 0)
    arr0 = np.frombuffer(s0_bytes, dtype=np.uint8)
    arr1 = np.frombuffer(s1_bytes, dtype=np.uint8)
    f0 = normalize_freqs_256(np.bincount(arr0, minlength=256))
    f1 = normalize_freqs_256(np.bincount(arr1, minlength=256))
    c0 = np.zeros(257, dtype=np.int64)
    c1 = np.zeros(257, dtype=np.int64)
    np.cumsum(f0, out=c0[1:])
    np.cumsum(f1, out=c1[1:])

    f0_l, c0_l = f0.tolist(), c0.tolist()
    f1_l, c1_l = f1.tolist(), c1.tolist()
    s0_l, s1_l = arr0.tolist(), arr1.tolist()
    flags_l = ctx_flags.tolist()

    i0 = len(s0_l) - 1
    i1 = len(s1_l) - 1
    state = RANS256_L
    out_words = bytearray()
    for i in range(n - 1, -1, -1):
        if flags_l[i]:
            s = s0_l[i0]
            i0 -= 1
            f, c = f0_l[s], c0_l[s]
        else:
            s = s1_l[i1]
            i1 -= 1
            f, c = f1_l[s], c1_l[s]
        x_max = ((RANS256_L >> RANS256_BITS) << 16) * f
        while state >= x_max:
            out_words.extend(struct.pack("<H", state & 0xFFFF))
            state >>= 16
        state = ((state // f) << RANS256_BITS) + (state % f) + c

    return (
        struct.pack("<II", n, state)
        + pack_freq_table_256(f0)
        + pack_freq_table_256(f1)
        + bytes(out_words)
    )


def rans256_ctx2_decode(blob: bytes) -> bytes:
    """Decodes a 2-state Markov context rANS stream (prev==0 vs prev>0) for MTF data."""
    if len(blob) < 4:
        raise ValueError("Truncated ctx2-rANS header.")
    (n,) = struct.unpack("<I", blob[:4])
    if n == 0:
        if len(blob) != 4:
            raise ValueError("Trailing bytes in empty ctx2-rANS stream.")
        return b""
    if n > MAX_SAFE_CHUNK_SIZE or len(blob) < 8:
        raise ValueError("Invalid or truncated ctx2-rANS stream.")
    (state,) = struct.unpack("<I", blob[4:8])
    f0, pos = unpack_freq_table_256(blob, 8)
    f1, pos = unpack_freq_table_256(blob, pos)
    c0 = np.zeros(257, dtype=np.int64)
    c1 = np.zeros(257, dtype=np.int64)
    np.cumsum(f0, out=c0[1:])
    np.cumsum(f1, out=c1[1:])

    slot2sym0 = np.repeat(np.arange(256, dtype=np.uint8), f0).tolist()
    slot2sym1 = np.repeat(np.arange(256, dtype=np.uint8), f1).tolist()
    f0_l, c0_l = f0.tolist(), c0.tolist()
    f1_l, c1_l = f1.tolist(), c1.tolist()

    stream = blob[pos:]
    s_pos = len(stream)
    out = bytearray(n)
    mask = RANS256_M - 1
    prev_zero = True
    for i in range(n):
        slot = state & mask
        if prev_zero:
            s = slot2sym0[slot]
            state = f0_l[s] * (state >> RANS256_BITS) + (slot - c0_l[s])
        else:
            s = slot2sym1[slot]
            state = f1_l[s] * (state >> RANS256_BITS) + (slot - c1_l[s])
        out[i] = s
        prev_zero = (s == 0)
        while state < RANS256_L and s_pos > 0:
            if s_pos < 2:
                raise ValueError("ctx2-rANS stream underflow.")
            s_pos -= 2
            state = (state << 16) | stream[s_pos] | (stream[s_pos + 1] << 8)

    if state != RANS256_L or s_pos != 0:
        raise ValueError("ctx2-rANS final state invariant failed.")
    return bytes(out)
