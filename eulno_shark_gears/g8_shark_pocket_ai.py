# ==============================================================================
# FILE:         eulno_shark_gears/g8_shark_pocket_ai.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       Gear 8 (G8_POCKET_AI_V63) - 17-Expert Knowledge-Tetrahedron Bit-Mixer
# PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.3.0 (SHARK_FAST_CORE)
# DATE:         2026-12-01 05:38
#
# DESCRIPTION:  C99 native bridge (eulno_shark_fast_core.dll/.so v6.3.1) with 1:1 bit-
#               identical pure-integer Python fallback (Byte<->Rank bijection,
#               Top-512 couplings, 2nd-derivative Apex E_PYR, 4-slot 8KB LZP,
#               2-stage Logit-APM, static NumPy O(1) arena, and binary rANS).
# ==============================================================================


import os
import math
import struct
import ctypes
import numpy as np
from .rans_codec import MAX_SAFE_CHUNK_SIZE

GEAR_ID = 8
GEAR_NAME = "G8_POCKET_AI_V63"
RANS_B_BITS = 12
RANS_B_M = 4096
RANS_B_L = 65536
G8_SUBBLOCK_MAX = MAX_SAFE_CHUNK_SIZE
G8_VALID_STRIDES = (1, 2, 4, 8, 16, 32, 64)
G8_VALID_SCALES = (1, 2, 4, 16)


def _load_c99_core():
    gear_dir = os.path.dirname(os.path.abspath(__file__))
    cmd_dir = os.path.dirname(gear_dir)
    project_dir = os.path.dirname(cmd_dir)
    dll_dir = os.path.join(project_dir, "dll")
    local_dll_dir = os.path.join(os.getcwd(), "dll")
    for name in ("eulno_shark_fast_core.dll", "eulno_shark_fast_core.so"):
        for base in (dll_dir, local_dll_dir, cmd_dir, gear_dir, os.getcwd()):
            path = os.path.join(base, name)
            if os.path.isfile(path):
                try:
                    lib = ctypes.CDLL(path)
                    lib.eulno_g8_v51_encode.argtypes = (
                        ctypes.c_char_p, ctypes.c_int32, ctypes.c_uint8, ctypes.c_uint8,
                        ctypes.c_char_p, ctypes.c_int32, ctypes.POINTER(ctypes.c_uint32),
                    )
                    lib.eulno_g8_v51_encode.restype = ctypes.c_int32
                    lib.eulno_g8_v51_decode.argtypes = (
                        ctypes.c_char_p, ctypes.c_int32, ctypes.c_uint8, ctypes.c_uint8,
                        ctypes.c_uint32, ctypes.c_char_p, ctypes.c_int32,
                    )
                    lib.eulno_g8_v51_decode.restype = ctypes.c_int32
                    return lib
                except Exception:
                    continue
    return None


_C99_LIB = _load_c99_core()
HAS_C99_CORE = _C99_LIB is not None


def _build_luts():
    stretch = tuple(
        max(-2047, min(2047, int(round(256.0 * math.log((max(1, min(4095, p)) / 4096.0) / (1.0 - max(1, min(4095, p)) / 4096.0))))))
        for p in range(4096)
    )
    squash = tuple(
        max(1, min(4095, int(round((1.0 / (1.0 + math.exp(-((idx - 2048) / 256.0)))) * 4096.0))))
        for idx in range(4096)
    )
    laplace = tuple(
        max(1, min(4095, (((code & 255) << 12) + 2048) // ((code >> 8) + (code & 255) + 1)))
        for code in range(65536)
    )
    char_type = tuple(
        2 if (48 <= b <= 57) else (1 if ((65 <= b <= 90) or (97 <= b <= 122) or b == 95 or b >= 128) else 0)
        for b in range(256)
    )
    return stretch, squash, laplace, char_type


STRETCH_LUT, SQUASH_LUT, LAPLACE_LUT, CHAR_TYPE_LUT = _build_luts()

# Static O(1) reusable NumPy arena for Python fallback (avoids 150 MB Python list overhead)
_PY_APM_INIT = np.clip(np.arange(33, dtype=np.uint16) * 128, 1, 4095)
_PY_APM1 = np.empty((65536, 33), dtype=np.uint16)
_PY_APM2 = np.empty((262144, 33), dtype=np.uint16)
_PY_LZP_TBL = np.full((1 << 21) * 4, -1, dtype=np.int32)
def detect_dominant_stride(arr: np.ndarray) -> int:
    """Finds dominant byte periodicity stride in {1, 2, 4, 8, 16, 32, 64}."""
    n = len(arr)
    if n < 128:
        return 1
    best_s, best_zeros = 1, -1
    sample = arr[: min(n, 32768)]
    for s in G8_VALID_STRIDES:
        if len(sample) <= s:
            continue
        z = int(np.count_nonzero(sample[s:] == sample[:-s]))
        if z > best_zeros:
            best_zeros, best_s = z, s
    return best_s


def _clamp_i(v: int, lo: int, hi: int) -> int:
    return lo if v < lo else (hi if v > hi else v)


def _bump_cap(tbl: bytearray, idx: int, bit: int, cap: int) -> None:
    off = (idx << 1) + bit
    val = tbl[off]
    if val < cap:
        tbl[off] = val + 1
    else:
        tbl[idx << 1] = (tbl[idx << 1] + 1) >> 1
        tbl[(idx << 1) + 1] = (tbl[(idx << 1) + 1] + 1) >> 1


def _probe_match(cand: int, idx: int, hist: bytearray, b1: int, b2: int, max_d: int) -> int:
    if cand < 6 or cand >= idx or hist[cand - 1] != b1 or hist[cand - 2] != b2:
        return 0
    m_len = 2
    while m_len < max_d and cand - m_len - 1 >= 0 and hist[cand - m_len - 1] == hist[idx - m_len - 1]:
        m_len += 1
    return m_len


def _build_tetra_header(src: bytes, c1_tbl: bytearray, coupled_map: bytearray) -> tuple[bytes, bytearray, bytearray]:
    """Builds exact v6.3.0 Knowledge-Tetrahedron header (Byte<->Rank + Top-512 couplings)."""
    arr = np.frombuffer(src, dtype=np.uint8)
    cnt = np.bincount(arr, minlength=256).tolist()
    b2r = bytearray(256)
    r2b = bytearray(256)
    used = list(False for _ in range(256))
    n_act = 0
    for _ in range(256):
        best_b, best_c = -1, 0
        for b in range(256):
            if not used[b] and cnt[b] > best_c:
                best_c, best_b = cnt[b], b
        if best_b < 0:
            break
        used[best_b] = True
        b2r[best_b] = n_act
        r2b[n_act] = best_b
        n_act += 1

    pcnt = list(0 for _ in range(65536))
    if len(src) > 1:
        codes = (arr[:-1].astype(np.uint32) << 8) | arr[1:].astype(np.uint32)
        for code, c_val in enumerate(np.bincount(codes, minlength=65536).tolist()):
            pcnt[code] = c_val

    p_used = list(False for _ in range(65536))
    p_buf = bytearray()
    n_pairs = 0
    for _ in range(512):
        best_code, best_pc = -1, 0
        for code in range(65536):
            if not p_used[code] and pcnt[code] > best_pc:
                bp = code >> 8
                if cnt[bp] >= 8 and (pcnt[code] * 100 // cnt[bp]) >= 35:
                    best_pc, best_code = pcnt[code], code
        if best_code < 0:
            break
        p_used[best_code] = True
        coupled_map[best_code] = 1
        bp, bn = best_code >> 8, best_code & 0xFF
        bst = max(8, min(120, (best_pc * 120) // cnt[bp]))
        p_buf.extend((bp, bn, bst))
        n_pairs += 1
        rn = b2r[bn]
        partial = 1
        for shift in range(7, -1, -1):
            bit = (rn >> shift) & 1
            ix = ((bp << 8) | partial) << 1
            c1_tbl[ix + bit] = min(200, c1_tbl[ix + bit] + bst)
            if c1_tbl[ix + (1 - bit)] == 0:
                c1_tbl[ix + (1 - bit)] = 1
            partial = (partial << 1) | bit

    hdr = struct.pack("<HH", n_act, n_pairs) + bytes(r2b[:n_act]) + bytes(p_buf)
    return hdr, b2r, r2b[:n_act]
def _py_v63_core(
    src_or_dst: bytearray, n: int, stride: int, scale: int,
    b2r: bytearray, r2b: bytearray, c1: bytearray, coupled_map: bytearray,
    is_decode: bool, stream: bytes = b"", hdr_len: int = 0, init_state: int = RANS_B_L
) -> tuple[int, bytes]:
    """1:1 bit-identical Python twin of C99 eulno_fast_core.c v6.3.0."""
    c2_m, c3_m = ((1 << 18) * scale) - 1, ((1 << 19) * scale) - 1
    c4_m, c6_m = ((1 << 20) * scale) - 1, ((1 << 20) * scale) - 1
    csk_m, cw_m = ((1 << 19) * scale) - 1, ((1 << 19) * scale) - 1
    mt_m, lzp_m = ((1 << 18) * scale) - 1, (1 << 21) - 1

    c0 = bytearray(256 * 2)
    c2, c3 = bytearray((c2_m + 1) * 2), bytearray((c3_m + 1) * 2)
    c4, c6 = bytearray((c4_m + 1) * 2), bytearray((c6_m + 1) * 2)
    cs, cskip = bytearray(65536 * 2), bytearray((csk_m + 1) * 2)
    cw, cwp = bytearray((cw_m + 1) * 2), bytearray((cw_m + 1) * 2)
    pyr = bytearray(65536 * 2)
    ind1_st, ind2_st, ind4_st = bytearray(65536), bytearray(c2_m + 1), bytearray(c4_m + 1)
    ind_cnt = bytearray(256 * 2)
    m_ring = np.full((mt_m + 1) * 4, -1, dtype=np.int32)
    _PY_LZP_TBL.fill(-1)
    _PY_APM1[:] = _PY_APM_INIT
    _PY_APM2[:] = _PY_APM_INIT
    lzp_tbl, apm1, apm2 = _PY_LZP_TBL, _PY_APM1, _PY_APM2
    w_all = list(list(82 if k == 13 else (86 if k == 14 else (102 if k == 16 else 56)) for k in range(17)) for _ in range(64))

    n_act = len(r2b)
    wh = pwh = wlen = nlen = wfirst = 0
    surprise_ema = 1400
    act_p1 = act_p2 = lzp_p = -1
    act_l1 = act_l2 = lzp_l = 0
    bits_buf = bytearray(n * 8) if not is_decode else b""
    p1s_buf = np.zeros(n * 8, dtype=np.uint16) if not is_decode else None
    state, pos, mask = init_state, len(stream), RANS_B_M - 1
    stretch, squash, laplace, cl_lut = STRETCH_LUT, SQUASH_LUT, LAPLACE_LUT, CHAR_TYPE_LUT
    lk = list(0 for _ in range(17))

    for idx in range(n):
        b1 = src_or_dst[idx - 1] if idx >= 1 else 0
        b2 = src_or_dst[idx - 2] if idx >= 2 else 0
        b3 = src_or_dst[idx - 3] if idx >= 3 else 0
        b4 = src_or_dst[idx - 4] if idx >= 4 else 0
        b5 = src_or_dst[idx - 5] if idx >= 5 else 0
        b6 = src_or_dst[idx - 6] if idx >= 6 else 0
        b7 = src_or_dst[idx - 7] if idx >= 7 else 0
        b8 = src_or_dst[idx - 8] if idx >= 8 else 0
        bs = src_or_dst[idx - stride] if idx >= stride else 0
        max_d = 512 if surprise_ema < 950 else (256 if surprise_ema < 1650 else 64)
        apm_sh = 4 if surprise_ema < 950 else (5 if surprise_ema < 1650 else 6)
        cnt_cap = 160 if surprise_ema > 1450 else 254

        if act_p1 >= 0:
            if src_or_dst[act_p1] == b1 and act_l1 < max_d:
                act_p1 += 1; act_l1 += 1
            else:
                act_p1 = -1; act_l1 = 0
        if act_p2 >= 0:
            if src_or_dst[act_p2] == b1 and act_l2 < max_d:
                act_p2 += 1; act_l2 += 1
            else:
                act_p2 = -1; act_l2 = 0
        if lzp_p >= 0:
            if src_or_dst[lzp_p] == b1 and lzp_l < 8192:
                lzp_p += 1; lzp_l += 1
            else:
                lzp_p = -1; lzp_l = 0

        if idx >= 8:
            sig8 = (b8 << 56) | (b7 << 48) | (b6 << 40) | (b5 << 32) | (b4 << 24) | (b3 << 16) | (b2 << 8) | b1
            lbase = ((((sig8 * 11400714819323198485) & 0xFFFFFFFFFFFFFFFF) >> 43) & lzp_m) << 2
            for si in range(4):
                lc = int(lzp_tbl[lbase + si])
                if lzp_p < 0 and 8 <= lc < idx and src_or_dst[lc - 1] == b1 and src_or_dst[lc - 2] == b2 and src_or_dst[lc - 3] == b3 and src_or_dst[lc - 4] == b4:
                    lzp_p, lzp_l = lc, 8
            lzp_tbl[lbase + 3] = lzp_tbl[lbase + 2]
            lzp_tbl[lbase + 2] = lzp_tbl[lbase + 1]
            lzp_tbl[lbase + 1] = lzp_tbl[lbase]
            lzp_tbl[lbase] = idx

        m1_ref, m2_ref, m3_ref = act_p1, act_p2, lzp_p
        m1_len, m2_len, m3_len = act_l1, act_l2, lzp_l
        if idx >= 6:
            mh = (((b4 * 97531) ^ (b3 * 1315423911) ^ (b2 * 2654435761) ^ (b1 * 2246822519)) & 0xFFFFFFFF) & mt_m
            rbase = mh << 2
            w_slot, w_len = 0, 1 << 20
            for s in range(4):
                cand = int(m_ring[rbase + s])
                clen = _probe_match(cand, idx, src_or_dst, b1, b2, max_d)
                if clen < w_len:
                    w_len, w_slot = clen, s
                if clen > m1_len:
                    m2_len, m2_ref, m1_len, m1_ref = m1_len, m1_ref, clen, cand
                elif clen > m2_len and cand != m1_ref:
                    m2_len, m2_ref = clen, cand
            m_ring[rbase + w_slot] = idx
        act_p1, act_l1, act_p2, act_l2 = m1_ref, m1_len, m2_ref, m2_len
        r1 = b2r[b1] if idx >= 1 else 0
        r2 = b2r[b2] if idx >= 2 else 0
        r3 = b2r[b3] if idx >= 3 else 0
        d1_now, d1_prev = r1 - r2, r2 - r3
        d2_raw = d1_now - d1_prev
        d2_cat = 0 if d2_raw <= -8 else (1 if d2_raw >= 8 else (2 if (abs(d1_now) <= 2 and abs(d1_prev) <= 2) else 3))
        apex_base = (_clamp_i(r1 >> 2, 0, 15) << 12) | ((_clamp_i(d1_now, -7, 7) + 7) << 8) | (d2_cat << 6) | (coupled_map[(b2 << 8) | b1] << 5)

        h2 = (((b2 * 1315423911) ^ (b1 * 2654435761)) & 0xFFFFFFFF) & c2_m
        h3 = (((b3 * 97531) ^ h2) & 0xFFFFFFFF) & c3_m
        h4 = (((b4 * 19349663) ^ h3) & 0xFFFFFFFF) & c4_m
        h6 = (((b6 * 83492791) ^ (b5 * 73856093) ^ h4) & 0xFFFFFFFF) & c6_m
        hsk = (((b5 * 19349663) ^ (b3 * 1315423911) ^ (b1 * 2654435761)) & 0xFFFFFFFF) & csk_m
        wh_base = (((nlen * 2654435761) ^ (b1 * 97531)) if nlen > 0 else ((wh >> 13) ^ (wfirst * 19349663))) & 0xFFFFFFFF
        wp_base = ((((pwh * 2654435761) ^ wh ^ (wlen * 97531) ^ (wfirst * 1315423911)) & 0xFFFFFFFF) >> 13)
        skip_learn = (m3_len >= 12)
        w = w_all[(((b1 >> 4) << 2) | ((cl_lut[b1] & 1) << 1) | (1 if (m1_len > 0 or m3_len > 0) else 0)) & 63]
        partial = 1
        rec_rank = 0
        rank_val = b2r[src_or_dst[idx]] if not is_decode else 0
        base_bit = idx * 8

        for shift in range(7, -1, -1):
            min_r = (partial & ((1 << (7 - shift)) - 1)) << (shift + 1)
            if min_r + (1 << shift) >= n_act:
                bit = (rank_val >> shift) & 1 if not is_decode else 0
                if not is_decode:
                    bits_buf[base_bit + (7 - shift)] = bit
                partial = (partial << 1) | bit
                rec_rank = (rec_rank << 1) | bit
                continue
            i0, i1 = partial, (b1 << 8) | partial
            i2, i3, i4 = (h2 ^ partial) & c2_m, (h3 ^ partial) & c3_m, (h4 ^ partial) & c4_m
            i6, isk = (h6 ^ partial) & c6_m, (hsk ^ partial) & csk_m
            is_idx, iw, iwp = (bs << 8) | partial, (wh_base ^ partial) & cw_m, (wp_base ^ partial) & cw_m
            ipyr = (apex_base ^ partial) & 65535
            ih1, ih2, ih4 = ind1_st[i1], ind2_st[i2], ind4_st[i4]

            for ei, (tb, ix) in enumerate(((c0, i0), (c1, i1), (c2, i2), (c3, i3), (c4, i4), (c6, i6), (cs, is_idx), (cskip, isk), (cw, iw), (cwp, iwp), (ind_cnt, ih1), (ind_cnt, ih2), (ind_cnt, ih4), (pyr, ipyr))):
                lk[ei] = stretch[laplace[(tb[ix << 1] << 8) | tb[(ix << 1) + 1]]]
            cur_pref = partial & ((1 << (7 - shift)) - 1)
            lk[14] = 0
            lk[15] = 0
            lk[16] = 0
            if m1_ref >= 0:
                rr = b2r[src_or_dst[m1_ref]]
                if (rr >> (shift + 1)) == cur_pref:
                    c = _clamp_i(300 + m1_len * 75, 0, 2040); lk[14] = c if ((rr >> shift) & 1) else -c
                else:
                    m1_ref = -1
            if m2_ref >= 0:
                br = b2r[src_or_dst[m2_ref]]
                if (br >> (shift + 1)) == cur_pref:
                    c = _clamp_i(240 + m2_len * 65, 0, 1900); lk[15] = c if ((br >> shift) & 1) else -c
                else:
                    m2_ref = -1
            if m3_ref >= 0:
                lr = b2r[src_or_dst[m3_ref]]
                if (lr >> (shift + 1)) == cur_pref:
                    c = _clamp_i(520 + m3_len * 95, 0, 2047); lk[16] = c if ((lr >> shift) & 1) else -c
                else:
                    m3_ref = -1; lzp_p = -1; lzp_l = 0

            acc = sum(w[k] * lk[k] for k in range(17))
            p_raw = squash[_clamp_i((acc >> 8) + 2048, 0, 4095)]
            q1 = p_raw >> 7
            rem1, p1_a, p1_b = p_raw & 127, int(apm1[i1, q1]), int(apm1[i1, q1 + 1])
            p_apm1 = (p1_a * (128 - rem1) + p1_b * rem1) >> 7
            ctx2_apm = (((h2 & 0x3FF) ^ ((wh >> 16) & 0x3FF)) << 8) | partial
            q2 = p_apm1 >> 7
            rem2, p2_a, p2_b = p_apm1 & 127, int(apm2[ctx2_apm, q2]), int(apm2[ctx2_apm, q2 + 1])
            p_apm2 = (p2_a * (128 - rem2) + p2_b * rem2) >> 7
            p_fin = squash[_clamp_i(((stretch[p_raw] + stretch[p_apm1] + 2 * stretch[p_apm2]) >> 2) + 2048, 0, 4095)]

            if not is_decode:
                bit = (rank_val >> shift) & 1
                bits_buf[base_bit + (7 - shift)] = bit
                p1s_buf[base_bit + (7 - shift)] = p_fin
            else:
                p0 = RANS_B_M - p_fin
                slot = state & mask
                if slot < p0:
                    bit, state = 0, p0 * (state >> RANS_B_BITS) + slot
                else:
                    bit, state = 1, p_fin * (state >> RANS_B_BITS) + (slot - p0)
                while state < RANS_B_L and pos > hdr_len:
                    if pos < hdr_len + 2:
                        raise ValueError("G8 rANS stream underflow.")
                    pos -= 2
                    state = (state << 16) | stream[pos] | (stream[pos + 1] << 8)

            target = 4095 if bit else 1
            err = target - p_raw
            surprise_ema += (abs(err) - surprise_ema) >> 5
            if not skip_learn:
                for tb, ix in ((c0, i0), (c1, i1), (c2, i2), (c3, i3), (c4, i4), (c6, i6), (cs, is_idx), (cskip, isk), (cw, iw), (cwp, iwp), (pyr, ipyr), (ind_cnt, ih1), (ind_cnt, ih2), (ind_cnt, ih4)):
                    _bump_cap(tb, ix, bit, cnt_cap)
            ind1_st[i1], ind2_st[i2], ind4_st[i4] = ((ih1 << 1) | bit) & 0xFF, ((ih2 << 1) | bit) & 0xFF, ((ih4 << 1) | bit) & 0xFF
            apm1[i1, q1] = _clamp_i(p1_a + ((target - p1_a) >> apm_sh), 1, 4095)
            apm1[i1, q1 + 1] = _clamp_i(p1_b + ((target - p1_b) >> apm_sh), 1, 4095)
            apm2[ctx2_apm, q2] = _clamp_i(p2_a + ((target - p2_a) >> (apm_sh + 1)), 1, 4095)
            apm2[ctx2_apm, q2 + 1] = _clamp_i(p2_b + ((target - p2_b) >> (apm_sh + 1)), 1, 4095)
            for k in range(17):
                if lk[k] != 0:
                    w[k] = _clamp_i(w[k] + ((err * lk[k]) >> 17), -4096, 4096)
            partial = (partial << 1) | bit
            rec_rank = (rec_rank << 1) | bit
        bv_fin = src_or_dst[idx] if not is_decode else r2b[rec_rank]
        if is_decode:
            src_or_dst[idx] = bv_fin
        ct = cl_lut[bv_fin]
        if ct == 2:
            nlen += 1
            if wh != 0:
                pwh, wh, wlen, wfirst = wh, 0, 0, 0
        elif ct == 1:
            if wlen == 0:
                wfirst = bv_fin
            wh = ((wh * 16777619) ^ bv_fin) & 0xFFFFFFFF
            wlen += 1; nlen = 0
        else:
            if wh != 0:
                pwh = wh
            wh = wlen = nlen = wfirst = 0

    if is_decode:
        if state != RANS_B_L or pos != hdr_len:
            raise ValueError("G8 rANS final state invariant failed.")
        return 0, bytes(src_or_dst)

    out_words = bytearray()
    p1_list = p1s_buf.tolist()
    for i in range(n * 8 - 1, -1, -1):
        p1 = p1_list[i]
        if p1 == 0:
            continue
        bit = bits_buf[i]
        f = p1 if bit else (RANS_B_M - p1)
        c = (RANS_B_M - p1) if bit else 0
        x_max = ((RANS_B_L >> RANS_B_BITS) << 16) * f
        while state >= x_max:
            out_words.extend(struct.pack("<H", state & 0xFFFF))
            state >>= 16
        state = ((state // f) << RANS_B_BITS) + (state % f) + c
    return state, bytes(out_words)


def _py_encode_subblock(sub: bytes, stride: int, scale: int) -> tuple[int, bytes]:
    c1 = bytearray(65536 * 2)
    coupled = bytearray(65536)
    hdr, b2r, r2b_act = _build_tetra_header(sub, c1, coupled)
    st, payload = _py_v63_core(bytearray(sub), len(sub), stride, scale, b2r, r2b_act, c1, coupled, False)
    return st, hdr + payload


def _py_decode_subblock(stream: bytes, stride: int, scale: int, init_st: int, expected_n: int) -> bytes:
    if len(stream) < 4:
        raise ValueError("Truncated G8 tetra header.")
    n_act, n_pairs = struct.unpack("<HH", stream[:4])
    hdr_len = 4 + n_act + n_pairs * 3
    if n_act <= 0 or n_act > 256 or n_pairs > 512 or len(stream) < hdr_len:
        raise ValueError("Invalid G8 tetra header bounds.")
    r2b = bytearray(stream[4 : 4 + n_act])
    b2r = bytearray(256)
    for r, b in enumerate(r2b):
        b2r[b] = r
    c1 = bytearray(65536 * 2)
    coupled = bytearray(65536)
    p_off = 4 + n_act
    for k in range(n_pairs):
        bp, bn, bst = stream[p_off + k * 3], stream[p_off + k * 3 + 1], stream[p_off + k * 3 + 2]
        coupled[(bp << 8) | bn] = 1
        rn = b2r[bn]
        partial = 1
        for shift in range(7, -1, -1):
            bit = (rn >> shift) & 1
            ix = ((bp << 8) | partial) << 1
            c1[ix + bit] = min(200, c1[ix + bit] + bst)
            if c1[ix + (1 - bit)] == 0:
                c1[ix + (1 - bit)] = 1
            partial = (partial << 1) | bit
    _, plain = _py_v63_core(bytearray(expected_n), expected_n, stride, scale, b2r, r2b, c1, coupled, True, stream, hdr_len, init_st)
    return plain


def encode(chunk: bytes, table_scale: int = 4, force_python: bool = False) -> bytes:
    """Encodes chunk via G8 v6.3.0 (C99 DLL with 1:1 bit-identical Python twin)."""
    n = len(chunk)
    if n == 0:
        return struct.pack("<I", 0)
    sc = table_scale if table_scale in G8_VALID_SCALES else 4
    if n < 131072:
        sc = 1
    stride = detect_dominant_stride(np.frombuffer(chunk, dtype=np.uint8))
    out = bytearray(struct.pack("<I", n))
    if HAS_C99_CORE and not force_python:
        dst_cap = n + (n >> 7) + 65536
        dst = ctypes.create_string_buffer(dst_cap)
        st = ctypes.c_uint32(0)
        rc = _C99_LIB.eulno_g8_v51_encode(chunk, n, stride, sc, dst, dst_cap, ctypes.byref(st))
        if rc <= 0:
            raise RuntimeError(f"C99 G8_POCKET_AI_V63 encode failed ({rc})")
        out.extend(struct.pack("<IBBII", n, stride, sc, st.value, rc))
        out.extend(dst.raw[:rc])
        return bytes(out)
    py_sc = min(sc, 4)
    st, payload = _py_encode_subblock(chunk, stride, py_sc)
    out.extend(struct.pack("<IBBII", n, stride, py_sc, st, len(payload)))
    out.extend(payload)
    return bytes(out)


def decode(blob: bytes, expected_len: int, force_python: bool = False) -> bytes:
    """Decodes Gear 8 payload with automatic C99/Python cross-compatibility."""
    if len(blob) < 4:
        raise ValueError("Truncated G8_POCKET_AI_V63 header.")
    (orig_n,) = struct.unpack("<I", blob[:4])
    if orig_n != expected_len:
        raise ValueError("G8_POCKET_AI_V63 length mismatch.")
    if orig_n == 0:
        if len(blob) != 4:
            raise ValueError("Trailing bytes in empty G8 stream.")
        return b""
    if orig_n > MAX_SAFE_CHUNK_SIZE:
        raise ValueError("G8 chunk exceeds MAX_SAFE_CHUNK_SIZE.")
    pos = 4
    out = bytearray()
    while len(out) < orig_n:
        if pos + 14 > len(blob):
            raise ValueError("Truncated G8 subblock header.")
        sub_n, stride, sc, init_st, comp_len = struct.unpack("<IBBII", blob[pos : pos + 14])
        pos += 14
        if sub_n <= 0 or stride not in G8_VALID_STRIDES or sc not in G8_VALID_SCALES or pos + comp_len > len(blob):
            raise ValueError("Invalid G8 subblock bounds or parameters.")
        comp = blob[pos : pos + comp_len]
        pos += comp_len
        if HAS_C99_CORE and not force_python:
            dst = ctypes.create_string_buffer(sub_n)
            rc = _C99_LIB.eulno_g8_v51_decode(comp, comp_len, stride, sc, init_st, dst, sub_n)
            if rc != 0:
                raise ValueError(f"C99 G8 decode integrity failed ({rc})")
            out.extend(dst.raw)
        else:
            out.extend(_py_decode_subblock(comp, stride, sc, init_st, sub_n))
    if pos != len(blob) or len(out) != orig_n:
        raise ValueError("G8 trailing byte mismatch.")
    return bytes(out)
