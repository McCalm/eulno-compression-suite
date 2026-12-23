# ==============================================================================
# FILE:         commands/shark_finder.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     EULNO
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       B2 Holo-Pyrrha — Shift-Invariant 4-Vertex Pyramid Macro-Scout (Pure Z)
# VERSION:      v2.0.0-beta
# DATE:         2026-12-21 22:02
#
# DESCRIPTION:  Shift-invariant 4-vertex pyramid macro-scout (PYR3/PYR2) for
#               O(1)-RAM long-range stream deduplication, COL_02-compressed 3-column
#               Z-vector reference matrix, and dll/shark_finder.dll acceleration.
# ==============================================================================

from bisect import bisect_right
import ctypes
import gc
import os
import struct
import sys
import time
import numpy as np

from shark_config import SCOUT_B2_CONFIG as PYRRHA_POLICY
from shark_ai_brain import _encode_collector_pyrlz_col02, _decode_collector_pyrlz_col02

def _load_b2_c99_lib():
    base_dir = os.path.dirname(os.path.abspath(__file__))
    dll_name = "shark_finder.dll" if sys.platform == "win32" else "libshark_finder.so"
    for cand_raw in (
        os.path.join(os.path.dirname(base_dir), "dll", dll_name),
        os.path.join(base_dir, "dll", dll_name),
        os.path.join(base_dir, dll_name),
    ):
        cand = os.path.realpath(cand_raw)
        if os.path.isfile(cand):
            try:
                if os.name == "nt" and hasattr(os, "add_dll_directory"):
                    os.add_dll_directory(os.path.dirname(cand))
                lib = ctypes.CDLL(cand, winmode=0) if sys.platform == "win32" else ctypes.CDLL(cand)
                lib.shark_b2_atlas_create.argtypes = [ctypes.c_uint32, ctypes.c_uint32]
                lib.shark_b2_atlas_create.restype = ctypes.c_void_p
                lib.shark_b2_atlas_destroy.argtypes = [ctypes.c_void_p]
                lib.shark_b2_atlas_destroy.restype = None
                lib.shark_b2_atlas_count.argtypes = [ctypes.c_void_p]
                lib.shark_b2_atlas_count.restype = ctypes.c_uint32
                lib.shark_b2_scan_block.argtypes = [
                    ctypes.c_void_p,
                    ctypes.POINTER(ctypes.c_uint8),
                    ctypes.c_int32,
                    ctypes.c_uint64,
                    ctypes.c_uint32,
                    ctypes.c_uint32,
                    ctypes.c_uint32,
                    ctypes.c_uint64,
                    ctypes.c_int32,
                    ctypes.POINTER(ctypes.c_uint32),
                    ctypes.POINTER(ctypes.c_uint64),
                    ctypes.POINTER(ctypes.c_uint32),
                    ctypes.c_int32,
                    ctypes.POINTER(ctypes.c_int32),
                    ctypes.POINTER(ctypes.c_int32),
                ]
                lib.shark_b2_scan_block.restype = ctypes.c_int32
                lib.shark_b2_expand_buffer.argtypes = [
                    ctypes.POINTER(ctypes.c_uint8),
                    ctypes.c_uint64,
                    ctypes.POINTER(ctypes.c_uint64),
                    ctypes.POINTER(ctypes.c_uint64),
                    ctypes.POINTER(ctypes.c_uint32),
                    ctypes.c_uint32,
                    ctypes.POINTER(ctypes.c_uint8),
                    ctypes.c_uint64,
                ]
                lib.shark_b2_expand_buffer.restype = ctypes.c_int32
                return lib
            except Exception:
                return None
    return None

B2_C99_LIB = _load_b2_c99_lib()
HAS_B2_C99 = B2_C99_LIB is not None

class _FlatZPyramidAtlas:
    """Constant-memory open-addressing table in pure integer arithmetic (Z)."""

    def __init__(self, slots: int, max_entries: int) -> None:
        self.slots = slots
        self.slot_mask = slots - 1
        self.max_entries = max_entries
        self.count = 0
        self.k_hi = np.zeros(slots, dtype=np.uint64)
        self.k_lo = np.zeros(slots, dtype=np.uint64)
        self.val_pos = np.full(slots, np.uint64(0xFFFFFFFFFFFFFFFF), dtype=np.uint64)

    @staticmethod
    def _pack_key(m0: int, m1: int, m2: int, m3: int, ln: int) -> tuple[int, int]:
        u64 = 0xFFFFFFFFFFFFFFFF
        hi = ((m0 & 0xFFFFFFFF) | ((m1 & 0xFFFFFFFF) << 32)) & u64
        lo = ((m2 & 0xFFFFFFFF) | ((m3 & 0xFFFFFFFF) << 32)) ^ ((ln & 0xFFFF) << 17)
        lo &= u64
        if hi == 0 and lo == 0:
            hi = 1
        return hi, lo
    def lookup_or_insert(self, m0: int, m1: int, m2: int, m3: int, ln: int, node_pos: int) -> tuple[int | None, bool]:
        """Returns (ref_pos, just_became_full) using bounded linear probing in Z."""
        hi, lo = self._pack_key(m0, m1, m2, m3, ln)
        idx = (hi ^ (lo >> 13) ^ (lo << 7)) & self.slot_mask
        k_hi = self.k_hi
        k_lo = self.k_lo
        val_pos = self.val_pos
        empty_sentinel = np.uint64(0xFFFFFFFFFFFFFFFF)
        hi_u = np.uint64(hi)
        lo_u = np.uint64(lo)

        for _ in range(64):
            cur_v = val_pos[idx]
            if cur_v == empty_sentinel:
                if self.count < self.max_entries:
                    k_hi[idx] = hi_u
                    k_lo[idx] = lo_u
                    val_pos[idx] = np.uint64(node_pos)
                    self.count += 1
                    return None, (self.count == self.max_entries)
                return None, False
            if k_hi[idx] == hi_u and k_lo[idx] == lo_u:
                return int(cur_v), False
            idx = (idx + 1) & self.slot_mask
        return None, False

def _build_pyramid_cuts(n: int, triggers: np.ndarray, min_b: int, max_b: int, flush_all: bool) -> np.ndarray:
    """Computes shift-invariant pyramid cut points in pure integer arithmetic (Z)."""
    cuts: list[int] = [0]
    cur = 0
    num_t = len(triggers)
    idx = 0
    while cur < n:
        rem = n - cur
        if rem < max_b and not flush_all:
            break
        lim = n if (cur + max_b) > n else (cur + max_b)
        start = cur + min_b
        cut = lim
        if start < lim and idx < num_t:
            if triggers[idx] < start:
                idx = int(np.searchsorted(triggers, start, side="left"))
            if idx < num_t and triggers[idx] < lim:
                cut = int(triggers[idx])
        cuts.append(cut)
        cur = cut
    return np.asarray(cuts, dtype=np.int64)

def _encode_uvarint(val: int, out: bytearray) -> None:
    while val >= 0x80:
        out.append((val & 0x7F) | 0x80)
        val >>= 7
    out.append(val & 0x7F)

def _decode_uvarint(buf: bytes, pos: int, limit: int) -> tuple[int, int]:
    val = 0
    shift = 0
    while pos < limit:
        b = buf[pos]
        pos += 1
        val |= (b & 0x7F) << shift
        if not (b & 0x80):
            return val, pos
        shift += 7
        if shift > 63:
            raise ValueError("Invalid LEB128 varint in PYR3 vector matrix.")
    raise ValueError("Truncated LEB128 varint in PYR3 vector matrix.")

def _pack_pyr3_vector_blob(ref_records: list[tuple[int, int, int]]) -> bytes:
    """Encodes (o_pos, r_pos, r_len) tuples into a 3-column Z-vector matrix compressed via COL_02."""
    col_gap = bytearray()
    col_ddist = bytearray()
    col_len = bytearray()
    prev_end = 0
    prev_dist = 0
    for o_pos, r_pos, r_len in ref_records:
        gap_o = o_pos - prev_end
        dist = o_pos - r_pos
        d_dist = dist - prev_dist
        zz_dd = (d_dist << 1) ^ (d_dist >> 63)
        _encode_uvarint(gap_o, col_gap)
        _encode_uvarint(zz_dd, col_ddist)
        _encode_uvarint(r_len, col_len)
        prev_end = o_pos + r_len
        prev_dist = dist

    raw_mat = (
        struct.pack(">IIII", len(ref_records), len(col_gap), len(col_ddist), len(col_len))
        + bytes(col_gap)
        + bytes(col_ddist)
        + bytes(col_len)
    )
    comp_mat = _encode_collector_pyrlz_col02(raw_mat, None) or raw_mat
    return struct.pack(">I", len(raw_mat)) + comp_mat

def _unpack_pyr3_vector_blob(blob: bytes, expected_cnt: int) -> list[tuple[int, int, int]]:
    """Reconstructs (o_pos, r_pos, r_len) tuples bit-identically from a PYR3 vector matrix."""
    if len(blob) < 4:
        raise ValueError("Truncated PYR3 matrix header.")
    (raw_sz,) = struct.unpack_from(">I", blob, 0)
    if raw_sz < 16 or raw_sz > (expected_cnt * 32) + 64:
        raise ValueError("PYR3 matrix size out of valid bounds.")
    pay = blob[4:]
    raw_mat = pay if len(pay) == raw_sz else _decode_collector_pyrlz_col02(pay, raw_sz, None)

    cnt, l_gap, l_dd, l_len = struct.unpack_from(">IIII", raw_mat, 0)
    if cnt != expected_cnt or (16 + l_gap + l_dd + l_len) != raw_sz:
        raise ValueError("Inconsistent PYR3 column dimensions.")
    p_g = 16
    end_g = p_g + l_gap
    p_d = end_g
    end_d = p_d + l_dd
    p_l = end_d
    end_l = p_l + l_len

    out: list[tuple[int, int, int]] = []
    prev_end = 0
    prev_dist = 0
    for _ in range(cnt):
        gap_o, p_g = _decode_uvarint(raw_mat, p_g, end_g)
        zz_dd, p_d = _decode_uvarint(raw_mat, p_d, end_d)
        r_len, p_l = _decode_uvarint(raw_mat, p_l, end_l)
        d_dist = (zz_dd >> 1) ^ -(zz_dd & 1)
        o_pos = prev_end + gap_o
        dist = prev_dist + d_dist
        r_pos = o_pos - dist
        out.append((o_pos, r_pos, r_len))
        prev_end = o_pos + r_len
        prev_dist = dist
    return out

class HoloPyrrhaMacroScout:
    """Shift-invariant 4-vertex pyramid macro-scout for O(1)-RAM long-range deduplication."""

    def __init__(self, policy: dict | None = None) -> None:
        self.pol = dict(PYRRHA_POLICY)
        if policy:
            self.pol.update(policy)

    def should_activate(self, total_bytes: int) -> bool:
        if os.environ.get("SHARK_DISABLE_B2", "").strip() == "1":
            return False
        return bool(self.pol["enabled"]) and total_bytes >= int(self.pol["min_stream_bytes"])

    @staticmethod
    def remap_chunk_plan(old_plan: list[int] | None, ref_records: list[tuple[int, int, int]], compacted_bytes: int, max_chunk_bytes: int, header_prefix_bytes: int | None = None) -> list[int] | None:
        """Maps original file boundaries across PYR2/PYR3 intervals in O(log R) onto the compacted stream."""
        if not old_plan or compacted_bytes <= 0:
            return None
        hdr_prefix = header_prefix_bytes if header_prefix_bytes is not None else (16 + len(ref_records) * 20)
        rem_starts = [r[0] for r in ref_records]
        cum_removed = [0]
        acc = 0
        for _, _, r_len in ref_records:
            acc += r_len
            cum_removed.append(acc)

        def _map_offset(orig_off: int) -> int:
            idx = bisect_right(rem_starts, orig_off) - 1
            removed_before = cum_removed[idx] if idx >= 0 else 0
            if idx >= 0:
                o_pos, _, r_len = ref_records[idx]
                if orig_off > o_pos:
                    removed_before += min(r_len, orig_off - o_pos)
            return hdr_prefix + max(0, orig_off - removed_before)

        new_plan: list[int] = []
        orig_cursor = 0
        mapped_prev = 0
        for part_sz in old_plan:
            orig_cursor += part_sz
            mapped_cur = min(compacted_bytes, _map_offset(orig_cursor))
            seg = mapped_cur - mapped_prev
            while seg > max_chunk_bytes:
                new_plan.append(max_chunk_bytes)
                mapped_prev += max_chunk_bytes
                seg -= max_chunk_bytes
            if seg > 0:
                new_plan.append(seg)
                mapped_prev = mapped_cur
        if mapped_prev < compacted_bytes:
            tail = compacted_bytes - mapped_prev
            while tail > max_chunk_bytes:
                new_plan.append(max_chunk_bytes)
                tail -= max_chunk_bytes
            if tail > 0:
                new_plan.append(tail)
        return new_plan if sum(new_plan) == compacted_bytes else None

    @staticmethod
    def _fast_pregate_z(in_stream, total_bytes: int, min_dist: int) -> bool:
        """100% deterministic <3ms pure-integer Z sample probe for long-range repeats."""
        if total_bytes < max(8192, min_dist * 2):
            return False
        anchors: dict[int, int] = {}
        hits = 0
        step = max(4096, total_bytes // 64)
        pos = 0
        while pos + 4096 <= total_bytes:
            in_stream.seek(pos)
            blk = in_stream.read(4096)
            for off in range(0, len(blk) - 64, 8):
                w0, w1, w2, w3 = struct.unpack_from("<4Q", blk, off)
                sig = ((w0 * 11400714819323198485) ^ (w1 * 14029467366897019727) ^ (w2 * 1609587929392839161) ^ w3) & 0xFFFFFFFFFFFFFFFF
                prev = anchors.get(sig)
                if prev is not None and ((pos + off) - prev) >= min_dist:
                    hits += 1
                    if hits >= 3:
                        in_stream.seek(0)
                        return True
                elif prev is None:
                    anchors[sig] = pos + off
            pos += step
        in_stream.seek(0)
        return False

    def compact_stream(self, in_stream, out_stream, total_bytes: int, progress_cb=None) -> dict:
        """Compacts a seekable input stream deterministically in O(1) RAM."""
        t0 = time.perf_counter()
        min_b = int(self.pol["min_node_bytes"])
        max_b = int(self.pol["max_node_bytes"])
        mask = int(self.pol["anchor_mask"])
        horizon = int(self.pol["local_horizon_bytes"])
        scan_blk = int(self.pol["scan_block_bytes"])
        max_atlas = int(self.pol["max_atlas_entries"])
        slots = int(self.pol["atlas_table_slots"])
        s_magic = self.pol["stream_magic"]
        in_stream.seek(0)

        if not self._fast_pregate_z(in_stream, total_bytes, horizon):
            dt = max(0.001, time.perf_counter() - t0)
            return {
                "active": False,
                "native_c99": bool(HAS_B2_C99),
                "orig_bytes": total_bytes,
                "compacted_bytes": total_bytes,
                "dedup_hits": 0,
                "dedup_saved_bytes": 0,
                "pyrrha_dedup_permille": 0,
                "atlas_nodes": 0,
                "ref_records": [],
                "header_prefix_bytes": 0,
                "elapsed_sec": dt,
            }

        c_atlas = B2_C99_LIB.shark_b2_atlas_create(slots, max_atlas) if B2_C99_LIB is not None else None
        atlas = None if c_atlas else _FlatZPyramidAtlas(slots=slots, max_entries=max_atlas)
        max_cands = max(65536, (scan_blk // max(1, min_b)) + 16)
        c_st_arr = (ctypes.c_uint32 * max_cands)() if c_atlas else None
        c_ref_arr = (ctypes.c_uint64 * max_cands)() if c_atlas else None
        c_ln_arr = (ctypes.c_uint32 * max_cands)() if c_atlas else None
        ref_records: list[tuple[int, int, int]] = []
        carry = bytearray()
        global_pos = 0
        dedup_saved = 0

        def _fetch_sorted_refs(reqs: list[tuple[int, int, int]]) -> dict[int, bytes]:
            if not reqs:
                return {}
            saved_pos = in_stream.tell()
            order = sorted(reqs, key=lambda x: x[1])
            fetched: dict[int, bytes] = {}
            cache_off = -1
            cache_buf = b""
            for node_idx, r_off, ln in order:
                if cache_off <= r_off and (r_off + ln) <= (cache_off + len(cache_buf)):
                    rel = r_off - cache_off
                    fetched[node_idx] = cache_buf[rel : rel + ln]
                else:
                    read_sz = max(ln, 32 * 1024 * 1024)
                    in_stream.seek(r_off)
                    cache_buf = in_stream.read(read_sz)
                    cache_off = r_off
                    if len(cache_buf) >= ln:
                        fetched[node_idx] = cache_buf[:ln]
            in_stream.seek(saved_pos)
            return fetched

        def _scan_block(buf_bytes: bytes, base_off: int, flush_all: bool) -> int:
            nonlocal dedup_saved
            n = len(buf_bytes)
            if n < min_b and not flush_all:
                return 0

            if c_atlas is not None:
                c_buf = (ctypes.c_uint8 * n).from_buffer_copy(buf_bytes)
                out_cnt = ctypes.c_int32(0)
                out_used = ctypes.c_int32(0)
                rc = B2_C99_LIB.shark_b2_scan_block(
                    c_atlas,
                    c_buf,
                    n,
                    base_off,
                    min_b,
                    max_b,
                    mask,
                    horizon,
                    1 if flush_all else 0,
                    c_st_arr,
                    c_ref_arr,
                    c_ln_arr,
                    max_cands,
                    ctypes.byref(out_cnt),
                    ctypes.byref(out_used),
                )
                if rc == 0:
                    cnt_val = int(out_cnt.value)
                    cand_reqs = [(i, int(c_ref_arr[i]), int(c_ln_arr[i])) for i in range(cnt_val)]
                    fetched_map = _fetch_sorted_refs(cand_reqs)
                    for i in range(cnt_val):
                        ref_bytes = fetched_map.get(i)
                        if ref_bytes is None:
                            continue
                        st = int(c_st_arr[i])
                        ln = int(c_ln_arr[i])
                        ref_pos = int(c_ref_arr[i])
                        node_pos = base_off + st
                        if ref_bytes == buf_bytes[st : st + ln]:
                            if ref_records and (ref_records[-1][0] + ref_records[-1][2]) == node_pos and (ref_records[-1][1] + ref_records[-1][2]) == ref_pos:
                                prev_o, prev_r, prev_l = ref_records[-1]
                                ref_records[-1] = (prev_o, prev_r, prev_l + ln)
                                dedup_saved += ln
                            else:
                                ref_records.append((node_pos, ref_pos, ln))
                                dedup_saved += max(0, ln - 20)
                    return int(out_used.value)

            arr = np.frombuffer(buf_bytes, dtype=np.uint8)
            if n >= 4:
                w = (
                    arr[:-3].astype(np.uint32)
                    + (arr[1:-2].astype(np.uint32) << 3)
                    + (arr[2:-1].astype(np.uint32) << 6)
                    + (arr[3:].astype(np.uint32) << 9)
                )
                triggers = np.flatnonzero((w & np.uint32(mask)) == 0)
            else:
                triggers = np.empty(0, dtype=np.int64)

            cuts = _build_pyramid_cuts(n, triggers, min_b, max_b, flush_all)
            if len(cuts) < 2:
                return 0

            starts = cuts[:-1]
            ends = cuts[1:]
            lens = ends - starts
            q = lens // 4

            csum = np.empty(n + 1, dtype=np.int64)
            csum[0] = 0
            np.cumsum(arr, dtype=np.int64, out=csum[1:])

            m0 = csum[starts + q] - csum[starts]
            m1 = csum[starts + 2 * q] - csum[starts + q]
            m2 = csum[starts + 3 * q] - csum[starts + 2 * q]
            m3 = csum[ends] - csum[starts + 3 * q]

            cand_reqs = []
            for i in range(len(lens)):
                st = int(starts[i])
                ln = int(lens[i])
                node_pos = base_off + st
                ref_pos, _ = atlas.lookup_or_insert(
                    int(m0[i]), int(m1[i]), int(m2[i]), int(m3[i]), ln, node_pos
                )
                if ref_pos is not None and (node_pos - ref_pos) > horizon and ln > 24:
                    cand_reqs.append((i, ref_pos, ln))

            fetched_map = _fetch_sorted_refs(cand_reqs)
            for i, ref_pos, ln in cand_reqs:
                ref_bytes = fetched_map.get(i)
                if ref_bytes is None:
                    continue
                st = int(starts[i])
                node_pos = base_off + st
                if ref_bytes == buf_bytes[st : st + ln]:
                    if ref_records and (ref_records[-1][0] + ref_records[-1][2]) == node_pos and (ref_records[-1][1] + ref_records[-1][2]) == ref_pos:
                        prev_o, prev_r, prev_l = ref_records[-1]
                        ref_records[-1] = (prev_o, prev_r, prev_l + ln)
                        dedup_saved += ln
                    else:
                        ref_records.append((node_pos, ref_pos, ln))
                        dedup_saved += max(0, ln - 20)

            return int(ends[-1])

        try:
            while True:
                chunk = in_stream.read(scan_blk)
                if not chunk:
                    break
                carry.extend(chunk)
                if len(carry) >= scan_blk:
                    used = _scan_block(bytes(carry), global_pos, flush_all=False)
                    if used > 0:
                        del carry[:used]
                        global_pos += used
                    if progress_cb is not None:
                        progress_cb(global_pos, total_bytes, dedup_saved)

            if carry:
                used = _scan_block(bytes(carry), global_pos, flush_all=True)
                global_pos += used
            if progress_cb is not None:
                progress_cb(global_pos, total_bytes, dedup_saved)
        finally:
            if c_atlas is not None:
                atlas_count = int(B2_C99_LIB.shark_b2_atlas_count(c_atlas))
                B2_C99_LIB.shark_b2_atlas_destroy(c_atlas)
                c_atlas = None
            else:
                atlas_count = atlas.count if atlas is not None else 0
                del atlas
            gc.collect()

        vec_blob = _pack_pyr3_vector_blob(ref_records)
        hdr_prefix_len = 20 + len(vec_blob)
        out_stream.seek(0)
        out_buf = bytearray()
        out_buf.extend(s_magic + struct.pack(">QII", total_bytes, len(ref_records), len(vec_blob)))
        out_buf.extend(vec_blob)

        in_stream.seek(0)
        cursor = 0
        for o_pos, _, r_len in ref_records:
            lit_len = o_pos - cursor
            while lit_len > 0:
                step = min(16 * 1024 * 1024, lit_len)
                out_buf.extend(in_stream.read(step))
                if len(out_buf) >= 16 * 1024 * 1024:
                    out_stream.write(out_buf)
                    out_buf.clear()
                lit_len -= step
            in_stream.seek(o_pos + r_len)
            cursor = o_pos + r_len

        rem_tail = total_bytes - cursor
        while rem_tail > 0:
            step = min(16 * 1024 * 1024, rem_tail)
            out_buf.extend(in_stream.read(step))
            if len(out_buf) >= 16 * 1024 * 1024:
                out_stream.write(out_buf)
                out_buf.clear()
            rem_tail -= step
        if out_buf:
            out_stream.write(out_buf)
            out_buf.clear()

        out_stream.flush()
        comp_len = out_stream.tell()
        dt = max(0.001, time.perf_counter() - t0)
        saved_real = max(0, total_bytes - comp_len)
        pyrrha_dedup_permille = (saved_real * 1000) // max(1, total_bytes)

        return {
            "active": True,
            "native_c99": bool(HAS_B2_C99),
            "orig_bytes": total_bytes,
            "compacted_bytes": comp_len,
            "dedup_hits": len(ref_records),
            "dedup_saved_bytes": saved_real,
            "pyrrha_dedup_permille": int(pyrrha_dedup_permille),
            "atlas_nodes": atlas_count,
            "ref_records": ref_records,
            "header_prefix_bytes": hdr_prefix_len,
            "elapsed_sec": dt,
        }

    def expand_stream(self, in_stream, out_stream) -> int:
        """Expands a PYR3/PYR2 stream bit-identically with strict bounds checks."""
        hdr = in_stream.read(16)
        if len(hdr) != 16 or hdr[:4] not in (b"PYR2", b"PYR3"):
            raise ValueError("Invalid PYR2/PYR3 Holo-Pyrrha stream header.")
        ver_magic = hdr[:4]
        expected_orig, num_refs = struct.unpack(">QI", hdr[4:16])
        if expected_orig > (16 * 1024 * 1024 * 1024) or num_refs > (expected_orig // 20) + 1:
            raise ValueError("PYR stream size or reference count exceeds valid bounds.")

        ref_records: list[tuple[int, int, int]] = []
        if ver_magic == b"PYR3":
            blob_len_raw = in_stream.read(4)
            if len(blob_len_raw) != 4:
                raise ValueError("Truncated PYR3 vector header.")
            (blob_len,) = struct.unpack(">I", blob_len_raw)
            if blob_len > (num_refs * 32) + 128:
                raise ValueError("PYR3 vector blob exceeds valid bounds.")
            vec_blob = in_stream.read(blob_len)
            if len(vec_blob) != blob_len:
                raise ValueError("Truncated PYR3 vector matrix.")
            ref_records = _unpack_pyr3_vector_blob(vec_blob, num_refs)
        else:
            tbl_bytes = in_stream.read(num_refs * 20)
            if len(tbl_bytes) != num_refs * 20:
                raise ValueError("Truncated PYR2 reference table.")
            for i in range(num_refs):
                ref_records.append(struct.unpack_from(">QQI", tbl_bytes, i * 20))
        comp_body = in_stream.read()
        try:
            in_stream.close()
        except Exception:
            pass
        out_buf = bytearray(expected_orig)
        if B2_C99_LIB is not None and len(ref_records) > 0:
            n_r = len(ref_records)
            o_arr = np.fromiter((r[0] for r in ref_records), dtype=np.uint64, count=n_r)
            r_arr = np.fromiter((r[1] for r in ref_records), dtype=np.uint64, count=n_r)
            l_arr = np.fromiter((r[2] for r in ref_records), dtype=np.uint32, count=n_r)
            c_in = (ctypes.c_uint8 * len(comp_body)).from_buffer_copy(comp_body) if comp_body else ctypes.POINTER(ctypes.c_uint8)()
            c_out = (ctypes.c_uint8 * expected_orig).from_buffer(out_buf)
            rc = B2_C99_LIB.shark_b2_expand_buffer(
                c_in,
                len(comp_body),
                o_arr.ctypes.data_as(ctypes.POINTER(ctypes.c_uint64)),
                r_arr.ctypes.data_as(ctypes.POINTER(ctypes.c_uint64)),
                l_arr.ctypes.data_as(ctypes.POINTER(ctypes.c_uint32)),
                n_r,
                c_out,
                expected_orig,
            )
            if rc != 0:
                raise ValueError(f"C99 B2 expand failed (rc={rc}).")
            del c_out
        else:
            mv = memoryview(out_buf)
            src_pos = 0
            cursor = 0
            for o_pos, r_pos, r_len in ref_records:
                if o_pos < cursor or r_len == 0 or (o_pos + r_len) > expected_orig:
                    raise ValueError(f"Invalid PYR2/PYR3 interval bounds (pos={o_pos}, cursor={cursor}, len={r_len}).")
                lit_len = o_pos - cursor
                if lit_len > 0:
                    if src_pos + lit_len > len(comp_body):
                        raise ValueError("Unexpected EOF in PYR literal stream.")
                    mv[cursor:o_pos] = comp_body[src_pos : src_pos + lit_len]
                    src_pos += lit_len
                if (r_pos + r_len) > o_pos:
                    raise ValueError(f"Invalid PYR back-reference (pos={o_pos}, ref={r_pos}+{r_len}).")
                mv[o_pos : o_pos + r_len] = mv[r_pos : r_pos + r_len]
                cursor = o_pos + r_len
            rem_tail = expected_orig - cursor
            if rem_tail > 0:
                if src_pos + rem_tail != len(comp_body):
                    raise ValueError("Unexpected EOF at end of PYR stream.")
                mv[cursor:expected_orig] = comp_body[src_pos:]
            mv.release()

        out_stream.seek(0)
        mv_out = memoryview(out_buf)
        for off in range(0, expected_orig, 16 * 1024 * 1024):
            out_stream.write(mv_out[off : off + 16 * 1024 * 1024])
        mv_out.release()
        del out_buf
        out_stream.flush()

        actual_written = out_stream.tell()
        if actual_written != expected_orig:
            raise ValueError(f"PYR size invariant violated: {actual_written} != {expected_orig}")
        return actual_written

holo_pyrrha_scout = HoloPyrrhaMacroScout()

