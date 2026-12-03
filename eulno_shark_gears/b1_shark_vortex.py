# ==============================================================================
# FILE:         eulno_shark_gears/b1_shark_vortex.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       Booster 1 (B1_SHARK_VORTEX) - Pure-Z Auto-Stride Helix + Wave Boost
# PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.2.0-beta (SHARK_VORTEX_ECR_S1_S3)
# DATE:         2026-12-03 06:20
# ==============================================================================

import ctypes
import os
import struct
import sys
import time
from numba import njit
import numpy as np

try:
    from .rans_codec import (
        MAX_SAFE_CHUNK_SIZE,
        VORTEX_C99_LIB,
        HAS_VORTEX_C99,
        rans256_encode,
        rans256_decode,
    )
except ImportError:
    PARENT_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
    if PARENT_DIR not in sys.path:
        sys.path.insert(0, PARENT_DIR)
    from eulno_shark_gears.rans_codec import (
        MAX_SAFE_CHUNK_SIZE,
        VORTEX_C99_LIB,
        HAS_VORTEX_C99,
        rans256_encode,
        rans256_decode,
    )

BOOSTER_ID = 13
BOOSTER_NAME = "B1_SHARK_VORTEX"
_SUBBLOCK_MAX = 8 * 1024 * 1024  # 8 MiB per subblock


def detect_stitched_stride(arr: np.ndarray, probe_half: int = 8192) -> int:
    """
    Pure-integer (100% Z) header-safe interior terrain & per-lane stride sensor.
    Strict ranking: 0 (Text) -> 4 (FP32) -> 2 (FP16) -> 3 (RGB24/24B) -> 1 (1B Wave/Plateau).
    """
    n = len(arr)
    if n < 256:
        return 0
    if n <= probe_half * 3:
        sample = arr
    else:
        p25 = (n // 4) & ~15
        p50 = (n // 2) & ~15
        p75 = ((n * 3) // 4) & ~15
        sample = np.concatenate((
            arr[p25 : p25 + probe_half],
            arr[p50 : p50 + probe_half],
            arr[p75 : p75 + probe_half],
        ))

    s_len = len(sample)
    counts = np.bincount(sample, minlength=256).astype(np.int64)

    # 1. Protect text/XML via pure integer cross-multiplication
    if counts[0] * 500 <= s_len:
        ascii_cnt = int(np.sum(counts[0x20:0x7F])) + int(counts[0x09] + counts[0x0A] + counts[0x0D])
        ctrl_cnt = int(np.sum(counts[0x01:0x09])) + int(np.sum(counts[0x0E:0x20])) + int(counts[0x7F])
        if ascii_cnt * 100 > 88 * s_len and ctrl_cnt * 200 < s_len:
            return 0

    s_i32 = sample.astype(np.int32)
    d1 = int(np.sum(np.abs(s_i32[1:] - s_i32[:-1])))
    if d1 == 0:
        return 4

    d4 = int(np.sum(np.abs(s_i32[4:] - s_i32[:-4])))
    d3 = int(np.sum(np.abs(s_i32[3:] - s_i32[:-3])))
    d2 = int(np.sum(np.abs(s_i32[2:] - s_i32[:-2])))
    min_lane4 = min(int(np.sum(np.abs(s_i32[k + 4 :: 4] - s_i32[k:-4:4]))) * 4 for k in range(4))
    min_lane3 = min(int(np.sum(np.abs(s_i32[k + 3 :: 3] - s_i32[k:-3:3]))) * 3 for k in range(3))
    min_lane2 = min(int(np.sum(np.abs(s_i32[k + 2 :: 2] - s_i32[k:-2:2]))) * 2 for k in range(2))

    # 2. Stride 4 (FP32 / INT32)
    if (d4 * 105 < d2 * 100 and d4 * 105 < d1 * 100) or (
        min_lane4 * 115 < d1 * 100 and min_lane4 <= min_lane2 and min_lane4 <= min_lane3
    ):
        return 4
    # 3. Stride 2 (FP16 / 16-bit PCM)
    if (d2 * 105 < d1 * 100) or (min_lane2 * 115 < d1 * 100 and min_lane2 <= min_lane3):
        return 2
    # 4. Stride 3 (RGB24 / 24-bit PCM)
    if (d3 * 105 < d1 * 100) or (min_lane3 * 115 < d1 * 100):
        return 3
    # 5. Non-text 1-byte wave/plateau stream
    return 1


def _is_noisy_column_idle(col: np.ndarray) -> bool:
    """
    Pure-integer Order-0 + Delta-1 coincidence IDLE pre-filter (100% Z).
    Bypasses rANS immediately if both raw symbols and 1st differences are uniform noise.
    """
    n = len(col)
    if n < 1024:
        return False
    probe = col[:16384] if n > 16384 else col
    m = len(probe)
    cnt0 = np.bincount(probe, minlength=256).astype(np.int64)
    coinc0 = int(np.sum(cnt0 * cnt0))
    if (25600 * coinc0) >= (103 * m * m):
        return False
    d1 = ((probe[1:].astype(np.int16) - probe[:-1].astype(np.int16)) & 0xFF).astype(np.uint8)
    cnt1 = np.bincount(d1, minlength=256).astype(np.int64)
    coinc1 = int(np.sum(cnt1 * cnt1))
    m1 = m - 1
    return (25600 * coinc1) < (104 * m1 * m1)


def _helix_involution_l1(col_bytes: np.ndarray) -> np.ndarray:
    """L1-cache local F2^4 helix involution (A^2 = I, zero unpackbits overhead)."""
    lead = ((col_bytes & 0x80) >> 1) | ((col_bytes & 0x80) >> 2) | ((col_bytes & 0x80) >> 3)
    lead |= ((col_bytes & 0x08) >> 1) | ((col_bytes & 0x08) >> 2) | ((col_bytes & 0x08) >> 3)
    return col_bytes ^ lead


def _fp32_exponent_rol1_fwd(body_quads: np.ndarray) -> np.ndarray:
    u32 = np.ascontiguousarray(body_quads).view(np.uint32)
    rot = (u32 << np.uint32(1)) | (u32 >> np.uint32(31))
    return rot.view(np.uint8)


def _fp32_exponent_rol1_inv(rot_bytes: np.ndarray) -> np.ndarray:
    u32 = np.ascontiguousarray(rot_bytes).view(np.uint32)
    orig = (u32 >> np.uint32(1)) | (u32 << np.uint32(31))
    return orig.view(np.uint8)


def _order1_integrator_fwd(arr: np.ndarray) -> tuple[np.ndarray, bytes]:
    acc = np.cumsum(arr.astype(np.uint32), dtype=np.uint32) & np.uint32(0xFF)
    out = acc.astype(np.uint8)
    return out, bytes([int(out[-1])]) if len(out) > 0 else b"\x00"


def _order1_integrator_bwd(integ: np.ndarray, final_acc: int) -> np.ndarray:
    if len(integ) == 0:
        if final_acc != 0:
            raise ValueError("Invalid Order-1 final accumulator on empty column.")
        return integ
    if int(integ[-1]) != final_acc:
        raise ValueError("Corrupt Order-1 final accumulator in B1_SHARK_VORTEX.")
    out = integ.copy()
    if len(out) > 1:
        out[1:] = ((integ[1:].astype(np.int16) - integ[:-1].astype(np.int16)) & 0xFF).astype(np.uint8)
    return out
@njit
def _wave_cascade_fwd_numba(arr: np.ndarray, stones: int) -> tuple[np.ndarray, np.ndarray]:
    cur = arr.copy()
    n = len(cur)
    hist = np.zeros((stones, 2), dtype=np.uint8)
    for s in range(stones):
        u_prev = 0
        u_curr = 0
        for i in range(n):
            u_next = (2 * u_curr - u_prev + int(cur[i])) & 0xFF
            cur[i] = np.uint8(u_next)
            u_prev = u_curr
            u_curr = u_next
        hist[s, 0] = np.uint8(u_prev)
        hist[s, 1] = np.uint8(u_curr)
    return cur, hist


@njit
def _wave_cascade_bwd_numba(wave: np.ndarray, hist: np.ndarray) -> np.ndarray:
    cur = wave.copy()
    n = len(cur)
    stones = hist.shape[0]
    for s in range(stones - 1, -1, -1):
        u_prev = int(hist[s, 0])
        u_curr = int(hist[s, 1])
        for i in range(n - 1, -1, -1):
            u_prev_prev = int(cur[i - 2]) if i >= 2 else 0
            imp = (u_curr - 2 * u_prev + u_prev_prev) & 0xFF
            cur[i] = np.uint8(imp)
            u_curr = u_prev
            u_prev = u_prev_prev
    return cur


def _encode_subblock(sub: bytes) -> bytes:
    """Encodes a single <= 8 MiB structured binary/tensor/wave subblock."""
    n = len(sub)
    if n < 256:
        return struct.pack(">BI", 0, n) + sub

    arr = np.frombuffer(sub, dtype=np.uint8)
    stride = detect_stitched_stride(arr)
    if stride not in (1, 2, 3, 4):
        return struct.pack(">BI", 0, n) + sub

    n_aligned = (n // stride) * stride
    if n_aligned < stride * 64:
        return struct.pack(">BI", 0, n) + sub

    body = arr[:n_aligned]
    tail = arr[n_aligned:].tobytes()

    use_rol1 = 0
    if stride == 4:
        c3_raw = body[3::4][:16384]
        cnt_raw = np.bincount(c3_raw, minlength=256).astype(np.int64)
        rot_body = _fp32_exponent_rol1_fwd(body)
        c3_rot = rot_body[3::4][:16384]
        cnt_rot = np.bincount(c3_rot, minlength=256).astype(np.int64)
        if int(np.sum(cnt_rot * cnt_rot)) > int(np.sum(cnt_raw * cnt_raw)):
            body = rot_body
            use_rol1 = 1

    flags_byte = stride | (use_rol1 << 4)
    sub_out = bytearray(struct.pack(">BB", flags_byte, len(tail)))
    sub_out.extend(tail)

    any_compressed = False
    for c_idx in range(stride):
        col = np.ascontiguousarray(body[c_idx::stride])
        if _is_noisy_column_idle(col):
            raw_col = col.tobytes()
            sub_out.extend(struct.pack(">BI", 0, len(raw_col)))
            sub_out.extend(raw_col)
            continue

        coupled = _helix_involution_l1(col)
        best_mode = 1
        best_blob = rans256_encode(coupled.tobytes())
        best_len = len(best_blob)
        best_hist = b""

        # c_mode = 5: Order-1 Plateau Integrator (1B history)
        o1_arr, o1_hist = _order1_integrator_fwd(coupled)
        o1_enc = rans256_encode(o1_arr.tobytes())
        if 1 + len(o1_enc) < best_len:
            best_mode = 5
            best_blob = o1_enc
            best_len = 1 + len(o1_enc)
            best_hist = o1_hist

        # Wave cascades: k=1 (mode 2), k=4 (mode 4), k=16 (mode 3, only S>=2 against 1B turbulence)
        wave_opts = ((2, 1), (4, 4), (3, 16)) if stride >= 2 else ((2, 1), (4, 4))
        for w_mode, stones in wave_opts:
            w_arr, h_arr = _wave_cascade_fwd_numba(coupled, stones)
            h_bytes = h_arr.tobytes()
            enc = rans256_encode(w_arr.tobytes())
            tot = len(h_bytes) + len(enc)
            if tot < best_len:
                best_mode = w_mode
                best_blob = enc
                best_len = tot
                best_hist = h_bytes

        if best_len >= len(col):
            raw_col = col.tobytes()
            sub_out.extend(struct.pack(">BI", 0, len(raw_col)))
            sub_out.extend(raw_col)
        else:
            any_compressed = True
            payload = best_hist + best_blob
            sub_out.extend(struct.pack(">BI", best_mode, len(payload)))
            sub_out.extend(payload)

    if not any_compressed or len(sub_out) >= n:
        return struct.pack(">BI", 0, n) + sub

    return struct.pack(">BI", 1, len(sub_out)) + bytes(sub_out)


def encode(chunk: bytes) -> bytes:
    """Continuously evaluates and encodes <= 8 MiB subblocks across heterogeneous chunks (C99 accelerated)."""
    n = len(chunk)
    if n < 256 or n > MAX_SAFE_CHUNK_SIZE:
        return chunk

    if VORTEX_C99_LIB is not None:
        dst_cap = n + 65536
        dst_buf = ctypes.create_string_buffer(dst_cap)
        rc = VORTEX_C99_LIB.eulno_vortex_encode(chunk, n, dst_buf, dst_cap)
        return dst_buf.raw[:rc] if (0 < rc < n) else chunk

    num_subs = (n + _SUBBLOCK_MAX - 1) // _SUBBLOCK_MAX
    out = bytearray(struct.pack(">H", num_subs))
    any_sub_compressed = False

    for off in range(0, n, _SUBBLOCK_MAX):
        sub = chunk[off : off + _SUBBLOCK_MAX]
        enc_sub = _encode_subblock(sub)
        if enc_sub[0] == 1:
            any_sub_compressed = True
        elif off == 0 and not any_sub_compressed:
            return chunk
        out.extend(struct.pack(">I", len(sub)))
        out.extend(enc_sub)
        if len(out) >= n:
            return chunk

    return bytes(out) if (any_sub_compressed and len(out) < n) else chunk


def _decode_subblock(sub_mode: int, blob: bytes, expected_len: int) -> bytes:
    """Decodes a single B1_SHARK_VORTEX subblock with strict bounds & length guards."""
    if sub_mode == 0:
        if len(blob) != expected_len:
            raise ValueError("B1_SHARK_VORTEX raw subblock length mismatch.")
        return blob
    if sub_mode != 1 or len(blob) < 2:
        raise ValueError("Invalid B1_SHARK_VORTEX subblock header.")

    flags_byte, tail_len = struct.unpack(">BB", blob[:2])
    stride = flags_byte & 0x0F
    use_rol1 = (flags_byte >> 4) & 0x01
    if (flags_byte & 0xE0) != 0 or stride not in (1, 2, 3, 4):
        raise ValueError("Invalid B1_SHARK_VORTEX flags or stride.")
    if use_rol1 == 1 and stride != 4:
        raise ValueError("Invalid ROL-1 flag for non-4-byte stride.")

    pos = 2
    if tail_len > len(blob) - pos:
        raise ValueError("Truncated B1_SHARK_VORTEX tail.")
    tail = blob[pos : pos + tail_len]
    pos += tail_len

    n_aligned = (expected_len // stride) * stride
    if n_aligned + tail_len != expected_len or n_aligned < stride * 64:
        raise ValueError("B1_SHARK_VORTEX alignment mismatch with expected_len.")
    col_len = n_aligned // stride
    rebuilt = np.empty(n_aligned, dtype=np.uint8)

    for c_idx in range(stride):
        if pos > len(blob) - 5:
            raise ValueError("Truncated B1_SHARK_VORTEX column header.")
        c_mode, pay_len = struct.unpack(">BI", blob[pos : pos + 5])
        pos += 5
        if pay_len == 0 or pay_len > len(blob) - pos:
            raise ValueError("Invalid or truncated B1_SHARK_VORTEX column payload.")
        pay = blob[pos : pos + pay_len]
        pos += pay_len

        if c_mode == 0:
            if len(pay) != col_len:
                raise ValueError("IDLE column length mismatch.")
            rebuilt[c_idx::stride] = np.frombuffer(pay, dtype=np.uint8)
        elif c_mode == 1:
            dec_raw = rans256_decode(pay)
            if len(dec_raw) != col_len:
                raise ValueError("Decoded helix column length mismatch.")
            rebuilt[c_idx::stride] = _helix_involution_l1(np.frombuffer(dec_raw, dtype=np.uint8))
        elif c_mode in (2, 3, 4):
            stones = 1 if c_mode == 2 else (4 if c_mode == 4 else 16)
            hlen = stones * 2
            if len(pay) <= hlen:
                raise ValueError("Truncated wave history in B1_SHARK_VORTEX.")
            h_rec = np.frombuffer(pay[:hlen], dtype=np.uint8).reshape((stones, 2))
            w_raw = rans256_decode(pay[hlen:])
            if len(w_raw) != col_len:
                raise ValueError("Decoded wave column length mismatch.")
            dec_coupled = _wave_cascade_bwd_numba(np.frombuffer(w_raw, dtype=np.uint8), h_rec)
            rebuilt[c_idx::stride] = _helix_involution_l1(dec_coupled)
        elif c_mode == 5:
            if len(pay) <= 1:
                raise ValueError("Truncated Order-1 history in B1_SHARK_VORTEX.")
            o1_raw = rans256_decode(pay[1:])
            if len(o1_raw) != col_len:
                raise ValueError("Decoded Order-1 column length mismatch.")
            dec_coupled = _order1_integrator_bwd(np.frombuffer(o1_raw, dtype=np.uint8), pay[0])
            rebuilt[c_idx::stride] = _helix_involution_l1(dec_coupled)
        else:
            raise ValueError(f"Unknown B1_SHARK_VORTEX column mode: {c_mode}")

    if pos != len(blob):
        raise ValueError("Trailing bytes in B1_SHARK_VORTEX subblock.")

    if use_rol1 == 1:
        rebuilt = _fp32_exponent_rol1_inv(rebuilt)

    return rebuilt.tobytes() + tail


def decode(blob: bytes, expected_len: int) -> bytes:
    """Decodes multi-subblock B1_SHARK_VORTEX Big-Endian stream (C99 accelerated)."""
    if expected_len < 0 or expected_len > MAX_SAFE_CHUNK_SIZE or len(blob) < 2:
        raise ValueError("Invalid B1_SHARK_VORTEX outer stream bounds.")

    if VORTEX_C99_LIB is not None:
        dst_buf = ctypes.create_string_buffer(expected_len)
        rc = VORTEX_C99_LIB.eulno_vortex_decode(blob, len(blob), dst_buf, expected_len)
        if rc != 0:
            raise ValueError(f"C99 B1_SHARK_VORTEX decode failed (rc={rc}).")
        return dst_buf.raw

    (num_subs,) = struct.unpack(">H", blob[:2])
    expected_subs = (expected_len + _SUBBLOCK_MAX - 1) // _SUBBLOCK_MAX
    if num_subs == 0 or num_subs != expected_subs:
        raise ValueError("B1_SHARK_VORTEX subblock count mismatch.")

    pos = 2
    out = bytearray()
    for _ in range(num_subs):
        if pos > len(blob) - 9:
            raise ValueError("Truncated B1_SHARK_VORTEX subblock frame.")
        sub_orig_len, sub_mode, sub_pay_len = struct.unpack(">IBI", blob[pos : pos + 9])
        pos += 9
        if sub_orig_len == 0 or sub_orig_len > _SUBBLOCK_MAX or sub_pay_len > len(blob) - pos:
            raise ValueError("Invalid B1_SHARK_VORTEX subblock dimensions.")
        sub_pay = blob[pos : pos + sub_pay_len]
        pos += sub_pay_len
        out.extend(_decode_subblock(sub_mode, sub_pay, sub_orig_len))

    if pos != len(blob) or len(out) != expected_len:
        raise ValueError("B1_SHARK_VORTEX total decoded length mismatch.")

    return bytes(out)


def _decode_python_reference(blob: bytes, expected_len: int) -> bytes:
    """Pure-Python decoder reference used for C99 <-> Python cross-parity verification."""
    (num_subs,) = struct.unpack(">H", blob[:2])
    pos = 2
    out = bytearray()
    for _ in range(num_subs):
        sub_orig_len, sub_mode, sub_pay_len = struct.unpack(">IBI", blob[pos : pos + 9])
        pos += 9
        out.extend(_decode_subblock(sub_mode, blob[pos : pos + sub_pay_len], sub_orig_len))
        pos += sub_pay_len
    return bytes(out)


def _encode_python_reference(chunk: bytes) -> bytes:
    """Pure-Python encoder reference used for C99 <-> Python cross-parity verification."""
    n = len(chunk)
    num_subs = (n + _SUBBLOCK_MAX - 1) // _SUBBLOCK_MAX
    out = bytearray(struct.pack(">H", num_subs))
    for off in range(0, n, _SUBBLOCK_MAX):
        sub = chunk[off : off + _SUBBLOCK_MAX]
        enc_sub = _encode_subblock(sub)
        out.extend(struct.pack(">I", len(sub)))
        out.extend(enc_sub)
    return bytes(out)


if __name__ == "__main__":
    t0 = time.time()
    try:
        print("==================================================================")
        print("EULNO SHARK SELF-TEST & ECR ABNAHME: B1_SHARK_VORTEX v1.2.0-beta")
        print("==================================================================")

        rng = np.random.default_rng(12345)
        for edge_len in (0, 1, 255, 257, 4099):
            edge_data = (rng.integers(0, 64, size=edge_len, dtype=np.uint8)).tobytes()
            enc_e = encode(edge_data)
            if enc_e != edge_data:
                assert decode(enc_e, edge_len) == edge_data
        print("[1/7] Edge-Cases (0 B, 1 B, 255 B, 257 B, 4099 B)  : PASS")

        xml_txt = (b"<page><title>Euler &amp; Noether</title><text>Symmetry 12345</text></page>\n" * 600)
        assert encode(xml_txt) == xml_txt
        print("[2/7] Text / XML Bypass-Schutz (Stride 0)          : PASS")

        noise = rng.integers(0, 256, size=65536, dtype=np.uint8).tobytes()
        assert encode(noise) == noise
        print("[3/7] High-Entropy Order-0 + Delta-1 IDLE-Guard    : PASS")

        # 4. Stride S=1: Nicht-textueller 1-Byte Wellen-/Plateau-Datensatz
        t_axis = np.arange(65536, dtype=np.int64)
        wave_1b = ((np.sin(t_axis / 18.0) * 60.0 + 128.0).astype(np.int64) & 0xFF).astype(np.uint8).tobytes()
        enc_s1 = encode(wave_1b)
        assert len(enc_s1) < len(wave_1b) and decode(enc_s1, len(wave_1b)) == wave_1b
        print(f"[4/7] Stride S=1 (1B Wave/Plateau: {len(enc_s1)/len(wave_1b)*100:.2f}%)         : PASS")

        # 5. Stride S=3: Unkomprimiertes 24-Bit RGB24-Bild (256x256x3 + 1B Tail)
        y_grid, x_grid = np.mgrid[0:256, 0:256]
        rgb24 = np.stack(((x_grid + y_grid) & 0xFF, (x_grid * 2) & 0xFF, (y_grid * 2) & 0xFF), axis=-1).astype(np.uint8).tobytes() + b"\x7F"
        enc_s3 = encode(rgb24)
        assert len(enc_s3) < len(rgb24) and decode(enc_s3, len(rgb24)) == rgb24
        print(f"[5/7] Stride S=3 (RGB24 24-Bit: {len(enc_s3)/len(rgb24)*100:.2f}%)            : PASS")

        # 6. Stride S=4: FP32 Tensor + C99 <-> Python Kreuzparitaet ueber alle Strides S in {1, 2, 3, 4}
        steps = rng.normal(0.0, 0.002, size=65536).astype(np.float32)
        fp32_s4 = np.cumsum(steps).astype(np.float32).tobytes()
        fp16_s2 = np.cumsum(rng.integers(-3, 4, size=65536, dtype=np.int16)).astype(np.int16).tobytes()
        for label, sample_bytes in (("S=1", wave_1b), ("S=2", fp16_s2), ("S=3", rgb24), ("S=4", fp32_s4)):
            c_enc = encode(sample_bytes)
            py_enc = _encode_python_reference(sample_bytes)
            assert _decode_python_reference(c_enc, len(sample_bytes)) == sample_bytes, f"C99->Py Paritaet {label}!"
            assert decode(py_enc, len(sample_bytes)) == sample_bytes, f"Py->C99 Paritaet {label}!"
        print("[6/7] C99 <-> Python Kreuzparitaet (S in {1,2,3,4}): PASS")

        # 7. Decoder Bounds & Integrity Guards
        fuzz_ok = True
        for bad_blob, exp_l in ((b"", 100), (b"\xFF\x00", 1024), (enc_s3[:-3], len(rgb24)), (enc_s3 + b"\x00", len(rgb24))):
            try:
                decode(bad_blob, exp_l)
                fuzz_ok = False
            except ValueError:
                pass
        assert fuzz_ok
        print("[7/7] Decoder Bounds & Overflow Guards             : PASS")
        print(f"==================================================================\nAlle 7 Abnahme-Tests in {time.time() - t0:.2f}s bestanden.")
    except Exception as exc:
        print(f"[ERROR] {exc}")
        sys.exit(1)
