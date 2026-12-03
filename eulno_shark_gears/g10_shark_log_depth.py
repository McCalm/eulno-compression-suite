# ==============================================================================
# FILE:         eulno_gears/g10_shark_log_depth.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       Gear 10 (G10_LOG_DEPTH_COMP) - Logarithmic Bit-Depth & Order-12 Core
# PROJECT:      EULNO (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.2.2 (CLEAN_MODULAR)
# DATE:         2026-11-28 22:00
#
# DESCRIPTION:  C99 native bridge (eulno_comp_core.dll/.so v2.0.0) with 1:1 bit-
#               identical pure-integer Python fallback (Log-Depth 5/8/10-bit
#               rank coding, Order-0..12 contexts, 3-speed perceptron, and 4-stage
#               Logit-APM cascade with strict rank and chunk bounds guards).
# ==============================================================================

import os
import struct
import ctypes
import numpy as np
from .rans_codec import MAX_SAFE_CHUNK_SIZE
from .g8_shark_pocket_ai import STRETCH_LUT, SQUASH_LUT, LAPLACE_LUT, CHAR_TYPE_LUT

GEAR_ID = 10
GEAR_NAME = "G10_LOG_DEPTH_COMP"
RANS_B_BITS = 12
RANS_B_M = 4096
RANS_B_L = 65536

E_C0, E_C1 = 0, 1
E_IND1, E_IND2, E_IND4, E_PYR = 15, 16, 17, 18
E_M1, E_M2, E_M3 = 19, 20, 21
_I0, _I1, _I2 = 0, 1, 2


def _load_comp_core():
    gear_dir = os.path.dirname(os.path.abspath(__file__))
    cmd_dir = os.path.dirname(gear_dir)
    project_dir = os.path.dirname(cmd_dir)
    dll_dir = os.path.join(project_dir, "dll")
    local_dll_dir = os.path.join(os.getcwd(), "dll")
    for name in ("eulno_shark_comp_core.dll", "eulno_shark_comp_core.so"):
        for base in (dll_dir, local_dll_dir, cmd_dir, gear_dir, os.getcwd()):
            path = os.path.join(base, name)
            if os.path.isfile(path):
                try:
                    lib = ctypes.CDLL(path)
                    lib.eulno_comp_encode.argtypes = (
                        ctypes.c_char_p, ctypes.c_int32, ctypes.c_char_p, ctypes.c_int32,
                        ctypes.POINTER(ctypes.c_uint32), ctypes.POINTER(ctypes.c_int32),
                    )
                    lib.eulno_comp_encode.restype = ctypes.c_int32
                    lib.eulno_comp_decode.argtypes = (
                        ctypes.c_char_p, ctypes.c_int32, ctypes.c_uint32, ctypes.c_int32,
                        ctypes.c_char_p, ctypes.c_int32,
                    )
                    lib.eulno_comp_decode.restype = ctypes.c_int32
                    return lib
                except Exception:
                    continue
    return None


_COMP_LIB = _load_comp_core()
HAS_COMP_CORE = _COMP_LIB is not None


def _clamp_i(v: int, lo: int, hi: int) -> int:
    return lo if v < lo else (hi if v > hi else v)


def _rank_to_log_depth(r: int) -> tuple[int, int]:
    """Maps rank 0..255 to prefix-free variable bit-depth code (5, 8, or 10 bits)."""
    if r < 16:
        return r, 5
    if r < 80:
        return (2 << 6) | (r - 16), 8
    return (3 << 8) | r, 10


def _bump_dict(tbl: dict, idx: int, bit: int, cap: int) -> None:
    pair = tbl.get(idx)
    if pair is None:
        pair = bytearray(2)
        pair[bit] = 1
        tbl[idx] = pair
    elif pair[bit] < cap:
        pair[bit] += 1
    else:
        pair[_I0] = (pair[_I0] + 1) >> 1
        pair[_I1] = (pair[_I1] + 1) >> 1


def _probe_m(cand: int, idx: int, hist: bytearray, b1: int, b2: int, max_d: int) -> int:
    if cand < 8 or cand >= idx or hist[cand - 1] != b1 or hist[cand - 2] != b2:
        return 0
    m_len = 2
    while m_len < max_d and cand - m_len - 1 >= 0 and hist[cand - m_len - 1] == hist[idx - m_len - 1]:
        m_len += 1
    return m_len
def _py_comp_core(
    buf: bytearray, n: int, b2r: bytearray, r2b: bytearray,
    c1: dict, coupled: bytearray, is_decode: bool,
    stream: bytes = b"", hdr_len: int = 0, init_state: int = RANS_B_L
) -> tuple[int, bytes]:
    """Sparse-dictionary 1:1 bit-identical Python fallback for eulno_comp_core.c v2.0."""
    m_c2, m_c3, m_c4, m_c5 = (1 << 23) - 1, (1 << 25) - 1, (1 << 27) - 1, (1 << 27) - 1
    m_c6, m_c8, m_c10, m_c12 = (1 << 28) - 1, (1 << 28) - 1, (1 << 28) - 1, (1 << 28) - 1
    m_cw, m_mt, m_lzp = (1 << 26) - 1, (1 << 25) - 1, (1 << 24) - 1

    c0 = bytearray(2048 * 2)
    c2, c3, c4, c5 = {}, {}, {}, {}
    c6, c8, c10, c12 = {}, {}, {}, {}
    csk1, csk2, cw, cwp, cwp2 = {}, {}, {}, {}, {}
    pyr = bytearray(65536 * 2)
    ind1_st, ind2_st, ind4_st = bytearray(524288), {}, {}
    ind_cnt = bytearray(256 * 2)
    m_ring, lzp_tbl = {}, {}
    apm1, apm2, apm3, apm4 = {}, {}, {}, {}
    wf = list(list(44 for _ in range(22)) for _ in range(128))
    wm = list(list(52 for _ in range(22)) for _ in range(128))
    ws = list(list(60 for _ in range(22)) for _ in range(128))
    wmeta = list(list((1365, 1365, 1366)) for _ in range(128))

    wh = wph = wph2 = wlen = nlen = wfirst = 0
    m1_ref = m2_ref = m3_ref = -1
    m1_len = m2_len = m3_len = 0
    surprise_ema = 1400
    bits_out = bytearray()
    p1s_out = []
    state, pos, mask = init_state, len(stream), RANS_B_M - 1
    stretch, squash, laplace, cl_lut = STRETCH_LUT, SQUASH_LUT, LAPLACE_LUT, CHAR_TYPE_LUT
    vec = list(0 for _ in range(22))
    empty_pair = bytearray(2)

    def _get_apm(apm_d: dict, b_idx: int) -> list:
        entry = apm_d.get(b_idx)
        if entry is None:
            q = b_idx % 33
            entry = list((_clamp_i(q * 128, 1, 4095), _clamp_i((q + 1) * 128, 1, 4095)))
            apm_d[b_idx] = entry
        return entry

    for idx in range(n):
        b1 = buf[idx - 1] if idx >= 1 else 0; b2 = buf[idx - 2] if idx >= 2 else 0
        b3 = buf[idx - 3] if idx >= 3 else 0; b4 = buf[idx - 4] if idx >= 4 else 0
        b5 = buf[idx - 5] if idx >= 5 else 0; b6 = buf[idx - 6] if idx >= 6 else 0
        b7 = buf[idx - 7] if idx >= 7 else 0; b8 = buf[idx - 8] if idx >= 8 else 0
        b9 = buf[idx - 9] if idx >= 9 else 0; b10 = buf[idx - 10] if idx >= 10 else 0
        b11 = buf[idx - 11] if idx >= 11 else 0; b12 = buf[idx - 12] if idx >= 12 else 0

        max_d = 1024 if surprise_ema < 950 else (512 if surprise_ema < 1650 else 128)
        apm_sh = 4 if surprise_ema < 950 else (5 if surprise_ema < 1650 else 6)
        cnt_cap = 160 if surprise_ema > 1450 else 254

        if m1_ref >= 0:
            if buf[m1_ref] == b1 and m1_len < max_d: m1_ref += 1; m1_len += 1
            else: m1_ref = -1; m1_len = 0
        if m2_ref >= 0:
            if buf[m2_ref] == b1 and m2_len < max_d: m2_ref += 1; m2_len += 1
            else: m2_ref = -1; m2_len = 0
        if m3_ref >= 0:
            if buf[m3_ref] == b1 and m3_len < 16384: m3_ref += 1; m3_len += 1
            else: m3_ref = -1; m3_len = 0

        if idx >= 8:
            sig8 = (b8 << 56) | (b7 << 48) | (b6 << 40) | (b5 << 32) | (b4 << 24) | (b3 << 16) | (b2 << 8) | b1
            lkey = (((sig8 * 11400714819323198485) & 0xFFFFFFFFFFFFFFFF) >> 40) & m_lzp
            slots = lzp_tbl.get(lkey)
            if slots is None:
                slots = list(-1 for _ in range(8)); lzp_tbl[lkey] = slots
            for lc in slots:
                if m3_ref < 0 and 8 <= lc < idx and buf[lc - 1] == b1 and buf[lc - 2] == b2 and buf[lc - 3] == b3 and buf[lc - 4] == b4:
                    m3_ref, m3_len = lc, 8
            slots[1:] = slots[:-1]
            slots[_I0] = idx

            mh = (((b6 * 83492791) ^ (b4 * 97531) ^ (b2 * 2654435761) ^ (b1 * 2246822519)) & 0xFFFFFFFF) & m_mt
            mslots = m_ring.get(mh)
            if mslots is None:
                mslots = list(-1 for _ in range(8)); m_ring[mh] = mslots
            w_slot, w_len = 0, 1 << 20
            for s in range(8):
                cand = mslots[s]
                cl = _probe_m(cand, idx, buf, b1, b2, max_d)
                if cl < w_len: w_len, w_slot = cl, s
                if cl > m1_len: m2_len, m2_ref, m1_len, m1_ref = m1_len, m1_ref, cl, cand
                elif cl > m2_len and cand != m1_ref: m2_len, m2_ref = cl, cand
            mslots[w_slot] = idx
        r1 = b2r[b1] if idx >= 1 else 0; r2 = b2r[b2] if idx >= 2 else 0; r3 = b2r[b3] if idx >= 3 else 0
        d1_now = r1 - r2; d2_raw = d1_now - (r2 - r3)
        d2_cat = 0 if d2_raw <= -8 else (1 if d2_raw >= 8 else (2 if (abs(d1_now) <= 2 and abs(r2 - r3) <= 2) else 3))
        apex = (_clamp_i(r1 >> 2, 0, 15) << 12) | ((_clamp_i(d1_now, -7, 7) + 7) << 8) | (d2_cat << 6) | (coupled[(b2 << 8) | b1] << 5)

        h2 = (((b2 * 1315423911) ^ (b1 * 2654435761)) & 0xFFFFFFFF) & m_c2
        h3 = (((b3 * 97531) ^ h2) & 0xFFFFFFFF) & m_c3
        h4 = (((b4 * 19349663) ^ h3) & 0xFFFFFFFF) & m_c4
        h5 = (((b5 * 73856093) ^ h4) & 0xFFFFFFFF) & m_c5
        h6 = (((b6 * 83492791) ^ h5) & 0xFFFFFFFF) & m_c6
        h8 = (((b8 * 2246822519) ^ (b7 * 3266489917) ^ h6) & 0xFFFFFFFF) & m_c8
        h10 = (((b10 * 668265263) ^ (b9 * 374761393) ^ h8) & 0xFFFFFFFF) & m_c10
        h12 = (((b12 * 16777619) ^ (b11 * 2166136261) ^ h10) & 0xFFFFFFFF) & m_c12
        hsk1 = (((b5 * 19349663) ^ (b3 * 1315423911) ^ (b1 * 2654435761)) & 0xFFFFFFFF) & m_c4
        hsk2 = (((b6 * 83492791) ^ (b4 * 97531) ^ (b2 * 2654435761)) & 0xFFFFFFFF) & m_c4
        hw = (((nlen * 2654435761) ^ (b1 * 97531)) if nlen > 0 else ((wh >> 6) ^ (wfirst * 19349663))) & 0xFFFFFFFF
        hwp = (((wph * 2654435761) ^ wh ^ (wlen * 97531) ^ (wfirst * 1315423911)) & 0xFFFFFFFF) >> 6
        hwp2 = (((wph2 * 19349663) ^ (wph * 1315423911) ^ wh) & 0xFFFFFFFF) >> 6
        skip_learn = (m3_len >= 12)

        def _eval_bit(partial: int, known_bit: int) -> int:
            nonlocal state, pos, surprise_ema, m1_ref, m2_ref, m3_ref, m3_len
            i0 = partial & 2047; i1 = ((b1 << 11) | partial) & 524287
            i2, i3, i4, i5 = (h2 ^ partial) & m_c2, (h3 ^ partial) & m_c3, (h4 ^ partial) & m_c4, (h5 ^ partial) & m_c5
            i6, i8, i10, i12 = (h6 ^ partial) & m_c6, (h8 ^ partial) & m_c8, (h10 ^ partial) & m_c10, (h12 ^ partial) & m_c12
            isk1, isk2 = (hsk1 ^ partial) & m_c4, (hsk2 ^ partial) & m_c4
            iw, iwp, iwp2 = (hw ^ partial) & m_cw, (hwp ^ partial) & m_cw, (hwp2 ^ partial) & m_cw
            ipyr = (apex ^ partial) & 65535
            ih1, ih2, ih4 = ind1_st[i1], ind2_st.get(i2, 0), ind4_st.get(i4, 0)

            vec[E_C0] = stretch[laplace[(c0[i0 << 1] << 8) | c0[(i0 << 1) + 1]]]
            p_c1 = c1.get(i1, empty_pair)
            vec[E_C1] = stretch[laplace[(p_c1[_I0] << 8) | p_c1[_I1]]]
            for ei, (d_tbl, d_ix) in enumerate(((c2, i2), (c3, i3), (c4, i4), (c5, i5), (c6, i6), (c8, i8), (c10, i10), (c12, i12), (csk1, isk1), (csk2, isk2), (cw, iw), (cwp, iwp), (cwp2, iwp2)), start=2):
                pr = d_tbl.get(d_ix, empty_pair)
                vec[ei] = stretch[laplace[(pr[_I0] << 8) | pr[_I1]]]
            vec[E_IND1] = stretch[laplace[(ind_cnt[ih1 << 1] << 8) | ind_cnt[(ih1 << 1) + 1]]]
            vec[E_IND2] = stretch[laplace[(ind_cnt[ih2 << 1] << 8) | ind_cnt[(ih2 << 1) + 1]]]
            vec[E_IND4] = stretch[laplace[(ind_cnt[ih4 << 1] << 8) | ind_cnt[(ih4 << 1) + 1]]]
            vec[E_PYR] = stretch[laplace[(pyr[ipyr << 1] << 8) | pyr[(ipyr << 1) + 1]]]

            bit_idx = partial.bit_length() - 1
            vec[E_M1] = 0; vec[E_M2] = 0; vec[E_M3] = 0
            if m1_ref >= 0:
                mc, ml = _rank_to_log_depth(b2r[buf[m1_ref]]); ms = ml - 1 - bit_idx
                if ms >= 0 and ((1 << bit_idx) | (mc >> (ms + 1))) == partial:
                    v = _clamp_i(320 + m1_len * 75, 0, 2045); vec[E_M1] = v if ((mc >> ms) & 1) else -v
                else: m1_ref = -1
            if m2_ref >= 0:
                mc, ml = _rank_to_log_depth(b2r[buf[m2_ref]]); ms = ml - 1 - bit_idx
                if ms >= 0 and ((1 << bit_idx) | (mc >> (ms + 1))) == partial:
                    v = _clamp_i(250 + m2_len * 65, 0, 1950); vec[E_M2] = v if ((mc >> ms) & 1) else -v
                else: m2_ref = -1
            if m3_ref >= 0:
                mc, ml = _rank_to_log_depth(b2r[buf[m3_ref]]); ms = ml - 1 - bit_idx
                if ms >= 0 and ((1 << bit_idx) | (mc >> (ms + 1))) == partial:
                    v = _clamp_i(540 + m3_len * 95, 0, 2047); vec[E_M3] = v if ((mc >> ms) & 1) else -v
                else: m3_ref = -1; m3_len = 0

            reg = (((b1 >> 3) << 2) | ((cl_lut[b1] & 1) << 1) | (1 if (m1_len > 0 or m3_len > 0) else 0)) & 127
            wfk, wmk, wsk, wmt = wf[reg], wm[reg], ws[reg], wmeta[reg]
            af = sum(wfk[k] * vec[k] for k in range(22))
            am = sum(wmk[k] * vec[k] for k in range(22))
            as_ = sum(wsk[k] * vec[k] for k in range(22))
            pf_l, pm_l, ps_l = _clamp_i(af >> 8, -2047, 2047), _clamp_i(am >> 8, -2047, 2047), _clamp_i(as_ >> 8, -2047, 2047)
            p_raw = squash[_clamp_i(((wmt[_I0] * pf_l + wmt[_I1] * pm_l + wmt[_I2] * ps_l) >> 12), -2047, 2047) + 2048]

            a1 = _get_apm(apm1, i1 * 33 + (p_raw >> 7)); r1_a = p_raw & 127
            p_a1 = (a1[_I0] * (128 - r1_a) + a1[_I1] * r1_a) >> 7
            a2 = _get_apm(apm2, ((((h2 & 0x1FF) << 11) | i0) & 1048575) * 33 + (p_a1 >> 7)); r2_a = p_a1 & 127
            p_a2 = (a2[_I0] * (128 - r2_a) + a2[_I1] * r2_a) >> 7
            a3 = _get_apm(apm3, ((((hw & 0x1FF) << 11) | i0) & 1048575) * 33 + (p_a2 >> 7)); r3_a = p_a2 & 127
            p_a3 = (a3[_I0] * (128 - r3_a) + a3[_I1] * r3_a) >> 7
            a4 = _get_apm(apm4, ((((h4 & 0x1FF) << 11) | i0) & 1048575) * 33 + (p_a3 >> 7)); r4_a = p_a3 & 127
            p_a4 = (a4[_I0] * (128 - r4_a) + a4[_I1] * r4_a) >> 7
            p1 = squash[_clamp_i((stretch[p_raw] + stretch[p_a1] + stretch[p_a2] + 2 * stretch[p_a3] + 3 * stretch[p_a4]) // 8 + 2048, 0, 4095)]

            bit = known_bit
            if is_decode:
                p0 = RANS_B_M - p1; slot = state & mask
                if slot < p0: bit, state = 0, p0 * (state >> RANS_B_BITS) + slot
                else: bit, state = 1, p1 * (state >> RANS_B_BITS) + (slot - p0)
                while state < RANS_B_L and pos > hdr_len:
                    if pos < hdr_len + 2: raise ValueError("G10 rANS stream underflow.")
                    pos -= 2; state = (state << 16) | stream[pos] | (stream[pos + 1] << 8)
            target = 4095 if bit else 1; err = target - p_raw
            surprise_ema += (abs(err) - surprise_ema) >> 5
            if not skip_learn:
                for tb, ix in ((c0, i0), (pyr, ipyr), (ind_cnt, ih1), (ind_cnt, ih2), (ind_cnt, ih4)):
                    off = (ix << 1) + bit
                    if tb[off] < cnt_cap: tb[off] += 1
                    else: tb[ix << 1] = (tb[ix << 1] + 1) >> 1; tb[(ix << 1) + 1] = (tb[(ix << 1) + 1] + 1) >> 1
                for dtb, dix in ((c1, i1), (c2, i2), (c3, i3), (c4, i4), (c5, i5), (c6, i6), (c8, i8), (c10, i10), (c12, i12), (csk1, isk1), (csk2, isk2), (cw, iw), (cwp, iwp), (cwp2, iwp2)):
                    _bump_dict(dtb, dix, bit, cnt_cap)
            ind1_st[i1] = ((ih1 << 1) | bit) & 0xFF; ind2_st[i2] = ((ih2 << 1) | bit) & 0xFF; ind4_st[i4] = ((ih4 << 1) | bit) & 0xFF
            a1[_I0] = _clamp_i(a1[_I0] + ((target - a1[_I0]) >> apm_sh), 1, 4095); a1[_I1] = _clamp_i(a1[_I1] + ((target - a1[_I1]) >> apm_sh), 1, 4095)
            a2[_I0] = _clamp_i(a2[_I0] + ((target - a2[_I0]) >> (apm_sh + 1)), 1, 4095); a2[_I1] = _clamp_i(a2[_I1] + ((target - a2[_I1]) >> (apm_sh + 1)), 1, 4095)
            a3[_I0] = _clamp_i(a3[_I0] + ((target - a3[_I0]) >> (apm_sh + 1)), 1, 4095); a3[_I1] = _clamp_i(a3[_I1] + ((target - a3[_I1]) >> (apm_sh + 1)), 1, 4095)
            a4[_I0] = _clamp_i(a4[_I0] + ((target - a4[_I0]) >> (apm_sh + 2)), 1, 4095); a4[_I1] = _clamp_i(a4[_I1] + ((target - a4[_I1]) >> (apm_sh + 2)), 1, 4095)
            for k in range(22):
                vk = vec[k]
                if vk != 0:
                    wfk[k] = _clamp_i(wfk[k] + ((err * vk) >> 16), -4096, 4096)
                    wmk[k] = _clamp_i(wmk[k] + ((err * vk) >> 18), -4096, 4096)
                    wsk[k] = _clamp_i(wsk[k] + ((err * vk) >> 20), -4096, 4096)
            wmt[_I0] = _clamp_i(wmt[_I0] + ((err * pf_l) >> 18), 256, 3072)
            wmt[_I1] = _clamp_i(wmt[_I1] + ((err * pm_l) >> 18), 256, 3072)
            wmt[_I2] = _clamp_i(wmt[_I2] + ((err * ps_l) >> 18), 256, 3072)
            return bit if is_decode else p1

        if not is_decode:
            code_b, nbits = _rank_to_log_depth(b2r[buf[idx]])
            partial = 1
            for shift in range(nbits - 1, -1, -1):
                bit = (code_b >> shift) & 1
                bits_out.append(bit)
                p1s_out.append(_eval_bit(partial, bit))
                partial = (partial << 1) | bit
        else:
            b0 = _eval_bit(1, 0)
            partial, code_b, nbits = 2 | b0, b0, 5
            if b0 == 1:
                b1_c = _eval_bit(partial, 0)
                partial, code_b = (partial << 1) | b1_c, (code_b << 1) | b1_c
                nbits = 8 if b1_c == 0 else 10
            rem = nbits - (1 if b0 == 0 else 2)
            for _ in range(rem):
                bit = _eval_bit(partial, 0)
                partial, code_b = (partial << 1) | bit, (code_b << 1) | bit
            rec_r = code_b if nbits == 5 else (((code_b & 63) + 16) if nbits == 8 else (code_b & 255))
            if rec_r >= len(r2b):
                raise ValueError("Invalid G10 decoded rank.")
            buf[idx] = r2b[rec_r]

        ct = cl_lut[b1]
        if ct == 2:
            nlen += 1
            if wh != 0: wph2, wph, wh, wlen, wfirst = wph, wh, 0, 0, 0
        elif ct == 1:
            if wlen == 0: wfirst = b1
            wh = ((wh * 16777619) ^ b1) & 0xFFFFFFFF; wlen += 1; nlen = 0
        else:
            if wh != 0: wph2, wph = wph, wh
            wh = wlen = nlen = wfirst = 0

    if is_decode:
        if state != RANS_B_L or pos != hdr_len:
            raise ValueError("G10 rANS final state invariant failed.")
        return 0, bytes(buf)

    out_words = bytearray()
    for i in range(len(bits_out) - 1, -1, -1):
        p1, bit = p1s_out[i], bits_out[i]
        f = p1 if bit else (RANS_B_M - p1); c = (RANS_B_M - p1) if bit else 0
        x_max = ((RANS_B_L >> RANS_B_BITS) << 16) * f
        while state >= x_max:
            out_words.extend(struct.pack("<H", state & 0xFFFF)); state >>= 16
        state = ((state // f) << RANS_B_BITS) + (state % f) + c
    return state, bytes(out_words)


def encode(chunk: bytes, force_python: bool = False) -> bytes:
    """Encodes chunk via G10: LOG-DEPTH (C99 DLL or 1:1 Python fallback)."""
    n = len(chunk)
    if n == 0:
        return struct.pack("<III", 0, 0, 0)
    if n > MAX_SAFE_CHUNK_SIZE:
        raise ValueError("G10 chunk exceeds MAX_SAFE_CHUNK_SIZE.")
    if HAS_COMP_CORE and not force_python:
        dst_cap = n + (n >> 7) + 262144
        dst = ctypes.create_string_buffer(dst_cap)
        st = ctypes.c_uint32(0)
        wn = ctypes.c_int32(0)
        rc = _COMP_LIB.eulno_comp_encode(chunk, n, dst, dst_cap, ctypes.byref(st), ctypes.byref(wn))
        if rc <= 0:
            raise RuntimeError(f"C99 G10_LOG_DEPTH_COMP encode failed ({rc})")
        return struct.pack("<III", n, st.value, wn.value) + dst.raw[:rc]

    arr = np.frombuffer(chunk, dtype=np.uint8)
    cnt = np.bincount(arr, minlength=256).tolist()
    b2r, r2b, used, n_act = bytearray(256), bytearray(256), list(False for _ in range(256)), 0
    for _ in range(256):
        best_b, best_c = -1, 0
        for b in range(256):
            if not used[b] and cnt[b] > best_c: best_c, best_b = cnt[b], b
        if best_b < 0: break
        used[best_b] = True; b2r[best_b] = n_act; r2b[n_act] = best_b; n_act += 1
    pcnt = list(0 for _ in range(65536))
    if n > 1:
        codes = (arr[:-1].astype(np.uint32) << 8) | arr[1:].astype(np.uint32)
        for code, cv in enumerate(np.bincount(codes, minlength=65536).tolist()): pcnt[code] = cv
    c1, coupled, p_used, p_buf, n_pairs = {}, bytearray(65536), list(False for _ in range(65536)), bytearray(), 0
    for _ in range(512):
        best_c, best_pc = -1, 0
        for code in range(65536):
            if not p_used[code] and pcnt[code] > best_pc and cnt[code >> 8] >= 8 and (pcnt[code] * 100 // cnt[code >> 8]) >= 35:
                best_pc, best_c = pcnt[code], code
        if best_c < 0: break
        p_used[best_c] = True; coupled[best_c] = 1
        bp, bn = best_c >> 8, best_c & 0xFF
        bst = max(8, min(120, (best_pc * 120) // cnt[bp]))
        p_buf.extend((bp, bn, bst)); n_pairs += 1
        cb, nb = _rank_to_log_depth(b2r[bn]); partial = 1
        for sh in range(nb - 1, -1, -1):
            bit = (cb >> sh) & 1; ix = ((bp << 11) | partial)
            pr = c1.get(ix)
            if pr is None:
                pr = bytearray(2); c1[ix] = pr
            pr[bit] = min(200, pr[bit] + bst)
            if pr[1 - bit] == 0: pr[1 - bit] = 1
            partial = (partial << 1) | bit
    hdr = struct.pack("<HH", n_act, n_pairs) + bytes(r2b[:n_act]) + bytes(p_buf)
    st, pay = _py_comp_core(bytearray(chunk), n, b2r, r2b[:n_act], c1, coupled, False)
    return struct.pack("<III", n, st, n) + hdr + pay


def decode(blob: bytes, expected_len: int, force_python: bool = False) -> bytes:
    """Decodes Gear 10 LOG-DEPTH stream (C99 DLL or 1:1 Python fallback)."""
    if len(blob) < 12:
        raise ValueError("Truncated G10_LOG_DEPTH_COMP header.")
    orig_n, init_st, sym_len = struct.unpack("<III", blob[:12])
    if orig_n != expected_len or sym_len != expected_len:
        raise ValueError("G10_LOG_DEPTH_COMP length mismatch.")
    if orig_n == 0:
        if len(blob) != 12:
            raise ValueError("Trailing bytes in empty G10 stream.")
        return b""
    if orig_n > MAX_SAFE_CHUNK_SIZE:
        raise ValueError("G10 chunk exceeds MAX_SAFE_CHUNK_SIZE.")
    if HAS_COMP_CORE and not force_python:
        out = ctypes.create_string_buffer(orig_n)
        rc = _COMP_LIB.eulno_comp_decode(blob[12:], len(blob) - 12, init_st, sym_len, out, orig_n)
        if rc != 0:
            raise ValueError(f"C99 G10 decode integrity failed ({rc})")
        return out.raw
    stream = blob[12:]
    if len(stream) < 4: raise ValueError("Truncated G10 tetra header.")
    n_act, n_pairs = struct.unpack("<HH", stream[:4])
    hdr_len = 4 + n_act + n_pairs * 3
    if n_act <= 0 or n_act > 256 or n_pairs > 512 or len(stream) < hdr_len:
        raise ValueError("Invalid G10 tetra header bounds.")
    r2b = bytearray(stream[4 : 4 + n_act]); b2r = bytearray(256)
    for r, b in enumerate(r2b): b2r[b] = r
    c1, coupled, p_off = {}, bytearray(65536), 4 + n_act
    for k in range(n_pairs):
        bp, bn, bst = stream[p_off + k * 3], stream[p_off + k * 3 + 1], stream[p_off + k * 3 + 2]
        coupled[(bp << 8) | bn] = 1
        cb, nb = _rank_to_log_depth(b2r[bn]); partial = 1
        for sh in range(nb - 1, -1, -1):
            bit = (cb >> sh) & 1; ix = ((bp << 11) | partial)
            pr = c1.get(ix)
            if pr is None:
                pr = bytearray(2); c1[ix] = pr
            pr[bit] = min(200, pr[bit] + bst)
            if pr[1 - bit] == 0: pr[1 - bit] = 1
            partial = (partial << 1) | bit
    _, plain = _py_comp_core(bytearray(orig_n), orig_n, b2r, r2b, c1, coupled, True, stream, hdr_len, init_st)
    return plain
