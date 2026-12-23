# ==============================================================================
# FILE:         commands/shark_normalizer.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     EULNO
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       Deterministic PE-Section x86/x86-64 E8/E9 Address Normalizer (Pure Z)
# VERSION:      v2.0.0-beta
# DATE:         2026-12-21 22:05
#
# DESCRIPTION:  Bijective pure-integer (Z / 2^32 Z) CALL (0xE8) and JMP (0xE9)
#               relative-to-absolute branch address normalizer for x86/x86-64
#               PE executable sections with dll/shark_normalizer.dll acceleration.
# ==============================================================================

import ctypes
import os
import sys
import struct

from shark_config import PE_BCJ_POLICY

_CMD_DIR = os.path.dirname(os.path.abspath(__file__))
_ROOT_DIR = os.path.dirname(_CMD_DIR)

def _load_pe_bcj_c99():
    lib_name = "shark_normalizer.dll" if sys.platform == "win32" else "libshark_normalizer.so"
    for cand_dir in (os.path.join(_ROOT_DIR, "dll"), os.path.join(_CMD_DIR, "dll"), _CMD_DIR):
        cand = os.path.realpath(os.path.join(cand_dir, lib_name))
        if os.path.isfile(cand):
            try:
                if os.name == "nt" and hasattr(os, "add_dll_directory"):
                    os.add_dll_directory(os.path.dirname(cand))
                lib = ctypes.CDLL(cand, winmode=0) if sys.platform == "win32" else ctypes.CDLL(cand)
                lib.shark_pe_bcj_transform.argtypes = [
                    ctypes.c_void_p, ctypes.c_uint64, ctypes.c_uint64, ctypes.c_uint64, ctypes.c_uint32, ctypes.c_int32
                ]
                lib.shark_pe_bcj_transform.restype = ctypes.c_int32
                return lib
            except (OSError, AttributeError):
                continue
    return None

_PE_BCJ_LIB = _load_pe_bcj_c99()
HAS_PE_BCJ_C99 = _PE_BCJ_LIB is not None

_IMAGE_SCN_CNT_CODE = 0x00000020
_IMAGE_FILE_MACHINE_I386 = 0x014C
_IMAGE_FILE_MACHINE_AMD64 = 0x8664

def extract_pe_code_sections(buf: bytes | bytearray | memoryview) -> list[tuple[str, int, int, int]]:
    """Deterministically parses all valid code sections (IMAGE_SCN_CNT_CODE) from a PE header in pure Z."""
    n = len(buf)
    if n < 0x100 or buf[0] != 0x4D or buf[1] != 0x5A:
        return []
    pe_off = int.from_bytes(buf[0x3C:0x40], "little")
    if pe_off < 0x40 or pe_off + 24 > n:
        return []
    if buf[pe_off : pe_off + 4] != b"PE\x00\x00":
        return []
    machine, num_sec, _, _, _, opt_sz, _ = struct.unpack_from("<HHIIIHH", buf, pe_off + 4)
    if machine not in (_IMAGE_FILE_MACHINE_I386, _IMAGE_FILE_MACHINE_AMD64) or num_sec == 0 or num_sec > 96:
        return []
    sec_table_off = pe_off + 24 + opt_sz
    if sec_table_off < pe_off + 24 or sec_table_off + (num_sec * 40) > n:
        return []

    sections: list[tuple[str, int, int, int]] = []
    for idx in range(num_sec):
        off = sec_table_off + (idx * 40)
        raw_name = bytes(buf[off : off + 8]).rstrip(b"\x00").decode("ascii", "replace")
        v_size, v_addr, raw_sz, raw_ptr, _, _, _, _, chars = struct.unpack_from("<IIIIIIHHI", buf, off + 8)
        if not (chars & _IMAGE_SCN_CNT_CODE):
            continue
        if raw_sz < 16 or raw_ptr < sec_table_off + (num_sec * 40):
            continue
        eff_sz = min(raw_sz, v_size) if v_size > 0 else raw_sz
        raw_end = raw_ptr + eff_sz
        if raw_end > n or raw_end <= raw_ptr + 5:
            continue
        sections.append((raw_name or f"SEC_{idx}", raw_ptr, raw_end, v_addr))
    return sections

def transform_pe_e8e9_inplace(
    mv: bytearray | memoryview,
    encode: bool = True,
    file_label: str = "",
    audit_samples: list[str] | None = None,
) -> int:
    """Bijective x86/x86-64 E8/E9 address normalization in Z / 2^32 Z across verified PE code sections."""
    if not PE_BCJ_POLICY["enabled"]:
        return 0
    n = len(mv)
    if n < int(PE_BCJ_POLICY["min_file_bytes"]) or n > int(PE_BCJ_POLICY["max_file_bytes"]):
        return 0
    sections = extract_pe_code_sections(mv)
    if not sections:
        return 0

    hits = 0
    max_samples = int(PE_BCJ_POLICY["max_audit_samples_per_run"])
    if _PE_BCJ_LIB is not None and audit_samples is None:
        raw_view = memoryview(mv)
        c_buf = (ctypes.c_uint8 * n).from_buffer(raw_view)
        ptr = ctypes.cast(c_buf, ctypes.c_void_p)
        enc_flag = 1 if encode else 0
        for _, raw_ptr, raw_end, v_addr in sections:
            hits += int(_PE_BCJ_LIB.shark_pe_bcj_transform(ptr, n, raw_ptr, raw_end, v_addr & 0xFFFFFFFF, enc_flag))
        raw_view.release()
        return hits

    for sec_name, raw_ptr, raw_end, v_addr in sections:
        limit = raw_end - 5
        p = raw_ptr
        while p <= limit:
            op = mv[p]
            if op == 0xE8 or op == 0xE9:
                rel_val = int.from_bytes(mv[p + 1 : p + 5], "little")
                rva_pos = (v_addr + (p - raw_ptr)) & 0xFFFFFFFF
                new_val = ((rel_val + rva_pos + 5) if encode else (rel_val - rva_pos - 5)) & 0xFFFFFFFF
                new_bytes = new_val.to_bytes(4, "little")
                if audit_samples is not None and len(audit_samples) < max_samples and hits < 3:
                    old_hex = bytes(mv[p : p + 5]).hex().upper()
                    new_hex = f"{op:02X}" + new_bytes.hex().upper()
                    audit_samples.append(f"  [{file_label} | {sec_name} @ 0x{p:06X}] {old_hex} -> {new_hex}")
                mv[p + 1 : p + 5] = new_bytes
                hits += 1
                p += 5
            else:
                p += 1
    return hits

