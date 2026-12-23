# ==============================================================================
# FILE:         shark_preinflate.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     EULNO
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       Clean-Room RFC-1951 Pre-Inflate & Bit-Exact Container Filter (Wrapper)
# VERSION:      v2.0.0-beta
# DATE:         2026-12-21 08:44
#
# DESCRIPTION:  Headless, DLL-hijack-safe ctypes wrapper for dll/shark_preinflate.dll.
#               Transforms RFC-1951 Deflate members inside ZIP-family containers
#               (ZIP, DOCX, XLSX, PPTX, JAR, APK) into "EINF" raw+residual blocks
#               while guaranteeing 100% SHA-512 bit-identical container reconstruction.
# ==============================================================================

import os
import sys
import struct
import ctypes

EZIP_MAGIC = b"EZIP"
EZIP_VERSION = 1
EZIP_MAX_CONTAINER_BYTES = 128 * 1024 * 1024
EZIP_MAX_MEMBER_BYTES = 64 * 1024 * 1024
EZIP_MAX_SEGMENTS = 4096
SEG_PASSTHROUGH = 0
SEG_EINF_DEFLATE = 1


def _load_preinflate_dll():
    commands_dir = os.path.dirname(os.path.abspath(__file__))
    root_dir = os.path.dirname(commands_dir)
    lib_name = "shark_preinflate.dll" if sys.platform == "win32" else "libshark_preinflate.so"
    for cand_dir in (os.path.join(root_dir, "dll"), os.path.join(commands_dir, "dll"), commands_dir):
        cand = os.path.realpath(os.path.join(cand_dir, lib_name))
        if os.path.isfile(cand):
            try:
                if sys.platform == "win32":
                    os.add_dll_directory(os.path.dirname(cand))
                    lib = ctypes.CDLL(cand, winmode=0)
                else:
                    lib = ctypes.CDLL(cand)
                lib.shark_preinflate_fwd_bound.argtypes = (ctypes.c_size_t, ctypes.c_size_t)
                lib.shark_preinflate_fwd_bound.restype = ctypes.c_size_t
                lib.shark_preinflate_fwd.argtypes = (
                    ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t
                )
                lib.shark_preinflate_fwd.restype = ctypes.c_size_t
                lib.shark_preinflate_inv_size.argtypes = (ctypes.c_char_p, ctypes.c_size_t)
                lib.shark_preinflate_inv_size.restype = ctypes.c_size_t
                lib.shark_preinflate_inv.argtypes = (
                    ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p, ctypes.c_size_t
                )
                lib.shark_preinflate_inv.restype = ctypes.c_size_t
                return lib
            except (OSError, AttributeError):
                continue
    return None

_PREINF_LIB = _load_preinflate_dll()
HAS_PREINFLATE_C99 = _PREINF_LIB is not None

def preinflate_zip_container(zip_bytes: bytes) -> bytes | None:
    """Splits a ZIP-family container into bit-exact passthrough & EINF Deflate segments."""
    n = len(zip_bytes)
    if not HAS_PREINFLATE_C99 or n < 30 or n > EZIP_MAX_CONTAINER_BYTES:
        return None
    if zip_bytes[:4] != b"PK\x03\x04":
        return None

    segments: list[tuple[int, bytes]] = []
    pos = 0
    copy_start = 0
    inflated_count = 0

    while pos + 30 <= n:
        if zip_bytes[pos : pos + 4] != b"PK\x03\x04":
            break
        gp_flag, comp_method = struct.unpack_from("<HH", zip_bytes, pos + 6)
        comp_sz, uncomp_sz, fn_len, ex_len = struct.unpack_from("<IIHH", zip_bytes, pos + 18)
        hdr_end = pos + 30 + fn_len + ex_len
        data_end = hdr_end + comp_sz
        if hdr_end > n or data_end > n:
            return None

        has_data_desc = (gp_flag & 0x0008) != 0
        is_encrypted = (gp_flag & 0x0001) != 0
        can_inflate = (
            (comp_method == 8)
            and (not has_data_desc)
            and (not is_encrypted)
            and (32 <= comp_sz <= EZIP_MAX_MEMBER_BYTES)
            and (comp_sz <= uncomp_sz <= EZIP_MAX_MEMBER_BYTES)
        )
        if can_inflate:
            out_cap = int(_PREINF_LIB.shark_preinflate_fwd_bound(comp_sz, uncomp_sz))
            if out_cap > 0:
                out_buf = ctypes.create_string_buffer(out_cap)
                written = int(_PREINF_LIB.shark_preinflate_fwd(
                    zip_bytes[hdr_end:data_end], comp_sz, out_buf, out_cap
                ))
                if written >= 20:
                    actual_raw = struct.unpack_from("<I", out_buf.raw, 8)[0]
                    if actual_raw != uncomp_sz:
                        return None
                    if hdr_end > copy_start:
                        segments.append((SEG_PASSTHROUGH, zip_bytes[copy_start:hdr_end]))
                    segments.append((SEG_EINF_DEFLATE, out_buf.raw[:written]))
                    copy_start = data_end
                    inflated_count += 1
                    if len(segments) >= EZIP_MAX_SEGMENTS - 1:
                        break
        pos = data_end

    if inflated_count == 0:
        return None
    if copy_start < n:
        segments.append((SEG_PASSTHROUGH, zip_bytes[copy_start:n]))
    if len(segments) > EZIP_MAX_SEGMENTS:
        return None

    out_parts = [struct.pack("<4sBBI", EZIP_MAGIC, EZIP_VERSION, 0, len(segments))]
    for seg_type, seg_data in segments:
        out_parts.append(struct.pack("<BI", seg_type, len(seg_data)))
        out_parts.append(seg_data)
    ezip_res = b"".join(out_parts)
    if len(ezip_res) > EZIP_MAX_CONTAINER_BYTES:
        return None
    try:
        if restore_zip_container(ezip_res) != zip_bytes:
            return None
    except Exception:
        return None
    return ezip_res


def restore_zip_container(ezip_bytes: bytes) -> bytes:
    """Restores the exact original ZIP-family container from an EZIP stream (100% bit-exact)."""
    n = len(ezip_bytes)
    if n < 10 or ezip_bytes[:4] != EZIP_MAGIC:
        raise ValueError("Invalid EZIP container signature.")
    ver, _, seg_count = struct.unpack_from("<BBI", ezip_bytes, 4)
    if ver != EZIP_VERSION or seg_count == 0 or seg_count > 65536:
        raise ValueError("Unsupported EZIP version or segment count.")

    pos = 10
    total_out = 0
    out_parts: list[bytes] = []

    for _ in range(seg_count):
        if pos + 5 > n:
            raise ValueError("Truncated EZIP segment header.")
        seg_type, seg_len = struct.unpack_from("<BI", ezip_bytes, pos)
        pos += 5
        if seg_len > EZIP_MAX_CONTAINER_BYTES or pos + seg_len > n:
            raise ValueError("EZIP segment bounds exceeded (§ 7).")
        seg_payload = ezip_bytes[pos : pos + seg_len]
        pos += seg_len

        if seg_type == SEG_PASSTHROUGH:
            total_out += seg_len
            if total_out > EZIP_MAX_CONTAINER_BYTES:
                raise ValueError("EZIP restored container exceeds safe limit (§ 7).")
            out_parts.append(seg_payload)
        elif seg_type == SEG_EINF_DEFLATE:
            if not HAS_PREINFLATE_C99:
                raise RuntimeError("shark_preinflate.dll is required to restore EZIP containers.")
            orig_comp_len = int(_PREINF_LIB.shark_preinflate_inv_size(seg_payload, seg_len))
            if orig_comp_len == 0 or orig_comp_len > EZIP_MAX_MEMBER_BYTES:
                raise ValueError("Corrupted EINF member header inside EZIP (§ 7).")
            total_out += orig_comp_len
            if total_out > EZIP_MAX_CONTAINER_BYTES:
                raise ValueError("EZIP restored container exceeds safe limit (§ 7).")
            rec_buf = ctypes.create_string_buffer(orig_comp_len)
            written = int(_PREINF_LIB.shark_preinflate_inv(
                seg_payload, seg_len, rec_buf, orig_comp_len
            ))
            if written != orig_comp_len:
                raise ValueError("EINF inverse reconstruction length mismatch (§ 1).")
            out_parts.append(rec_buf.raw[:written])
        else:
            raise ValueError(f"Unknown EZIP segment type: {seg_type}")

    if pos != n:
        raise ValueError("Trailing bytes detected after EZIP segments (§ 7).")
    return b"".join(out_parts)

if __name__ == "__main__":
    import io
    import hashlib
    import zipfile

    assert HAS_PREINFLATE_C99, "shark_preinflate.dll not loaded!"
    mem_zip = io.BytesIO()
    with zipfile.ZipFile(mem_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        zf.writestr("word/document.xml", "<w:document><w:p>Euler & Noether Symmetry</w:p></w:document>\n" * 400)
        zf.writestr("xl/sharedStrings.xml", "<sst><si><t>Deterministic Integer Engine</t></si></sst>\n" * 400)
    orig_zip = mem_zip.getvalue()
    ezip_blob = preinflate_zip_container(orig_zip)
    assert ezip_blob is not None and len(ezip_blob) > len(orig_zip)
    restored_zip = restore_zip_container(ezip_blob)
    assert hashlib.sha512(restored_zip).digest() == hashlib.sha512(orig_zip).digest()

    # Negative test: forged/truncated ZIP header must be rejected by Zero-Trust guard
    forged_zip = bytearray(orig_zip)
    forged_zip[18:22] = (999999).to_bytes(4, "little")
    assert preinflate_zip_container(bytes(forged_zip)) is None
    print(f"[PREINFLATE PASS] ZIP={len(orig_zip):,} B -> EZIP={len(ezip_blob):,} B -> SHA-512 + Forgery-Guard OK!")



