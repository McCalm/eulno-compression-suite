# ==============================================================================
# FILE:         commands/shark_pack.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     ENSHARK
# PROJECT:      enshark (.esk) — Deterministic Integer & Neural Compression Engine
# MODULE:       CLI Pack/Extract Orchestrator, ENSH v1 Bundler & Self-Test Suite
# VERSION:      v2.2.0-beta
# DATE:         2026-12-31
#
# DESCRIPTION:  Official CLI entry-point for enshark (.esk). Implements the canonical
#               flags (-c, -x, -o, -m, -e, -f, -u, -bi, --self-test, --key-file),
#               AI-ordered ENSH v1 directory bundling with Pre-Inflate (EZIP),
#               PE-BCJ & WAV-D2 filters, SHA-512 deduplication, B2 Holo-Pyrrha
#               macro-deduplication, and the built-in 6-stage RFC self-test suite.
# ==============================================================================


from __future__ import annotations

import argparse
import getpass
import hashlib
import io
import multiprocessing as mp
import os
import re
import shutil
import signal
import stat
import struct
import sys
import tempfile
import threading
import time
import zipfile

_CMD_DIR = os.path.dirname(os.path.abspath(__file__))
if _CMD_DIR not in sys.path:
    sys.path.insert(0, _CMD_DIR)

if sys.platform == "win32":
    _dll_dir = os.path.realpath(os.path.join(os.path.dirname(_CMD_DIR), "dll"))
    if os.path.isdir(_dll_dir):
        os.add_dll_directory(_dll_dir)

from shark_ai_brain import (
    ARCHITECTURE_FINGERPRINT_16,
    COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01,
    NATIVE_MATH_LIBRARY,
    NATIVE_WORKER_LIBRARY,
    TetrahedronPyramidBrain,
    estimate_chunk_ki_work_weights,
    extract_unified_geometry_physics_sensors_36,
    get_autonomous_pyramid_brain,
    verify_all_bijective_operators_self_test,
)


from shark_abbrevs import print_shorts_glossary

from shark_config import (
    SHARK_CLI_BANNER,
    SHARK_VERSION,
    TELEMETRY_POLICY,
    SharkUserError,
    get_mode_profile,
    load_global_config,
    normalize_mode_name,
    render_cli_line,
)

from shark_controlling import GroundTruthRecorder

from shark_engine import (
    ESK_BASE_HDR_FMT,
    ESK_BASE_HDR_LEN,
    ESK_MAGIC,
    FLAG_ENCRYPTED,
    HAS_SHARK_VAULT,
    LEGACY_ELP8_MAGIC,
    _VAULT_C99_LIB,
    build_esk_probe_challenge,
    compress_file_stream,
    decompress_file_stream,
    get_hardware_telemetry,
    resolve_office_hardware_plan,
    respond_esk_probe,
    verify_esk_probe_ack,
)

from shark_finder import holo_pyrrha_scout
from shark_normalizer import transform_pe_e8e9_inplace
from shark_preinflate import HAS_PREINFLATE_C99, preinflate_zip_container, restore_zip_container
from shark_telemetry import (
    LiveProgressTicker,
    enable_windows_ansi,
    estimate_extract_profile,
    print_5point_verification,
    print_header_block,
    print_summary_telemetry,
)

ENSH_MAGIC = b"ENSH"
ENSH_VERSION = 1

ENSH_ENTRY_FILE = 0
ENSH_ENTRY_DIR = 1
ENSH_ENTRY_REF = 2

ENSH_FILT_NONE = 0
ENSH_FILT_TRANSFORM = 1
ENSH_FILT_EZIP = 2

BSI_MIN_PASSWORD_LEN = 12
CUSTOM_MIN_PASSWORD_LEN = 8
MAX_PASSWORD_LEN = 256

_TRIVIAL_PATTERNS = ("password", "passwort", "123456", "qwerty", "qwertz", "admin", "enshark", "shark")

def _validate_vault_password(pw: str, enforce_bsi: bool = True) -> None:
    """Validates password under strict BSI policy (min 12, 4 classes) or custom mode (min 8)."""
    if not pw:
        raise SharkUserError("Password must not be empty.")
    if pw != pw.strip():
        raise SharkUserError("Leading or trailing spaces are not allowed.")
    if len(pw) > MAX_PASSWORD_LEN:
        raise SharkUserError(f"Maximum {MAX_PASSWORD_LEN} characters exceeded.")
    if not enforce_bsi:
        if len(pw) < CUSTOM_MIN_PASSWORD_LEN:
            raise SharkUserError(f"Minimum {CUSTOM_MIN_PASSWORD_LEN} characters required in custom mode (got {len(pw)}).")
        return
    if len(pw) < BSI_MIN_PASSWORD_LEN:
        raise SharkUserError(f"BSI Password Policy: minimum {BSI_MIN_PASSWORD_LEN} characters required (got {len(pw)}).")
    missing = []
    if not any(ch.isupper() for ch in pw):
        missing.append("1 uppercase letter (A-Z)")
    if not any(ch.islower() for ch in pw):
        missing.append("1 lowercase letter (a-z)")
    if not any(ch.isdigit() for ch in pw):
        missing.append("1 digit (0-9)")
    if not any((not ch.isalnum()) and (not ch.isspace()) for ch in pw):
        missing.append("1 special character")
    if missing:
        raise SharkUserError("BSI Password Policy: missing " + ", ".join(missing) + ".")
    low = pw.lower()
    for pat in _TRIVIAL_PATTERNS:
        if pat in low:
            raise SharkUserError(f"BSI Password Policy: trivial pattern '{pat}' is not permitted.")

def _prompt_new_vault_password(enforce_bsi: bool = True) -> str:
    """Interactive password setup with clear policy header and retry loop."""
    if enforce_bsi:
        print("[BSI Password Policy] Minimum 12 characters: uppercase, lowercase, digit and special character.")
    else:
        ansi_ok = enable_windows_ansi()
        warn_txt = "[WARNING] Custom password mode active: deviates from German BSI security standards (min. 8 chars)."
        print(f"\033[91m{warn_txt}\033[0m" if ansi_ok else warn_txt)
    for attempt in range(1, 6):
        pw = getpass.getpass("Enter password (XChaCha20): ")
        try:
            _validate_vault_password(pw, enforce_bsi=enforce_bsi)
        except SharkUserError as err:
            print(f"[Password Check] {err} Please try again ({attempt}/5).")
            continue
        pw_confirm = getpass.getpass("Confirm password: ")
        if pw != pw_confirm:
            print(f"[Password Check] Password confirmation does not match. Please try again ({attempt}/5).")
            continue
        return pw
    raise SharkUserError("Password setup aborted after 5 unsuccessful attempts.")

def _load_key_file(key_path: str) -> bytes:
    with open(os.path.realpath(key_path), "rb") as f:
        key = f.read(65537)
    if len(key) == 0:
        raise SharkUserError("Key file must not be empty.")
    if len(key) > 65536:
        raise SharkUserError("Key file exceeds maximum safe size (64 KiB).")
    return key

def _peek_archive_flags(path: str) -> int:
    with open(os.path.realpath(path), "rb") as f:
        hdr = f.read(ESK_BASE_HDR_LEN)
        if len(hdr) < ESK_BASE_HDR_LEN:
            raise SharkUserError("Truncated ESK archive header.")
        magic, _, flags, _, _, _ = struct.unpack(ESK_BASE_HDR_FMT, hdr)
        if magic not in (ESK_MAGIC, LEGACY_ELP8_MAGIC):
            raise SharkUserError("Invalid ESK archive magic bytes.")
        return flags

def verify_and_sanitize_relpath(rel_path: str, base_out_dir: str) -> str:
    """Enforces strict Zip-Slip / Path-Traversal protection (RFC Section 5)."""
    if not rel_path or rel_path.startswith(("/", "\\")) or ":" in rel_path or "\x00" in rel_path:
        raise SharkUserError(f"Unsafe path rejected inside ENSH container: {rel_path!r}")
    parts = rel_path.replace("\\", "/").split("/")
    if any(p in ("", ".", "..") for p in parts):
        raise SharkUserError(f"Path traversal segment rejected inside ENSH container: {rel_path!r}")
    base_real = os.path.realpath(base_out_dir)
    target_real = os.path.realpath(os.path.join(base_real, *parts))
    if os.path.commonpath([base_real, target_real]) != base_real or target_real == base_real:
        raise SharkUserError(f"Path escapes destination root: {rel_path!r}")
    return target_real

def _detect_ensh_prefilter(head: bytes) -> str:
    """Identifies reversible container/signal prefilter opportunities from magic bytes."""
    if len(head) >= 4:
        if head[:4] == b"PK\x03\x04":
            return "ZIP_DEFLATE"
        if head[:4] == b"RIFF" and len(head) >= 36 and head[8:12] == b"WAVE":
            fmt_tag, ch, _, _, _, bits = struct.unpack_from("<HHIIHH", head, 20)
            if fmt_tag == 1 and ch in (1, 2) and bits == 16:
                return f"WAV_{ch}ch_16b"
        if head[:2] == b"MZ" and len(head) >= 0x40:
            pe_off = int.from_bytes(head[0x3C:0x40], "little")
            if 0x40 <= pe_off <= len(head) - 6 and head[pe_off : pe_off + 4] == b"PE\x00\x00":
                mach = int.from_bytes(head[pe_off + 4 : pe_off + 6], "little")
                if mach in (0x014C, 0x8664):
                    return "CODE_PE_X86"
    return "DIRECT"

def _apply_wav_pcm16_d2_inplace(mv: memoryview, channels: int, encode: bool) -> None:
    """Bijective 2nd-order PCM16 delta filter in Z / 2^16 Z over the RIFF data chunk."""
    n = len(mv)
    pos = 12
    data_off = data_end = -1
    while pos + 8 <= n:
        cid = bytes(mv[pos : pos + 4])
        csz = int.from_bytes(mv[pos + 4 : pos + 8], "little")
        cstart = pos + 8
        cend = min(n, cstart + csz)
        if cid == b"data":
            data_off, data_end = cstart, cend
            break
        pos = cend + (csz & 1)
    if data_off < 0 or data_end - data_off < channels * 6:
        return
    step = channels * 2
    usable = ((data_end - data_off) // step) * step
    sub = mv[data_off : data_off + usable]
    arr = memoryview(sub).cast("H")
    total_s = len(arr)
    if encode:
        for i in range(total_s - 1, (channels * 2) - 1, -1):
            arr[i] = (arr[i] - 2 * arr[i - channels] + arr[i - 2 * channels]) & 0xFFFF
        for i in range((channels * 2) - 1, channels - 1, -1):
            arr[i] = (arr[i] - arr[i - channels]) & 0xFFFF
    else:
        for i in range(channels, min(total_s, channels * 2)):
            arr[i] = (arr[i] + arr[i - channels]) & 0xFFFF
        for i in range(channels * 2, total_s):
            arr[i] = (arr[i] + 2 * arr[i - channels] - arr[i - 2 * channels]) & 0xFFFF
    arr.release()

def _file_sha512_streamed(path: str) -> bytes:
    h = hashlib.sha512()
    with open(path, "rb") as rf:
        while True:
            blk = rf.read(4 * 1024 * 1024)
            if not blk:
                break
            h.update(blk)
    return h.digest()

def _scan_file_sensors_streaming(path: str, file_size: int) -> list[int]:
    """Scans 100% of file bytes sequentially in O(1) RAM (16 MiB buffer) and aggregates the 36 physics sensors."""
    acc = [0] * 36
    total_w = 0
    step_buf = 16 * 1024 * 1024
    with open(path, "rb") as rf:
        rem = file_size
        while rem > 0:
            blk = rf.read(min(step_buf, rem))
            if not blk:
                break
            b_len = len(blk)
            s36 = extract_unified_geometry_physics_sensors_36(blk)
            for j in range(36):
                acc[j] += int(s36[j]) * b_len
            total_w += b_len
            rem -= b_len
    if total_w <= 0:
        return [0] * 36
    return [acc[j] // total_w for j in range(36)]

def _ai_rank_ensh_files(
    file_items: list[tuple[str, str, int]],
    preinf_cache: dict[str, bytes],
    mode: str = "balanced",
) -> list[tuple[int, int, int, int, str, str, int]]:
    """Lets the 3D-Tetrahedron Pyramid AI scan 100% of every file (O(1) RAM) and order the stream by resonance."""
    brain = get_autonomous_pyramid_brain() or TetrahedronPyramidBrain()
    ranked: list[tuple[int, int, int, int, str, str, int]] = []
    for rel_f, full_f, f_sz in file_items:
        if f_sz == 0:
            ranked.append((0, 0, 0, 0, rel_f, full_f, 0))
            continue
        s36: list[int] | None = None
        try:
            with open(full_f, "rb") as rf:
                head = rf.read(512)
                pf_kind = _detect_ensh_prefilter(head)
                if HAS_PREINFLATE_C99 and pf_kind == "ZIP_DEFLATE" and 30 <= f_sz <= 128 * 1024 * 1024:
                    rf.seek(0)
                    raw_zip = rf.read(f_sz)
                    if len(raw_zip) == f_sz:
                        ezip_b = preinflate_zip_container(raw_zip)
                        if ezip_b is not None:
                            preinf_cache[full_f] = ezip_b
                            s36 = extract_unified_geometry_physics_sensors_36(ezip_b)
            if s36 is None:
                s36 = _scan_file_sensors_streaming(full_f, f_sz)
        except OSError:
            ranked.append((1, 0, 100, 100, rel_f, full_f, f_sz))
            continue

 #       top, _, _ = brain.predict_pyramid_action(s36, mode=mode)
 #       is_bypass = 1 if top.collector_id == COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01 else 0
 #       ext_low = os.path.splitext(rel_f)[1].lower()
 #       sort_grp = (int(top.core_class_id) << 24) | (int(top.collector_id) << 16) | int(top.action_index)
 #       ranked.append((is_bypass, sort_grp, ext_low, int(s36[1]) // 40, rel_f, full_f, f_sz))

 #   ranked.sort(key=lambda t: (t[0], t[1], t[2], t[3], t[4]))
 #   return ranked

        top, _, _ = brain.predict_pyramid_action(s36, mode=mode)
        is_bypass = 1 if top.collector_id == COL_00_RAW_BYPASS_0D_RW00_REF_06_00_01 else 0
        if normalize_mode_name(mode) == "fast":
            ext_low = os.path.splitext(rel_f)[1].lower()
            sort_grp = (int(top.core_class_id) << 24) | (int(top.collector_id) << 16) | int(top.action_index)
            ranked.append((is_bypass, sort_grp, ext_low, int(s36[1]) // 40, rel_f, full_f, f_sz))
        else:
            ranked.append((is_bypass, int(top.action_index), int(s36[1]) // 40, int(s36[2]) // 40, rel_f, full_f, f_sz))

    ranked.sort(key=lambda t: (t[0], t[1], t[2], t[3], t[4]))
    return ranked

def bundle_directory_ensh(
    src_dir: str, out_stream, progress_cb=None, cancel_event=None,
    chunk_size_hint: int = 16 * 1024 * 1024, gt_recorder: GroundTruthRecorder | None = None,
    mode: str = "balanced",
) -> tuple[int, int, int, list[int], list[str], bytes]:
    """Bundles directory into AI-ordered ENSH v1 stream (Pre-Inflate EZIP, PE-BCJ, WAV-D2 & SHA-512 dedup)."""
    src_real = os.path.realpath(src_dir)
    empty_dirs: list[tuple[str, str]] = []
    raw_files: list[tuple[str, str, int]] = []
    size_counts: dict[int, int] = {}
    tot_raw_bytes = 0

    for root, dirs, files in os.walk(src_real, followlinks=False):
        dirs.sort()
        files.sort()
        for dname in dirs:
            full_d = os.path.join(root, dname)
            st = os.lstat(full_d)
            if stat.S_ISLNK(st.st_mode):
                raise SharkUserError(f"Symlink rejected during ENSH bundling: {full_d}")
            rel_d = os.path.relpath(full_d, src_real).replace("\\", "/")
            if not os.listdir(full_d):
                empty_dirs.append((rel_d, full_d))
        for fname in files:
            full_f = os.path.join(root, fname)
            st = os.lstat(full_f)
            if stat.S_ISLNK(st.st_mode):
                raise SharkUserError(f"Symlink rejected during ENSH bundling: {full_f}")
            if not stat.S_ISREG(st.st_mode):
                continue
            rel_f = os.path.relpath(full_f, src_real).replace("\\", "/")
            f_sz = int(st.st_size)
            raw_files.append((rel_f, full_f, f_sz))
            size_counts[f_sz] = size_counts.get(f_sz, 0) + 1
            tot_raw_bytes += f_sz

    preinf_cache: dict[str, bytes] = {}
    ai_files = _ai_rank_ensh_files(raw_files, preinf_cache, mode=mode)
    total_entries = len(empty_dirs) + len(ai_files)

    hasher = hashlib.sha512()
    hdr0 = ENSH_MAGIC + struct.pack(">BI", ENSH_VERSION, total_entries)
    out_stream.write(hdr0)
    hasher.update(hdr0)
    stream_pos = 9

    plan_sizes: list[int] = []
    plan_labels: list[str] = []
    cur_bucket = 0
    done_raw = 0
    seen_sha512: dict[tuple[int, bytes], int] = {}
    emitted_file_idx = 0
    max_rfc_chunk = min(int(chunk_size_hint), 64 * 1024 * 1024)

    def _emit_bytes(blob: bytes | memoryview) -> None:
        nonlocal stream_pos
        out_stream.write(blob)
        hasher.update(blob)
        stream_pos += len(blob)

    for rel_d, _ in empty_dirs:
        if cancel_event is not None and cancel_event.is_set():
            raise SharkUserError("Directory bundling cancelled by user.")
        rel_b = rel_d.encode("utf-8")
        _emit_bytes(struct.pack(">BHB", ENSH_ENTRY_DIR, len(rel_b), ENSH_FILT_NONE) + rel_b)

    prev_bypass = 0
    for idx, (is_bypass, _, _, _, rel_p, full_p, f_sz) in enumerate(ai_files):
        if cancel_event is not None and cancel_event.is_set():
            raise SharkUserError("Directory bundling cancelled by user.")
        if is_bypass == 1 and prev_bypass == 0 and stream_pos > cur_bucket:
            plan_sizes.append(stream_pos - cur_bucket)
            plan_labels.append(ai_files[idx - 1][4] if idx > 0 else "ENSH_STRUCT")
            cur_bucket = stream_pos
        prev_bypass = is_bypass
        rel_b = rel_p.encode("utf-8")

        if f_sz > 0 and size_counts.get(f_sz, 0) > 1:
            f_dig = _file_sha512_streamed(full_p)
            dup_key = (f_sz, f_dig)
            if dup_key in seen_sha512:
                ref_idx = seen_sha512[dup_key]
                _emit_bytes(struct.pack(">BHBQI", ENSH_ENTRY_REF, len(rel_b), ENSH_FILT_NONE, f_sz, ref_idx) + rel_b)
                emitted_file_idx += 1
                done_raw += f_sz
                continue
            seen_sha512[dup_key] = emitted_file_idx

        ezip_blob = preinf_cache.pop(full_p, None)
        if ezip_blob is not None:
            _emit_bytes(struct.pack(">BHBQQ", ENSH_ENTRY_FILE, len(rel_b), ENSH_FILT_EZIP, f_sz, len(ezip_blob)) + rel_b)
            span_start = stream_pos
            _emit_bytes(ezip_blob)
            if gt_recorder is not None:
                gt_recorder.record_span(span_start, stream_pos, "EZIP_PREINFLATE", rel_p)
            emitted_file_idx += 1
            done_raw += f_sz
        else:
            with open(full_p, "rb") as ff:
                head = ff.read(512)
                pf_kind = _detect_ensh_prefilter(head) if is_bypass == 0 else "DIRECT"
                use_tf = pf_kind in ("CODE_PE_X86", "WAV_1ch_16b", "WAV_2ch_16b") and f_sz <= (256 * 1024 * 1024)
                filt_code = ENSH_FILT_TRANSFORM if use_tf else ENSH_FILT_NONE
                _emit_bytes(struct.pack(">BHBQ", ENSH_ENTRY_FILE, len(rel_b), filt_code, f_sz) + rel_b)
                span_start = stream_pos
                if f_sz > 0:
                    if use_tf:
                        ff.seek(0)
                        raw_buf = bytearray(ff.read(f_sz))
                        if len(raw_buf) != f_sz:
                            raise SharkUserError(f"Short read while bundling file: {full_p}")
                        mv = memoryview(raw_buf)
                        if pf_kind == "CODE_PE_X86":
                            transform_pe_e8e9_inplace(mv, encode=True, file_label=rel_p)
                        elif pf_kind.startswith("WAV_"):
                            _apply_wav_pcm16_d2_inplace(mv, 2 if pf_kind.startswith("WAV_2ch") else 1, encode=True)
                        _emit_bytes(mv)
                        mv.release()
                    else:
                        ff.seek(0)
                        rem = f_sz
                        while rem > 0:
                            blk = ff.read(min(16 * 1024 * 1024, rem))
                            if not blk:
                                raise SharkUserError(f"Unexpected EOF while bundling file: {full_p}")
                            _emit_bytes(blk)
                            rem -= len(blk)
                if gt_recorder is not None:
                    gt_recorder.record_span(span_start, stream_pos, pf_kind, rel_p)
                emitted_file_idx += 1
                done_raw += f_sz

        while (stream_pos - cur_bucket) >= max_rfc_chunk:
            plan_sizes.append(max_rfc_chunk)
            plan_labels.append(f"({idx + 1}/{len(ai_files)}) {rel_p}")
            cur_bucket += max_rfc_chunk
        if progress_cb is not None and (idx % 8 == 0 or idx == len(ai_files) - 1):
            progress_cb(0, 0, done_raw, max(1, tot_raw_bytes), "Prepare Files", f"({idx + 1}/{len(ai_files)}) {rel_p}")

    while (stream_pos - cur_bucket) > max_rfc_chunk:
        plan_sizes.append(max_rfc_chunk)
        plan_labels.append(ai_files[-1][4] if ai_files else "ENSH_STREAM")
        cur_bucket += max_rfc_chunk
    if stream_pos > cur_bucket:
        plan_sizes.append(stream_pos - cur_bucket)
        plan_labels.append(ai_files[-1][4] if ai_files else "ENSH_STREAM")

    out_stream.flush()
    return stream_pos, tot_raw_bytes, total_entries, plan_sizes, plan_labels, hasher.digest()

def extract_directory_ensh(in_stream, out_dir: str, progress_cb=None, cancel_event=None) -> int:
    """Restores all directories, files, EZIP containers & duplicates from an ENSH v1 stream."""
    os.makedirs(out_dir, exist_ok=True)
    hdr = in_stream.read(9)
    if len(hdr) != 9 or hdr[:4] != ENSH_MAGIC:
        raise SharkUserError("Invalid ENSH directory archive header.")
    ver, num_entries = struct.unpack(">BI", hdr[4:9])
    if ver != ENSH_VERSION or num_entries > 10_000_000:
        raise SharkUserError(f"Unsupported ENSH version ({ver}) or entry count ({num_entries}).")

    restored_files: list[str] = []
    for idx in range(num_entries):
        if cancel_event is not None and cancel_event.is_set():
            raise SharkUserError("Directory extraction cancelled by user.")
        eh = in_stream.read(4)
        if len(eh) != 4:
            raise SharkUserError("Truncated ENSH entry header.")
        etype, name_len, filt_flag = struct.unpack(">BHB", eh)

        if etype == ENSH_ENTRY_DIR:
            rel_p = in_stream.read(name_len).decode("utf-8")
            os.makedirs(verify_and_sanitize_relpath(rel_p, out_dir), exist_ok=True)
            continue

        if etype == ENSH_ENTRY_REF:
            meta_b = in_stream.read(12)
            if len(meta_b) != 12:
                raise SharkUserError("Truncated ENSH duplicate reference metadata.")
            f_sz, ref_idx = struct.unpack(">QI", meta_b)
            rel_p = in_stream.read(name_len).decode("utf-8")
            dst_f = verify_and_sanitize_relpath(rel_p, out_dir)
            if ref_idx >= len(restored_files):
                raise SharkUserError(f"Invalid forward duplicate reference in ENSH: {rel_p}")
            src_ref = restored_files[ref_idx]
            if os.path.getsize(src_ref) != f_sz:
                raise SharkUserError(f"Duplicate reference size mismatch in ENSH: {rel_p}")
            os.makedirs(os.path.dirname(dst_f), exist_ok=True)
            shutil.copyfile(src_ref, dst_f)
            restored_files.append(dst_f)
            if progress_cb is not None and (idx % 8 == 0 or idx == num_entries - 1):
                progress_cb(idx + 1, num_entries, 0, 0, "Restore Files", f"({idx + 1}/{num_entries}) {rel_p}")
            continue

        if etype != ENSH_ENTRY_FILE:

            raise SharkUserError(f"Unknown ENSH entry type: {etype}")

        sz_b = in_stream.read(8)
        if len(sz_b) != 8:
            raise SharkUserError("Truncated ENSH file size field.")
        (f_sz,) = struct.unpack(">Q", sz_b)
        stored_sz = f_sz
        if filt_flag == ENSH_FILT_EZIP:
            st_b = in_stream.read(8)
            if len(st_b) != 8:
                raise SharkUserError("Truncated ENSH EZIP stored length.")
            (stored_sz,) = struct.unpack(">Q", st_b)

        rel_p = in_stream.read(name_len).decode("utf-8")
        dst_f = verify_and_sanitize_relpath(rel_p, out_dir)
        os.makedirs(os.path.dirname(dst_f), exist_ok=True)

        with open(dst_f, "wb") as out_f:
            if filt_flag == ENSH_FILT_EZIP:
                ezip_blob = in_stream.read(stored_sz)
                if len(ezip_blob) != stored_sz:
                    raise SharkUserError(f"Truncated EZIP payload for {rel_p}.")
                raw_zip = restore_zip_container(ezip_blob)
                del ezip_blob
                if len(raw_zip) != f_sz:
                    raise SharkUserError(f"EZIP restored length mismatch for {rel_p}.")
                out_f.write(raw_zip)
                del raw_zip
            elif f_sz > 0 and filt_flag == ENSH_FILT_TRANSFORM:
                raw_buf = bytearray(in_stream.read(f_sz))
                if len(raw_buf) != f_sz:
                    raise SharkUserError(f"Truncated filtered payload for {rel_p}.")
                mv = memoryview(raw_buf)
                try:
                    if raw_buf[:2] == b"MZ":
                        transform_pe_e8e9_inplace(mv, encode=False, file_label=rel_p)
                    elif raw_buf[:4] == b"RIFF" and len(raw_buf) >= 36 and raw_buf[8:12] == b"WAVE":
                        ch = struct.unpack_from("<H", raw_buf, 22)[0]
                        _apply_wav_pcm16_d2_inplace(mv, ch if ch in (1, 2) else 1, encode=False)
                    out_f.write(mv)
                finally:
                    mv.release()
                    del mv, raw_buf
            else:
                rem = f_sz
                while rem > 0:
                    blk = in_stream.read(min(16 * 1024 * 1024, rem))
                    if not blk:
                        raise SharkUserError(f"Truncated payload for {rel_p}.")
                    out_f.write(blk)
                    rem -= len(blk)
                    del blk

        restored_files.append(dst_f)
        if progress_cb is not None and (idx % 8 == 0 or idx == num_entries - 1):
            progress_cb(idx + 1, num_entries, 0, 0, "Restore Files", f"({idx + 1}/{num_entries}) {rel_p}")

    return num_entries

def _compute_file_sha512(stream, length: int) -> bytes:
    stream.seek(0)
    h = hashlib.sha512()
    rem = length
    while rem > 0:
        blk = stream.read(min(16 * 1024 * 1024, rem))
        if not blk:
            break
        h.update(blk)
        rem -= len(blk)
    stream.seek(0)
    return h.digest()

def _build_chunk_weights(stream, plan_sizes: list[int], mode: str) -> list[int]:
    weights: list[int] = []
    pos = 0
    for sz in plan_sizes:
        stream.seek(pos)
        sample = stream.read(min(sz, 65536))
        enc_us, _ = estimate_chunk_ki_work_weights(sample, mode=mode)
        scale_f = max(1, (sz + 65535) // 65536)
        weights.append(max(1, enc_us * scale_f))
        pos += sz
    stream.seek(0)
    return weights

def run_self_test() -> bool:
    """Built-in 6-Stage RFC, Vault C99, Pyramid AI, ENSH v1 & Brain Seal Self-Test."""
    workers, _, sc, _ = resolve_office_hardware_plan(0, "balanced", False)
    tel = get_hardware_telemetry(workers, "balanced", sc, False, False)
    from shark_ai_brain import _CACHED_BRAIN_SHA512
    from shark_config import OFFICIAL_SBW2_BRAIN_SHA512

    use_bin_flag = ("--use-binary" in sys.argv) or ("-u" in sys.argv)
    brain_obj = get_autonomous_pyramid_brain(allow_custom=use_bin_flag)

    k_parts = []
    if NATIVE_MATH_LIBRARY is not None:
        k_parts.append("C99 Math (23 Ops)")
    if NATIVE_WORKER_LIBRARY is not None:
        k_parts.append("Worker (6 Col)")
    if HAS_SHARK_VAULT:
        k_parts.append("Vault AEAD")
    if HAS_PREINFLATE_C99:
        k_parts.append("EZIP")
    kernel_str = " | ".join(k_parts) if k_parts else "Unavailable"
    if brain_obj is not None:
        tag_s = "OFFICIAL" if (OFFICIAL_SBW2_BRAIN_SHA512 and _CACHED_BRAIN_SHA512 == OFFICIAL_SBW2_BRAIN_SHA512.strip().lower()) else "CUSTOM -u"
        ai_str = f"SBW2 v4 | FP={ARCHITECTURE_FINGERPRINT_16} | {brain_obj.sample_count:,} Samples [{tag_s}]"
    else:
        ai_str = f"Cold-Start Integer Mode | FP={ARCHITECTURE_FINGERPRINT_16}"

    print(render_cli_line("PHASE_HEADER", 0))
    print(render_cli_line("PHASE_HEADER", 1))
    print(render_cli_line("PHASE_HEADER", 0))
    print(render_cli_line("PHASE_HEADER", 3, "6-Stage System Verification (23 Ops, 6 Col, Vault, AI)"))
    print(render_cli_line("PHASE_HEADER", 11, kernel_str))
    print(render_cli_line("PHASE_HEADER", 12, ai_str))
    log_c = tel.get("logical_cores", tel.get("threads", os.cpu_count() or tel["phys_cores"]))
    print(render_cli_line("PHASE_HEADER", 4, f"{tel['phys_cores']} Physical Cores ({log_c} Logical Threads)"))
    print(render_cli_line("PHASE_HEADER", 7, tel.get("ram_line", f"~{tel.get('budget_mb', 0) / 1024:.2f} GB | Free: {tel.get('free_ram_mb', 0) / 1024:.1f} / {tel.get('total_ram_mb', 0) / 1024:.1f} GB")))
    print(render_cli_line("PHASE_HEADER", 5, tel.get("cache_line", f"L1: {tel.get('l1_kb', 32)} KB/core | L2: {tel.get('l2_kb', 1024) / 1024:.1f} MB/core | L3: {tel.get('l3_kb', 0) / 1024:.1f} MB")))
    print(render_cli_line("PHASE_HEADER", 0))

    verify_all_bijective_operators_self_test()
    from shark_ai_brain import (
        COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01,
        COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01,
        COL_03_WORD_SONAR_1D_RW22_REF_06_03_01,
        COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01,
        COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01,
        COL_06_LDR22_MAX_1D_RW22_REF_06_06_01,
        _decode_collector_pyrlz_col02,
        _decode_collector_rans_col01,
        _decode_collector_simple_c99,
        _decode_collector_word_col03,
        _encode_any_collector,
    )
    txt_sp1 = b"The deterministic integer compression engine Euler and Noether symmetry invariant 2026.\n" * 1800
    txt_sp0 = b"<tag>EulerNoether2026</tag><node>SymmetryInvariant</node><val>12345678</val>" * 2000
    bin_160k = (b"\x55\x48\x89\xE5\xE8\x12\x34\x56\x78\x90\x5D\xC3" * 8192) + struct.pack("<I", 0x3F800000) * 16384
    dict_64k = bin_160k[:65536]
    stress_cases = (
        (COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01, 16, txt_sp1, None),
        (COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01, 16, bin_160k, dict_64k),
        (COL_03_WORD_SONAR_1D_RW22_REF_06_03_01, 16, txt_sp1, None),
        (COL_03_WORD_SONAR_1D_RW22_REF_06_03_01, 16, txt_sp0, None),
        (COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01, 16, txt_sp1, None),
        (COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01, 16, bin_160k, None),
        (COL_06_LDR22_MAX_1D_RW22_REF_06_06_01, 16, txt_sp0, None),
    )
    for col_id, sc_t, payload_t, dict_t in stress_cases:
        c_blob = _encode_any_collector(col_id, payload_t, sc_t, dict_t)
        assert c_blob is not None and len(c_blob) < len(payload_t)
        if col_id == COL_01_TEXT_RANS_CTX_1D_RW22_REF_06_01_01:
            rec_t = _decode_collector_rans_col01(c_blob, len(payload_t))
        elif col_id == COL_02_BINARY_PYRLZ_1D_RW22_REF_06_02_01:
            rec_t = _decode_collector_pyrlz_col02(c_blob, len(payload_t), dict_t)
        elif col_id == COL_03_WORD_SONAR_1D_RW22_REF_06_03_01:
            rec_t = _decode_collector_word_col03(c_blob, len(payload_t))
        elif col_id == COL_04_BWT_CONTEXT_1D_RW22_REF_06_04_01:
            rec_t = _decode_collector_simple_c99("shark_worker_col_04_bwt_ctx_inv", c_blob, len(payload_t), "COL_04")
        elif col_id == COL_05_VORTEX_WAVE_1D_RW22_REF_06_05_01:
            rec_t = _decode_collector_simple_c99("shark_worker_col_05_vortex_wave_inv", c_blob, len(payload_t), "COL_05")
        else:
            rec_t = _decode_collector_simple_c99("shark_worker_col_06_ldr22_max_inv", c_blob, len(payload_t), "COL_06")
        assert rec_t == payload_t

    sample = txt_sp1[:120000] + bin_160k[:40000]
    h_a = hashlib.sha512(sample).digest()
    arc_a, rec_a = io.BytesIO(), io.BytesIO()
    st1 = compress_file_stream(io.BytesIO(sample), arc_a, len(sample), h_a, mode="balanced")
    arc_a.seek(0)
    decompress_file_stream(arc_a, rec_a)
    assert rec_a.getvalue() == sample
    print(render_cli_line("PHASE_SELFTEST", 0))
    print(f"       -> {', '.join(f'{k} x{v}' for k, v in st1['modes'].items())}")

    key = b"shark-rfc-audit-key"
    test_pw = "Vault#2026!Secure"
    _validate_vault_password(test_pw, enforce_bsi=True)
    assert HAS_SHARK_VAULT and _VAULT_C99_LIB is not None and _VAULT_C99_LIB.shark_vault_selftest() == 0
    arc_enc, rec_enc = io.BytesIO(), io.BytesIO()
    compress_file_stream(io.BytesIO(sample), arc_enc, len(sample), h_a, mode="balanced", auth_key=key, password=test_pw)
    arc_enc.seek(0)
    decompress_file_stream(arc_enc, rec_enc, auth_key=key, password=test_pw)
    assert rec_enc.getvalue() == sample
    print(render_cli_line("PHASE_SELFTEST", 1))
    print(render_cli_line("PHASE_SELFTEST", 2))

    arc_0, rec_0 = io.BytesIO(), io.BytesIO()
    compress_file_stream(io.BytesIO(b""), arc_0, 0, hashlib.sha512(b"").digest(), password=test_pw)
    arc_0.seek(0)
    decompress_file_stream(arc_0, rec_0, password=test_pw)
    assert len(rec_0.getvalue()) == 0

    # RFC Falsification & Differential Tests (Commission Audit Suite)
    # (a) Differential Seekable vs. Socket-Streaming (0x20) + 0xFE Handshake
    arc_strm, rec_strm = io.BytesIO(), io.BytesIO()
    compress_file_stream(io.BytesIO(sample), arc_strm, 0, b"\x00" * 64, mode="balanced", auth_key=key, password=test_pw, streaming_mode=True)
    arc_strm.seek(0)
    prim_88 = arc_strm.read(88)
    probe_frm, nonce_c = build_esk_probe_challenge()
    ack_frm = respond_esk_probe(probe_frm, prim_88)
    max_c_negotiated, _ = verify_esk_probe_ack(ack_frm, nonce_c, prim_88)
    assert max_c_negotiated > 0
    arc_strm.seek(0)
    decompress_file_stream(arc_strm, rec_strm, auth_key=key, password=test_pw)
    assert rec_strm.getvalue() == sample

    # (b) Trailing Bytes after TAG_FINAL MUST be rejected
    tampered_trail = io.BytesIO(arc_strm.getvalue() + b"\x00")
    try:
        decompress_file_stream(tampered_trail, io.BytesIO(), auth_key=key, password=test_pw)
        raise AssertionError("Trailing bytes after FINAL tag were not rejected!")
    except SharkUserError:
        pass

    # (c) TLV Amplification (>64 TLVs or 0-byte TLV value) MUST be rejected
    arc_tlv65, arc_tlv0 = io.BytesIO(), io.BytesIO()
    raw_tlv65 = b"".join(struct.pack(">BBH", 1, 0, 1) + b"x" for _ in range(65))
    bad_tlv65_hdr = struct.pack(ESK_BASE_HDR_FMT, ESK_MAGIC, 1, 0, len(raw_tlv65), 4, 0) + hashlib.sha512(b"test").digest() + raw_tlv65
    arc_tlv65.write(bad_tlv65_hdr)
    arc_tlv65.seek(0)
    try:
        decompress_file_stream(arc_tlv65, io.BytesIO())
        raise AssertionError("65 TLV records were not rejected!")
    except SharkUserError:
        pass

    bad_tlv0_hdr = struct.pack(ESK_BASE_HDR_FMT, ESK_MAGIC, 1, 0, 4, 4, 0) + hashlib.sha512(b"test").digest() + struct.pack(">BBH", 1, 0, 0)
    arc_tlv0.write(bad_tlv0_hdr)
    arc_tlv0.seek(0)
    try:
        decompress_file_stream(arc_tlv0, io.BytesIO())
        raise AssertionError("0-byte TLV value was not rejected!")
    except SharkUserError:
        pass

    print(render_cli_line("PHASE_SELFTEST", 3))


    tmp_dir = tempfile.mkdtemp(prefix="shark_test_")
    try:
        sub_d = os.path.join(tmp_dir, "src_dir")
        os.makedirs(os.path.join(sub_d, "empty_sub"))
        os.makedirs(os.path.join(sub_d, "nested"))
        p1 = b"Symmetry Invariant Payload\n" * 64
        wav_b = b"RIFF" + (4044).to_bytes(4, "little") + b"WAVEfmt " + (16).to_bytes(4, "little") + (1).to_bytes(2, "little") + (2).to_bytes(2, "little") + (44100).to_bytes(4, "little") + (176400).to_bytes(4, "little") + (4).to_bytes(2, "little") + (16).to_bytes(2, "little") + b"data" + (4000).to_bytes(4, "little") + bytes((i * 37) & 0xFF for i in range(4000))
        z_mem = io.BytesIO()
        with zipfile.ZipFile(z_mem, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
            zf.writestr("word/document.xml", "<w:document><w:p>enshark EZIP PreInflate</w:p></w:document>\n" * 200)
        docx_b = z_mem.getvalue()
        with open(os.path.join(sub_d, "a.txt"), "wb") as f:
            f.write(p1)
        with open(os.path.join(sub_d, "nested", "a_dup.txt"), "wb") as f:
            f.write(p1)
        with open(os.path.join(sub_d, "nested", "c_test.wav"), "wb") as f:
            f.write(wav_b)
        with open(os.path.join(sub_d, "nested", "d_office.docx"), "wb") as f:
            f.write(docx_b)

        ensh_buf, arc_d, dec_ensh = io.BytesIO(), io.BytesIO(), io.BytesIO()
        d_sz, _, fcnt, d_plan, d_lbls, d_h = bundle_directory_ensh(sub_d, ensh_buf)
        ensh_buf.seek(0)
        compress_file_stream(ensh_buf, arc_d, d_sz, d_h, password=test_pw, chunk_plan=d_plan, chunk_labels=d_lbls)
        arc_d.seek(0)
        decompress_file_stream(arc_d, dec_ensh, password=test_pw)
        dec_ensh.seek(0)
        out_d = os.path.join(tmp_dir, "restored_dir")
        assert extract_directory_ensh(dec_ensh, out_d) == fcnt
        assert os.path.isdir(os.path.join(out_d, "empty_sub"))
        assert open(os.path.join(out_d, "a.txt"), "rb").read() == p1
        assert open(os.path.join(out_d, "nested", "a_dup.txt"), "rb").read() == p1
        assert open(os.path.join(out_d, "nested", "c_test.wav"), "rb").read() == wav_b
        assert open(os.path.join(out_d, "nested", "d_office.docx"), "rb").read() == docx_b
        print(render_cli_line("PHASE_SELFTEST", 4))

        from shark_ai_brain import evaluate_sbw2_iq_bench_v1
        s36_probe = extract_unified_geometry_physics_sensors_36(sample[:4096])
        assert len(s36_probe) == 36
        active_b = brain_obj if brain_obj is not None else TetrahedronPyramidBrain()
        top_act, _, conf_pm = active_b.predict_pyramid_action(s36_probe, mode="balanced")
        assert 0 <= top_act.action_index < active_b.num_actions and 0 <= conf_pm <= 1000
        iq_rep = evaluate_sbw2_iq_bench_v1(active_b, _CACHED_BRAIN_SHA512 if brain_obj is not None else "")
        assert iq_rep["symmetry_ok"] is True
        print(render_cli_line("PHASE_SELFTEST", 5, ARCHITECTURE_FINGERPRINT_16, iq_rep["iq"]))
        print(render_cli_line("PHASE_HEADER", 0))
        return True

    finally:
        shutil.rmtree(tmp_dir, ignore_errors=True)

def _run_compress_cli(args, ini_cfg: dict, norm_mode: str, auth_key: bytes | None) -> None:
    if get_autonomous_pyramid_brain(allow_custom=bool(args.use_binary)) is None:
        fname = f"shark_brain_{ARCHITECTURE_FINGERPRINT_16}.bin"
        m_file = os.path.join(os.path.dirname(_CMD_DIR), "models", fname)
        if os.path.isfile(m_file) and not args.use_binary:
            raise SharkUserError(
                f"Unverified custom brain 'models/{fname}' detected.\n"
                "        Pass '-u' (--use-binary) to explicitly authorize a user-trained matrix."
            )
        raise SharkUserError(
            f"Missing required Pyramid AI model 'models/{fname}'.\n"
            "        No archive was created (untrained fallback packing is disabled)."
        )

    src = args.c_in
    if not os.path.exists(src):
        raise SharkUserError(f"Source path not found: {src}")


    if os.path.isfile(src) and not os.path.islink(src) and os.path.getsize(src) >= 5:
        with open(os.path.realpath(src), "rb") as chk_f:
            if chk_f.read(5) in (b"ESK!\x01", b"ELP8\x01"):
                raise SharkUserError(f"Source '{os.path.basename(src)}' is already an ESK/ELP8 archive. Use '-x' to extract it.")
    dst = args.out_path if args.out_path else (src.rstrip("/\\") + ".esk")
    if not dst.lower().endswith(".esk"):
        dst += ".esk"

    abs_dst = os.path.abspath(dst)
    if os.path.realpath(src) == os.path.realpath(dst):
        raise SharkUserError("Input and output paths must differ.")
    if os.path.islink(abs_dst):
        raise SharkUserError(f"Symlink target rejected: {abs_dst}")
    if os.path.exists(abs_dst) and not args.force:
        raise FileExistsError(abs_dst)

    os.makedirs(os.path.dirname(abs_dst), exist_ok=True)
    tmp_dst = abs_dst + ".tmp"
    if os.path.islink(tmp_dst):
        raise SharkUserError(f"Symlink temporary target rejected: {tmp_dst}")

    def _acquire_exclusive_tmp(p_tmp: str) -> int:
        try:
            fd = os.open(p_tmp, os.O_CREAT | os.O_EXCL | os.O_RDWR, 0o600)
        except FileExistsError:
            if not args.force:
                raise SharkUserError(f"Target archive '{abs_dst}' is locked or has an unfinished temporary file '{p_tmp}'.")
            try:
                fd = os.open(p_tmp, os.O_RDWR)
            except OSError:
                raise SharkUserError(f"Target archive '{abs_dst}' is currently locked by another running enshark process.")
        try:
            if sys.platform == "win32":
                import msvcrt
                msvcrt.locking(fd, msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
            os.ftruncate(fd, 0)
            os.lseek(fd, 0, os.SEEK_SET)
            return fd
        except OSError:
            os.close(fd)
            raise SharkUserError(f"Target archive '{abs_dst}' is currently locked by another running enshark process.")

    out_fd = _acquire_exclusive_tmp(tmp_dst)
    out_f = os.fdopen(out_fd, "w+b")
    committed = False
    try:
        enforce_bsi = bool(ini_cfg["bsi_password_policy"])
        pw = _prompt_new_vault_password(enforce_bsi=enforce_bsi) if args.encrypt else None
        if pw and not HAS_SHARK_VAULT:
            raise SharkUserError("shark_vault.dll is required for Argon2id + XChaCha20-Poly1305 encryption.")
        vault_str = ("XChaCha20 (BSI)" if enforce_bsi else "XChaCha20 (Custom)") if pw else ("HMAC-SHA512" if auth_key else "OFF (RFC Plain)")

        is_dir = os.path.isdir(src)
        est_bytes = 0 if is_dir else os.path.getsize(src)
        workers, eff_chunk_sz, sc, _ = resolve_office_hardware_plan(est_bytes, norm_mode, args.single_core, args.g8_scale, args.chunk_size)
        tel = get_hardware_telemetry(workers, norm_mode, sc, False, False, chunk_size=eff_chunk_sz)

        tel["use_binary"] = bool(args.use_binary)
        print_header_block(SHARK_VERSION, "Compress Directory" if is_dir else "Compress File", src, dst, norm_mode, sc, workers, vault_str, tel)

        prog_root = _CMD_DIR
        live_core = mp.Value("i", 0, lock=False)
        rate_mbps = float(TELEMETRY_POLICY["mode_mbps_per_core"].get(norm_mode, 4.5)) * max(1, workers)
        init_lbl = "Scanning & Bundling files..." if is_dir else os.path.basename(src)
        ticker = LiveProgressTicker("COMPRESS", max(1, est_bytes), est_mb_per_sec=rate_mbps, workers=workers, live_core_val=live_core, initial_file=init_lbl)
        cancel_evt = threading.Event()
        t0 = time.perf_counter()
        tmp_files: list[str] = []

        def _mk_temp(prefix: str):
            fd, p = tempfile.mkstemp(prefix=prefix, suffix=".tmp")
            os.close(fd)
            tmp_files.append(p)
            return open(p, "w+b")

        ticker.start()
        try:
            fcnt = 0
            display_orig_len = est_bytes
            plan_sizes: list[int] | None = None
            plan_labels: list[str] | None = None
            gt_rec = GroundTruthRecorder(enabled=bool(args.extra_debug), debug_manifest=bool(args.extra_debug))

            if is_dir:
                ensh_stream = _mk_temp("shark_ensh_")
                stream_len, raw_tot, fcnt, plan_sizes, plan_labels, anchor_hash = bundle_directory_ensh(
                    src, ensh_stream, progress_cb=ticker.update, cancel_event=cancel_evt,
                    chunk_size_hint=eff_chunk_sz, gt_recorder=gt_rec, mode=norm_mode,
                )
                display_orig_len = raw_tot
                work_stream = ensh_stream
            else:
                work_stream = open(os.path.realpath(src), "rb")
                stream_len = est_bytes
                anchor_hash = _compute_file_sha512(work_stream, stream_len)

            try:
                mode_allows_b2 = bool(get_mode_profile(norm_mode).get("use_b2", False))
                if mode_allows_b2 and (is_dir or stream_len >= 256 * 1024 * 1024) and holo_pyrrha_scout.should_activate(stream_len):
                    pyr_stream = _mk_temp("shark_pyr_")
                    b2_rep = holo_pyrrha_scout.compact_stream(work_stream, pyr_stream, stream_len)
                    if b2_rep["dedup_saved_bytes"] > (512 * 1024):
                        stream_len = int(b2_rep["compacted_bytes"])
                        anchor_hash = _compute_file_sha512(pyr_stream, stream_len)
                        if plan_sizes:
                            gt_rec.remap_with_b2(b2_rep.get("ref_records", []), header_prefix_bytes=b2_rep.get("header_prefix_bytes"))
                            plan_sizes = holo_pyrrha_scout.remap_chunk_plan(
                                plan_sizes, b2_rep.get("ref_records", []), stream_len,
                                min(eff_chunk_sz, 64 * 1024 * 1024), header_prefix_bytes=b2_rep.get("header_prefix_bytes"),
                            )
                        work_stream.close()
                        work_stream = pyr_stream
                work_stream.seek(0)
                gt_manifest_path = None
                if is_dir and plan_sizes:
                    ticker.set_plan_weights(_build_chunk_weights(work_stream, plan_sizes, norm_mode))
                    gt_manifest_path = gt_rec.finalize_manifest(plan_sizes)
                    if gt_manifest_path:
                        tmp_files.append(gt_manifest_path)
                stats = compress_file_stream(
                    work_stream, out_f, stream_len, anchor_hash, chunk_size=eff_chunk_sz, auth_key=auth_key, password=pw,
                    single_core=bool(args.single_core), progress_cb=ticker.update, mode=norm_mode, g8_scale=sc,
                    cancel_event=cancel_evt, active_gear_val=live_core, chunk_plan=plan_sizes, chunk_labels=plan_labels,
                    log_dir=prog_root if args.extra_debug else None, gt_manifest_path=gt_manifest_path,
                    allow_custom_brain=bool(args.use_binary),
                )
                out_f.flush()
                comp_sz = out_f.tell()
                out_f.close()
                if os.path.islink(abs_dst):
                    raise SharkUserError(f"Symlink target rejected before atomic commit: {abs_dst}")
                os.replace(tmp_dst, abs_dst)
                committed = True
            finally:
                work_stream.close()
        finally:
            ticker.stop()
            for tp in tmp_files:
                try:
                    os.remove(tp)
                except OSError:
                    pass
    finally:
        try:
            if not out_f.closed:
                out_f.close()
        except OSError:
            pass
        if not committed:
            try:
                if os.path.exists(tmp_dst) and not os.path.islink(tmp_dst):
                    os.remove(tmp_dst)
            except OSError:
                pass

    elapsed = max(0.001, time.perf_counter() - t0)
    stats["protocol"] = bool(args.protocol)

    print_summary_telemetry(display_orig_len, comp_sz, elapsed, stats["modes"], stats, debug=bool(args.extra_debug), base_dir=prog_root)

    hdr_bytes = 88 + (64 if auth_key else 0) + (40 if pw else 0)
    print_5point_verification(hdr_bytes, bool(pw), bool(auth_key), f"--mode {norm_mode} (Scale {sc}x | {workers} Cores)", stats["modes"], display_orig_len, is_dir, fcnt)

def _run_extract_cli(args, auth_key: bytes | None) -> None:
    src = args.x_in
    if not os.path.isfile(src):
        raise SharkUserError(f"Archive not found: {src}")
    low_src = src.lower()
    if args.out_path:
        dst = args.out_path
    elif low_src.endswith(".esk"):
        dst = src[:-4]
    elif low_src.endswith(".elp8"):
        dst = src[:-5]
    else:
        dst = src + ".out"
    if os.path.realpath(src) == os.path.realpath(dst):
        raise SharkUserError("Input and output paths must differ.")
    if os.path.exists(dst):
        if not args.force:
            raise FileExistsError(os.path.abspath(dst))
        if os.path.isdir(dst) and not os.path.islink(dst):
            shutil.rmtree(dst)
        else:
            os.remove(dst)

    flags = _peek_archive_flags(src)
    pw = getpass.getpass("Enter password (XChaCha20): ") if (flags & FLAG_ENCRYPTED) else None
    workers, eff_chunk_sz, sc, _ = resolve_office_hardware_plan(os.path.getsize(src), "extract", bool(args.single_core))
    tel = get_hardware_telemetry(workers, "extract", sc, False, False, chunk_size=eff_chunk_sz)
    print_header_block(SHARK_VERSION, "Extract & Verify Archive", src, dst, "extract", sc, workers, "XChaCha20 Decryption" if pw else "OFF (RFC Plain)", tel)

    est_orig, est_mbps = estimate_extract_profile(src, workers)
    live_core = mp.Value("i", 0, lock=False)
    ticker = LiveProgressTicker("EXTRACT ", est_orig, est_mb_per_sec=est_mbps, workers=workers, live_core_val=live_core, initial_file=os.path.basename(src))

    cancel_evt = threading.Event()

    t0 = time.perf_counter()
    tmp_files: list[str] = []

    def _mk_temp(prefix: str):
        fd, p = tempfile.mkstemp(prefix=prefix, suffix=".tmp")
        os.close(fd)
        tmp_files.append(p)
        return open(p, "w+b")

    ticker.start()
    try:
        raw_out = _mk_temp("shark_dec_")
        with open(os.path.realpath(src), "rb") as in_f:
            info = decompress_file_stream(
                in_f, raw_out, auth_key=auth_key, password=pw, progress_cb=ticker.update,
                cancel_event=cancel_evt, single_core=bool(args.single_core), active_gear_val=live_core,
            )
        raw_out.seek(0)
        peek4 = raw_out.read(4)
        raw_out.seek(0)
        active_stream = raw_out
        if peek4 in (b"PYR2", b"PYR3"):
            exp_out = _mk_temp("shark_exp_")
            holo_pyrrha_scout.expand_stream(raw_out, exp_out)
            exp_out.seek(0)
            active_stream = exp_out

        is_dir = (active_stream.read(4) == ENSH_MAGIC)
        active_stream.seek(0)
        if is_dir:
            fcnt = extract_directory_ensh(active_stream, dst, progress_cb=ticker.update, cancel_event=cancel_evt)
        else:
            fcnt = 1
            os.makedirs(os.path.dirname(os.path.abspath(dst)), exist_ok=True)
            with open(dst, "wb") as out_f:
                shutil.copyfileobj(active_stream, out_f, length=16 * 1024 * 1024)
        active_stream.close()
    finally:
        ticker.stop()
        for tp in tmp_files:
            try:
                os.remove(tp)
            except OSError:
                pass

    elapsed = max(0.001, time.perf_counter() - t0)
    orig_len = int(info["orig_len"])
    info["protocol"] = bool(args.protocol)
    print_summary_telemetry(orig_len, os.path.getsize(src), elapsed, info["modes"], info, debug=bool(args.extra_debug), base_dir=os.path.dirname(os.path.abspath(dst)))

    print_5point_verification(info["hdr_bytes"], info["encrypted"], info["has_hmac"], f"Multi-Core Extract ({info['workers']}/{tel['phys_cores']} Cores)", info["modes"], orig_len, is_dir, fcnt)

class _FullHelpArgumentParser(argparse.ArgumentParser):
    def error(self, message: str) -> None:
        self.print_help(sys.stderr)
        sys.stderr.write(f"\n{self.prog}: error: {message}\n")
        sys.exit(2)

def main() -> None:
    ini_cfg = load_global_config()
    parser = _FullHelpArgumentParser(
        prog="enshark",
        description=f"{SHARK_CLI_BANNER} ({SHARK_VERSION})",
        formatter_class=lambda prog: argparse.HelpFormatter(prog, max_help_position=32, width=110),
    )

    parser.add_argument("-c", "--compress", dest="c_in", metavar="PATH", help="Compress file or directory (<name>.esk)")
    parser.add_argument("-x", "--extract", dest="x_in", metavar="ARCHIVE", help="Extract & SHA-512 verify an .esk (or legacy .elp8) archive")
    parser.add_argument("-o", "--output", dest="out_path", metavar="OUT", default=None, help="Optional custom output path")
    parser.add_argument("-m", "--mode", choices=("fast", "balanced", "max", "competition"), default=ini_cfg["default_mode"],
                        help="fast=High-Speed, balanced=3D-Pyramid AI (default), max=Maximum Depth, competition=Single-Core Maximum")
    parser.add_argument("-e", "--encrypt", action="store_true", help="Encrypt archive with Argon2id + XChaCha20-Poly1305 (e.g. SharkVault#2026!)")
    parser.add_argument("-p", "--protocol", action="store_true", help="Print full multi-pipeline Winning Cores protocol in summary")
    parser.add_argument("-f", "--force", action="store_true", help="Overwrite destination file or directory if it already exists")
    parser.add_argument("--g8-scale", type=int, choices=(1, 2, 4, 16, 32, 64), default=None, help="Override rANS table scale")
    parser.add_argument("--chunk-size", type=int, metavar="MB", default=None, help="Optional chunk size override (in MiB)")
    parser.add_argument("--single-core", action="store_true", help="Force 1 CPU core")
    parser.add_argument("--priority", choices=("low", "below_normal", "normal", "above_normal", "high"),
                        default=None, help="Worker OS process priority (default: config.ini / normal)")
    parser.add_argument("--hardcore", action="store_true", help="Shortcut for --priority high (maximum CPU scheduling priority)")
    parser.add_argument("--key-file", metavar="FILE", help="Path to HMAC-SHA512 key file")
    parser.add_argument("-u", "--use-binary", dest="use_binary", action="store_true",
                        help="Explicitly authorize a user-trained shark_brain_<FP16>.bin")
    parser.add_argument("-bi", "--brain-info", dest="brain_info", action="store_true",
                        help="Inspect loaded AI brain PRV1 manifest & SHA-512")
    parser.add_argument("-s", "--shorts", nargs="?", const="__ALL__", default="", metavar="TERM",
                        help="Browse full 5-page abbreviation glossary (-s) or look up a term (-s GRAY3)")
    parser.add_argument("--self-test", action="store_true", help="Run built-in 6-stage RFC & Pyramid AI self-test suite")
    parser.add_argument("--debug", action="store_true", help="Print full traceback on error")
    parser.add_argument("-ed", "--extra-debug", dest="extra_debug", action="store_true",
                        help="Developer audit mode: write controlling & memory trace logs")
 
    args = parser.parse_args()
    if args.extra_debug:
        os.environ["SHARK_DEBUG"] = "1"
    if args.brain_info:
        b_obj = get_autonomous_pyramid_brain(allow_custom=True)
        if b_obj is None:
            raise SharkUserError(f"No brain file 'shark_brain_{ARCHITECTURE_FINGERPRINT_16}.bin' found.")
        print("=" * 78)
        print(f" enshark {SHARK_VERSION} — Sealed AI Brain Inspection (FP={ARCHITECTURE_FINGERPRINT_16})")
        print("=" * 78)
        print(b_obj.proof_manifest if b_obj.proof_manifest else f"Samples: {b_obj.sample_count} | Actions: {b_obj.num_actions}")
        print("=" * 78)
        sys.exit(0)

    if args.chunk_size is not None and args.chunk_size > 0:
        raw_csz = int(args.chunk_size)
        args.chunk_size = (raw_csz * 1024 * 1024) if raw_csz <= 2048 else max(1024 * 1024, min(128 * 1024 * 1024, raw_csz))
    eff_prio = "high" if args.hardcore else args.priority
    if eff_prio:
        os.environ["SHARK_WORKER_PRIORITY"] = eff_prio
    if args.shorts:
        sys.exit(0 if print_shorts_glossary(args.shorts) else 1)
    if args.self_test:
        sys.exit(0 if run_self_test() else 1)
    if not args.c_in and not args.x_in:
        parser.print_help()
        sys.exit(2)

    norm_mode = normalize_mode_name(args.mode)
    auth_key = _load_key_file(args.key_file) if args.key_file else None
    if args.c_in:
        _run_compress_cli(args, ini_cfg, norm_mode, auth_key)
    elif args.x_in:
        _run_extract_cli(args, auth_key)

if __name__ != "__main__":
    try:
        signal.signal(signal.SIGINT, signal.SIG_IGN)
    except Exception:
        pass

if __name__ == "__main__":
    mp.freeze_support()
    user_debug = "--debug" in sys.argv
    dev_debug = ("--extra-debug" in sys.argv) or ("-ed" in sys.argv)
    try:
        main()
        sys.stdout.flush()
        sys.stderr.flush()
        os._exit(0)
    except KeyboardInterrupt:
        for _child in mp.active_children():
            try:
                _child.terminate()
            except Exception:
                pass
        print("\n\n[enshark] Operation aborted by user (Ctrl+C).")
        sys.stdout.flush()
        sys.stderr.flush()
        os._exit(130)
    except FileExistsError as exists_err:
        print(f"\n[enshark] Notice: Target already exists -> {exists_err}\n        Use --force (-f) to overwrite the existing target.")
        sys.exit(1)
    except SharkUserError as user_err:
        print(f"\n[enshark] Notice: {user_err}", file=sys.stderr)
        sys.exit(2)
    except Exception as exc:
        if dev_debug:
            import traceback
            traceback.print_exc()
        print(f"\n[enshark] Error: {exc}", file=sys.stderr)
        if user_debug and not dev_debug:
            print(f"[enshark] Details: {type(exc).__name__} — check file paths, permissions, and available disk/RAM space.", file=sys.stderr)
        sys.exit(1)

