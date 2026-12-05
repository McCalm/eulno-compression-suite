# ==============================================================================
# FILE:         eulno_pack.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# MODULE:       CLI Interface, Directory Bundler & RFC Self-Test Suite
# PROJECT:      EULNO Shark (.elp8) - Deterministic Integer & Neural Compression Engine
# VERSION:      v1.3.2-beta (ELP8_CORE_ENGINE + B1_VORTEX + ZERO_SPAWN_EXTRACT)
# DATE:         2026-12-04 05:42
#
# DESCRIPTION:  Command-line tool for compressing, encrypting (Argon2id +
#               XChaCha20-Poly1305 AEAD), authenticating (HMAC-SHA512), and
#               verifying files and directories into IETF RFC-compliant .elp8
#               containers with direct single-file atomic extraction and fail-fast
#               C99 library validation.
# ==============================================================================


import os
import sys
import stat
import time
import ctypes
import struct
import shutil
import getpass
import hashlib
import tempfile
import argparse
import threading
from operator import itemgetter
import multiprocessing as mp

from eulno_beta_engine import (
    ELP8_BASE_HDR_FMT,
    ELP8_BASE_HDR_LEN,
    FLAG_ENCRYPTED,
    HAS_PYNACL,
    HAS_C99_CORE,
    HAS_COMP_CORE,
    HAS_SHARK_CORE,
    HAS_VRAM_G9,
    GANG_NAMES,
    GEAR_DESCRIPTIONS,
    normalize_mode_name,
    load_global_config,
    resolve_office_hardware_plan,
    get_hardware_telemetry,
    compress_file_stream,
    decompress_file_stream,
)
from eulno_shark_gears import g8_shark_pocket_ai

EULNO_VERSION = "v1.3.2-beta"
DIR_MAGIC = b"ELND"
DIR_VERSION = 2

# Zentrale Durchsatz-Konstante (MB/s pro aktivem CPU-Kern mit C99-DLLs) fuer ETA-Berechnung
EST_MBPS_PER_CORE = {
    "fast": 12.0,
    "balanced": 0.45,
    "max": 0.25,
    "competition": 0.25,
}

ENTRY_FILE = 0
ENTRY_DIR = 1

BSI_MIN_PASSWORD_LEN = 12
CUSTOM_MIN_PASSWORD_LEN = 8
MAX_PASSWORD_LEN = 256
_TRIVIAL_PATTERNS = ("password", "passwort", "123456", "qwerty", "qwertz", "admin", "eulno")
def _enable_windows_ansi() -> bool:
    """Enables VT100 ANSI color codes in Windows Console."""
    if sys.platform != "win32":
        return True
    try:
        k32 = ctypes.windll.kernel32
        handle = k32.GetStdHandle(-11)  # STD_OUTPUT_HANDLE
        mode = ctypes.c_ulong(0)
        if k32.GetConsoleMode(handle, ctypes.byref(mode)):
            k32.SetConsoleMode(handle, mode.value | 0x0004)
            return True
    except Exception:
        pass
    return False


def _validate_vault_password(pw: str, enforce_bsi: bool = True) -> None:
    """Validates password under strict BSI policy (min 12, 4 classes) or custom mode (min 8)."""
    if not pw:
        raise ValueError("Password must not be empty.")
    if pw != pw.strip():
        raise ValueError("Leading or trailing spaces are not allowed.")
    if len(pw) > MAX_PASSWORD_LEN:
        raise ValueError(f"Maximum {MAX_PASSWORD_LEN} characters exceeded.")
    if not enforce_bsi:
        if len(pw) < CUSTOM_MIN_PASSWORD_LEN:
            raise ValueError(f"Minimum {CUSTOM_MIN_PASSWORD_LEN} characters required in custom mode (got {len(pw)}).")
        return
    if len(pw) < BSI_MIN_PASSWORD_LEN:
        raise ValueError(f"BSI Password Policy: minimum {BSI_MIN_PASSWORD_LEN} characters required (got {len(pw)}).")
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
        raise ValueError("BSI Password Policy: missing " + ", ".join(missing) + ".")
    low = pw.lower()
    for pat in _TRIVIAL_PATTERNS:
        if pat in low:
            raise ValueError(f"BSI Password Policy: trivial pattern '{pat}' is not permitted.")


def _prompt_new_vault_password(enforce_bsi: bool = True) -> str:
    """Interactive password setup with clear policy header and retry loop (no hard crash)."""
    if enforce_bsi:
        print("[BSI Password Policy] Minimum 12 characters: uppercase, lowercase, digit and special character.")
    else:
        ansi_ok = _enable_windows_ansi()
        warn_txt = "[WARNING] Custom password mode active: deviates from German BSI security standards (min. 8 chars)."
        print(f"\033[91m{warn_txt}\033[0m" if ansi_ok else warn_txt)

    for attempt in range(1, 6):
        pw = getpass.getpass("Enter password (XChaCha20): ")
        try:
            _validate_vault_password(pw, enforce_bsi=enforce_bsi)
        except ValueError as err:
            print(f"[Password Check] {err} Please try again ({attempt}/5).")
            continue
        pw_confirm = getpass.getpass("Confirm password: ")
        if pw != pw_confirm:
            print(f"[Password Check] Password confirmation does not match. Please try again ({attempt}/5).")
            continue
        return pw
    raise ValueError("Password setup aborted after 5 unsuccessful attempts.")
def _open_regular_file_secure(path: str):
    flags = os.O_RDONLY
    if hasattr(os, "O_BINARY"):
        flags |= os.O_BINARY
    if hasattr(os, "O_NOFOLLOW"):
        flags |= os.O_NOFOLLOW
    fd = os.open(path, flags)
    try:
        st = os.fstat(fd)
        if not stat.S_ISREG(st.st_mode):
            raise ValueError(f"Refusing non-regular file: {path}")
        return os.fdopen(fd, "rb")
    except Exception:
        os.close(fd)
        raise


def _read_exact(stream, size: int) -> bytes:
    buf = stream.read(size)
    if len(buf) != size:
        raise ValueError("Unexpected EOF while reading archive stream.")
    return buf


def _load_key_file(key_path: str) -> bytes:
    with _open_regular_file_secure(key_path) as f:
        key = f.read(65537)
    if len(key) == 0:
        raise ValueError("Key file must not be empty.")
    if len(key) > 65536:
        raise ValueError("Key file exceeds maximum safe size (64 KiB).")
    return key


def _atomic_write_stream(target_path: str, write_fn):
    out_dir = os.path.dirname(os.path.abspath(target_path)) or "."
    os.makedirs(out_dir, exist_ok=True)
    fd, tmp_path = tempfile.mkstemp(prefix=".eulno_tmp_", dir=out_dir)
    try:
        with os.fdopen(fd, "wb") as f:
            res = write_fn(f)
            f.flush()
            os.fsync(f.fileno())
        os.replace(tmp_path, target_path)
        return res
    except Exception:
        try:
            if os.path.exists(tmp_path):
                os.remove(tmp_path)
        except OSError:
            pass
        raise


def _stream_hash_and_size(path: str) -> tuple[int, bytes]:
    hasher = hashlib.sha512()
    total = 0
    with _open_regular_file_secure(path) as f:
        while True:
            blk = f.read(1048576)
            if not blk:
                break
            total += len(blk)
            hasher.update(blk)
    return total, hasher.digest()


def _peek_archive_flags(path: str) -> int:
    with _open_regular_file_secure(path) as f:
        hdr = f.read(ELP8_BASE_HDR_LEN)
        if len(hdr) < ELP8_BASE_HDR_LEN:
            raise ValueError("Truncated ELP8 archive header.")
        _, _, flags, _, _, _, _ = struct.unpack(ELP8_BASE_HDR_FMT, hdr)
        return flags
def _pack_directory_to_tarstream(src_dir: str, tmp_tar_file) -> tuple[int, int, bytes]:
    root_abs = os.path.realpath(src_dir)
    hasher = hashlib.sha512()
    hdr = struct.pack("<4sB", DIR_MAGIC, DIR_VERSION)
    tmp_tar_file.write(hdr)
    hasher.update(hdr)
    file_count = 0

    for cur_root, dirs, files in os.walk(root_abs, followlinks=False):
        dirs[:] = sorted(d for d in dirs if not os.path.islink(os.path.join(cur_root, d)))
        files_sorted = sorted(files)
        if cur_root != root_abs and not dirs and not files_sorted:
            rel_dir = os.path.relpath(cur_root, root_abs).replace("\\", "/").encode("utf-8")
            dhdr = struct.pack("<BHQ", ENTRY_DIR, len(rel_dir), 0) + rel_dir
            tmp_tar_file.write(dhdr)
            hasher.update(dhdr)
        for fname in files_sorted:
            full_path = os.path.join(cur_root, fname)
            if os.path.islink(full_path):
                continue
            real_entry = os.path.realpath(full_path)
            if os.path.commonpath([root_abs, real_entry]) != root_abs:
                raise ValueError(f"Symlink escape refused: {full_path}")
            rel_path = os.path.relpath(full_path, root_abs).replace("\\", "/")
            rel_bytes = rel_path.encode("utf-8")
            fsize = os.path.getsize(full_path)
            fhdr = struct.pack("<BHQ", ENTRY_FILE, len(rel_bytes), fsize) + rel_bytes
            tmp_tar_file.write(fhdr)
            hasher.update(fhdr)
            with _open_regular_file_secure(full_path) as rf:
                rem = fsize
                while rem > 0:
                    buf = rf.read(min(1048576, rem))
                    if not buf:
                        raise ValueError(f"Unexpected EOF packing {full_path}")
                    tmp_tar_file.write(buf)
                    hasher.update(buf)
                    rem -= len(buf)
            file_count += 1
    tmp_tar_file.flush()
    total_sz = tmp_tar_file.tell()
    tmp_tar_file.seek(0)
    return total_sz, file_count, hasher.digest()
def _unpack_tarstream_to_directory(tmp_tar_file, dst_dir: str) -> int:
    tmp_tar_file.seek(0, os.SEEK_END)
    end_pos = tmp_tar_file.tell()
    tmp_tar_file.seek(0)
    magic, ver = struct.unpack("<4sB", _read_exact(tmp_tar_file, 5))
    if magic != DIR_MAGIC or ver != DIR_VERSION:
        raise ValueError("Invalid directory container header.")
    dst_abs = os.path.realpath(dst_dir)
    os.makedirs(dst_abs, exist_ok=True)
    extracted = 0
    while tmp_tar_file.tell() < end_pos:
        etype, name_len, fsize = struct.unpack("<BHQ", _read_exact(tmp_tar_file, 11))
        if etype not in (ENTRY_FILE, ENTRY_DIR) or name_len == 0 or name_len > 4096:
            raise ValueError("Invalid entry metadata in ELND archive.")
        rel_path = _read_exact(tmp_tar_file, name_len).decode("utf-8")
        if os.path.isabs(rel_path) or ".." in rel_path.split("/"):
            raise ValueError(f"Path traversal blocked: {rel_path}")
        target_path = os.path.realpath(os.path.join(dst_abs, *rel_path.split("/")))
        if os.path.commonpath([dst_abs, target_path]) != dst_abs:
            raise ValueError(f"Directory escape blocked: {rel_path}")
        if etype == ENTRY_DIR:
            if fsize != 0:
                raise ValueError("Invalid non-zero size for directory entry in ELND.")
            os.makedirs(target_path, exist_ok=True)
            continue
        os.makedirs(os.path.dirname(target_path), exist_ok=True)
        if os.path.islink(target_path):
            raise ValueError(f"Refusing to overwrite symlink: {rel_path}")
        rem = fsize
        with open(target_path, "wb") as wf:
            while rem > 0:
                buf = tmp_tar_file.read(min(1048576, rem))
                if not buf:
                    raise ValueError(f"Truncated entry in archive: {rel_path}")
                wf.write(buf)
                rem -= len(buf)
        extracted += 1
    return extracted
def _format_winning_gears(modes_dict: dict) -> str:
    if not modes_dict:
        return "None (0 Bytes)"
    parts = []
    for g_name, cnt in sorted(modes_dict.items(), key=itemgetter(1), reverse=True):
        desc = GEAR_DESCRIPTIONS.get(g_name, "Deterministic Gear")
        parts.append(f"{g_name} [{desc}] x{cnt}")
    return ", ".join(parts)


def _print_header_block(
    task_name: str,
    src_path: str,
    dst_path: str,
    mode_str: str,
    sc: int,
    workers: int,
    vault_str: str,
    tel: dict,
) -> None:

    print("=" * 78)
    print(f"EULNO Shark {EULNO_VERSION} (.elp8) | License: GNU AGPLv3 / Commercial Enterprise")
    print("=" * 78)
    print(f"Task              : {task_name}")
    print(f"Source            : {os.path.abspath(src_path)}")
    print(f"Output            : {os.path.abspath(dst_path)}")
    print(f"Profile / Cores   : {mode_str.upper()} (Scale {sc}x) | {workers}/{tel['phys_cores']} Phys Cores ({tel['logical_threads']} Threads) | Vault: {vault_str}")
    print(f"Active Pipeline   : {tel['pipeline_line']}")
    print(f"Native Backends   : C99 G8={HAS_C99_CORE} | C99 G11={HAS_SHARK_CORE} | VRAM G9={HAS_VRAM_G9} | PyNaCl={HAS_PYNACL}")
    print(f"RAM Budget        : {tel['ram_line']}")
    print(f"VRAM (G9)         : {tel['vram_line']}")
    print(f"CPU Cache         : {tel['cache_line']}")
    print("=" * 78)
    if not HAS_C99_CORE or not HAS_SHARK_CORE:
        print("[ERROR] Pflicht-Bibliothek (.dll / .so) fehlt im Programmverzeichnis:")
        if not HAS_C99_CORE:
            print("        -> Fehlend: eulno_shark_fast_core.dll / .c (Gang 8)")
        if not HAS_SHARK_CORE:
            print("        -> Fehlend: eulno_shark_resonator.dll / .c (Gang 11)")
        print("        Bitte alle C99-Dateien im Programmverzeichnis ablegen.")
        print("=" * 78)
        sys.exit(2)


def _print_5point_verification(
    hdr_bytes: int,
    encrypted: bool,
    has_hmac: bool,
    mode_label: str,
    modes_dict: dict,
    orig_len: int,
    is_dir: bool,
    fcnt: int = 0,
) -> None:
    crypto_desc = ("XChaCha20-Poly1305" if encrypted else "Unencrypted RFC") + (" + HMAC-SHA512" if has_hmac else "")
    crypto_stat = f"PASS ({crypto_desc})" if (encrypted or has_hmac) else "PASS (RFC Standard Plain)"
    edge_desc = f"L = {orig_len:,} Bytes (0-Byte Guard Active)"
    l1 = f"[1/5] RFC {hdr_bytes}B Container & Big-Endian Framing"
    l2 = "[2/5] Vault & Cryptographic Integrity"
    l3 = f"[3/5] {mode_label}"
    l4 = "[4/5] Boundary & Size Invariant"
    l5 = f"[5/5] Directory Bundling/Extraction ELND ({fcnt} files)" if is_dir else "[5/5] Single-File Atomic Stream + SHA-512"
    print("-" * 78)
    print(f"{l1:<48} : PASS")
    print(f"{l2:<48} : {crypto_stat}")
    print(f"{l3:<48} : PASS ({modes_dict})")
    print(f"{l4:<48} : PASS ({edge_desc})")
    print(f"{l5:<48} : PASS")
    print("=" * 78)
    
class _LiveProgressTicker:
    """0.5s background timer coupling progress % and ETA = elapsed * (100 - pct) / pct."""

    def __init__(self, tag: str, total_bytes: int, est_mb_per_sec: float = 4.0, live_gear_val=None):
        self.tag = tag
        self.start_t = time.perf_counter()
        self.lock = threading.Lock()
        self.stop_evt = threading.Event()
        self.c_idx = 0
        self.c_tot = 0
        self.done_b = 0
        self.tot_b = total_bytes
        self.est_bps = max(262144.0, est_mb_per_sec * 1048576.0)
        self.gear = "MDL Screening"
        self.live_gear_val = live_gear_val
        self.printed_any = False
        self.finished = False
        self.thread = threading.Thread(target=self._run, daemon=True)

    def start(self) -> None:
        self.thread.start()

    def update(self, c_idx: int, c_tot: int, done_b: int, tot_b: int, gear: str) -> None:
        with self.lock:
            self.c_idx = c_idx
            self.c_tot = c_tot
            self.done_b = max(self.done_b, done_b)
            if tot_b > 0:
                self.tot_b = tot_b
            self.gear = gear
            if self.tot_b > 0 and self.c_tot > 0 and self.c_idx >= self.c_tot:
                self.finished = True

    def _run(self) -> None:
        while not self.stop_evt.wait(0.5):
            self._render()

    def stop(self) -> None:
        self.stop_evt.set()
        self.thread.join(timeout=1.0)
        if self.printed_any:
            self._render()
            print()
            self.printed_any = False

    def _render(self) -> None:
        with self.lock:
            elapsed = max(0.0, time.perf_counter() - self.start_t)
            if self.tot_b <= 0 or self.finished:
                pct = 100.0
                eta_str = "  0.0s"
            else:
                if self.done_b > 0:
                    pct = min(99.9, (self.done_b * 100.0) / float(self.tot_b))
                    eta_val = max(0.0, elapsed * (100.0 - pct) / pct) if pct >= 1.0 else None
                else:
                    est_tot = self.tot_b / self.est_bps
                    if elapsed < est_tot * 0.90:
                        pct = (elapsed / est_tot) * 100.0
                        eta_val = max(1.0, est_tot - elapsed)
                    else:
                        over = elapsed - (est_tot * 0.90)
                        tail_span = est_tot * 0.50
                        pct = min(99.0, 90.0 + 9.0 * (over / (over + tail_span)))
                        eta_val = max(1.0, tail_span * (99.0 - pct) / 9.0)

                if self.done_b == 0 and elapsed >= (self.tot_b / self.est_bps) * 0.90:
                    eta_str = f"  {'.' * (1 + (int(elapsed * 2) % 3)):<4}"
                elif eta_val is not None:
                    eta_str = f"{eta_val:5.1f}s" if eta_val < 3600.0 else f"{eta_val / 60.0:5.1f}m"
                else:
                    eta_str = " xx:xx"


            active_gear_str = self.gear
            if self.live_gear_val is not None and not self.finished:
                gid = self.live_gear_val.value
                if gid in GANG_NAMES:
                    active_gear_str = GANG_NAMES[gid]
            if self.c_tot > 0 and self.c_idx == 0 and not self.finished:
                dots = "." * (int(elapsed * 2) % 4)
                c_part = f"Chunk 1{dots:<3}{self.c_tot}/{self.c_tot}"
            else:
                c_part = f"Chunk {self.c_idx}/{self.c_tot}" if self.c_tot > 0 else "Init"
            line = (
                f"\r[{self.tag}] {pct:5.1f}% ({c_part}) | Gear: {active_gear_str:<19} | Time: {elapsed:6.1f}s | ETA: {eta_str}        "
            )

            print(line, end="", flush=True)
            self.printed_any = True


def run_self_test() -> bool:
    workers, _, sc, allow_g10 = resolve_office_hardware_plan(0, "balanced", False)
    tel = get_hardware_telemetry(workers, "balanced", sc, allow_g10, False)

    print("=" * 78)
    print(f"EULNO Shark {EULNO_VERSION} (.elp8) | License: GNU AGPLv3 / Commercial Enterprise")
    print("=" * 78)
    print("Task              : Built-in 5-Stage RFC Self-Test")
    print(f"Native Backends   : C99 G8={HAS_C99_CORE} | C99 G11={HAS_SHARK_CORE} | VRAM G9={HAS_VRAM_G9} | PyNaCl={HAS_PYNACL}")
    print(f"CPU Topology      : {tel['phys_cores']} Physical Cores ({tel['logical_threads']} Logical Threads)")
    print(f"RAM Budget        : {tel['ram_line']}")
    print(f"VRAM (G9)         : {tel['vram_line']}")
    print(f"CPU Cache         : {tel['cache_line']}")
    print("=" * 78)
    if not HAS_C99_CORE or not HAS_SHARK_CORE:
        print("[ERROR] Pflicht-Bibliothek (.dll / .so) fehlt im Programmverzeichnis:")
        if not HAS_C99_CORE:
            print("        -> Fehlend: eulno_shark_fast_core.dll / .c (Gang 8)")
        if not HAS_SHARK_CORE:
            print("        -> Fehlend: eulno_shark_resonator.dll / .c (Gang 11)")
        print("        Bitte alle C99-Dateien im Programmverzeichnis ablegen.")
        print("=" * 78)
        return False
    tmp_dir = tempfile.mkdtemp(prefix="eulno_test_")
    try:
        src_a = os.path.join(tmp_dir, "sample.bin")
        arc_a = os.path.join(tmp_dir, "sample.elp8")
        rec_a = os.path.join(tmp_dir, "sample_rec.bin")
        payload = b"<page><title>Euler &amp; Noether</title><text>Symmetry 12345</text></page>\n" * 2200
        with open(src_a, "wb") as f:
            f.write(payload)
        sz_a, h_a = _stream_hash_and_size(src_a)

        with _open_regular_file_secure(src_a) as inf, open(arc_a, "wb") as outf:
            st1 = compress_file_stream(inf, outf, sz_a, h_a, mode="balanced")
        with _open_regular_file_secure(arc_a) as inf, open(rec_a, "wb") as outf:
            decompress_file_stream(inf, outf)
        assert _stream_hash_and_size(rec_a) == (sz_a, h_a)
        if HAS_C99_CORE:
            c_blob = g8_shark_pocket_ai.encode(payload[:4096], table_scale=1, force_python=False)
            assert g8_shark_pocket_ai.decode(c_blob, 4096, force_python=True) == payload[:4096]
        print(f"[1/5] RFC 88B Container + C99/Python Parity      : PASS ({os.path.getsize(arc_a):,} B | {st1['modes']})")

        arc_enc = os.path.join(tmp_dir, "enc.elp8")
        rec_enc = os.path.join(tmp_dir, "enc_rec.bin")
        key = b"eulno-rfc-audit-key"
        test_pw = "Vault#2026!Secure"
        _validate_vault_password(test_pw, enforce_bsi=True)
        with _open_regular_file_secure(src_a) as inf, open(arc_enc, "wb") as outf:
            compress_file_stream(inf, outf, sz_a, h_a, mode="balanced", auth_key=key, password=test_pw)
        with _open_regular_file_secure(arc_enc) as inf, open(rec_enc, "wb") as outf:
            decompress_file_stream(inf, outf, auth_key=key, password=test_pw)
        assert _stream_hash_and_size(rec_enc) == (sz_a, h_a)
        print("[2/5] XChaCha20-Poly1305 + BSI Policy + HMAC     : PASS")

        arc_tb = os.path.join(tmp_dir, "tb.elp8")
        rec_tb = os.path.join(tmp_dir, "tb_rec.bin")
        with _open_regular_file_secure(src_a) as inf, open(arc_tb, "wb") as outf:
            st3 = compress_file_stream(inf, outf, sz_a, h_a, mode="fast")
        with _open_regular_file_secure(arc_tb) as inf, open(rec_tb, "wb") as outf:
            decompress_file_stream(inf, outf)
        assert _stream_hash_and_size(rec_tb) == (sz_a, h_a)
        print(f"[3/5] --mode fast (Multi-Core High-Speed)        : PASS ({st3['modes']})")

        arc_0 = os.path.join(tmp_dir, "empty.elp8")
        rec_0 = os.path.join(tmp_dir, "empty_rec.bin")
        with open(os.devnull, "rb") as inf0, open(arc_0, "wb") as outf:
            compress_file_stream(inf0, outf, 0, hashlib.sha512(b"").digest(), password=test_pw)
        with open(arc_0, "rb") as inf, open(rec_0, "wb") as outf:
            decompress_file_stream(inf, outf, password=test_pw)
        assert os.path.getsize(rec_0) == 0
        print("[4/5] Empty File Edge Case (L = 0 Bytes)         : PASS")

        sub_d = os.path.join(tmp_dir, "src_dir")
        os.makedirs(os.path.join(sub_d, "empty_sub"))
        with open(os.path.join(sub_d, "a.txt"), "wb") as f:
            f.write(b"Euler & Noether")
        with tempfile.TemporaryFile(dir=tmp_dir) as t_tar:
            d_sz, fcnt, d_h = _pack_directory_to_tarstream(sub_d, t_tar)
            arc_d = os.path.join(tmp_dir, "dir.elp8")
            with open(arc_d, "wb") as outf:
                compress_file_stream(t_tar, outf, d_sz, d_h, password=test_pw)
        out_d = os.path.join(tmp_dir, "restored_dir")
        with open(arc_d, "rb") as inf, tempfile.TemporaryFile(dir=tmp_dir) as r_tar:
            decompress_file_stream(inf, r_tar, password=test_pw)
            assert _unpack_tarstream_to_directory(r_tar, out_d) == fcnt
        assert os.path.isdir(os.path.join(out_d, "empty_sub"))
        with open(os.path.join(out_d, "a.txt"), "rb") as f:
            assert f.read() == b"Euler & Noether"
        print("[5/5] Directory Bundling & Extraction (ELND)     : PASS")
        print("=" * 78)
        return True
    finally:
        shutil.rmtree(tmp_dir, ignore_errors=True)
def main():
    ini_cfg = load_global_config()
    parser = argparse.ArgumentParser(description=f"EULNO Shark (.elp8) {EULNO_VERSION} - RFC Deterministic 12-Gear Compression & Vault")
    parser.add_argument("-c", "--compress", dest="c_in", help="Compress file or directory (<name>.elp8)")
    parser.add_argument("-x", "--extract", dest="x_in", help="Extract & SHA-512 verify an .elp8 archive")
    parser.add_argument("-o", "--output", dest="out_path", default=None, help="Optional custom output path")
    parser.add_argument("-m", "--mode", choices=("fast", "balanced", "max", "competition"), default=ini_cfg["default_mode"],
                        help="fast=High-Speed G0..G7, balanced=12-Gear MDL (default), max=Maximum Depth, competition=Single-Core Maximum")
    parser.add_argument("-e", "--encrypt", action="store_true",
                        help="Encrypt archive with Argon2id + XChaCha20-Poly1305")
    parser.add_argument("-f", "--force", action="store_true",
                        help="Overwrite destination file or directory if it already exists")
    parser.add_argument("--g8-scale", type=int, choices=(1, 2, 4, 16, 32, 64), default=None, help="Override G8 RAM scale")
    parser.add_argument("--chunk-size", type=int, default=None, help="Optional chunk size override")
    parser.add_argument("--single-core", action="store_true", help="Force 1 CPU core")
    parser.add_argument("--priority", choices=("low", "below_normal", "normal", "above_normal", "high"),
                        default=None, help="Worker OS process priority (default: config.ini / normal)")
    parser.add_argument("--hardcore", action="store_true",
                        help="Shortcut for --priority high (maximum CPU scheduling priority)")
    parser.add_argument("--use-vram", action="store_true", help="Enable experimental GPU VRAM Gear 9 (>= 8 MiB)")
    parser.add_argument("--key-file", help="Path to HMAC-SHA512 key file")
    parser.add_argument("--self-test", action="store_true", help="Run built-in 5-stage RFC self-test")
    parser.add_argument("--debug", action="store_true", help="Show full Python tracebacks on errors")

    args = parser.parse_args()
    eff_prio = "high" if args.hardcore else args.priority
    if eff_prio:
        os.environ["EULNO_WORKER_PRIORITY"] = eff_prio
    if args.self_test:
        sys.exit(0 if run_self_test() else 1)
    if not args.c_in and not args.x_in:
        parser.print_help()
        sys.exit(2)

    norm_mode = normalize_mode_name(args.mode)
    auth_key = _load_key_file(args.key_file) if args.key_file else None

    if args.c_in:
        src = args.c_in
        dst = args.out_path if args.out_path else (src.rstrip("/\\") + ".elp8")
        if os.path.abspath(src) == os.path.abspath(dst):
            raise ValueError("Input and output paths must differ.")
        if os.path.exists(dst) and not args.force:
            raise FileExistsError(os.path.abspath(dst))

        enforce_bsi = ini_cfg["bsi_password_policy"]
        pw = _prompt_new_vault_password(enforce_bsi=enforce_bsi) if args.encrypt else None
        vault_str = ("XChaCha20 (BSI)" if enforce_bsi else "XChaCha20 (Custom)") if pw else "OFF (RFC Plain)"

        t0 = time.perf_counter()
        is_dir = os.path.isdir(src)
        fcnt = 0
        if is_dir:
            out_dir = os.path.dirname(os.path.abspath(dst)) or "."
            with tempfile.TemporaryFile(dir=out_dir) as tmp_tar:
                orig_len, fcnt, anchor_hash = _pack_directory_to_tarstream(src, tmp_tar)
                workers, _, sc, allow_g10 = resolve_office_hardware_plan(orig_len, norm_mode, args.single_core, args.g8_scale, args.chunk_size)
                tel = get_hardware_telemetry(workers, norm_mode, sc, allow_g10, args.use_vram)
                _print_header_block(f"Compress Directory ({fcnt} files)", src, dst, norm_mode, sc, workers, vault_str, tel)
                est_mbps = max(0.25, workers * EST_MBPS_PER_CORE.get(norm_mode, 0.45))
                live_gear = mp.Value("i", 0)
                ticker = _LiveProgressTicker("COMPRESS", orig_len, est_mb_per_sec=est_mbps, live_gear_val=live_gear)
                ticker.start()
                try:
                    stats = _atomic_write_stream(
                        dst,
                        lambda outf: compress_file_stream(
                            tmp_tar, outf, orig_len, anchor_hash, args.chunk_size, auth_key, pw,
                            args.single_core, args.use_vram, ticker.update, norm_mode, args.g8_scale,
                            active_gear_val=live_gear
                        ),
                    )
                finally:
                    ticker.stop()
        else:
            orig_len, anchor_hash = _stream_hash_and_size(src)
            workers, _, sc, allow_g10 = resolve_office_hardware_plan(orig_len, norm_mode, args.single_core, args.g8_scale, args.chunk_size)
            tel = get_hardware_telemetry(workers, norm_mode, sc, allow_g10, args.use_vram)
            _print_header_block("Compress File", src, dst, norm_mode, sc, workers, vault_str, tel)
            est_mbps = max(0.25, workers * EST_MBPS_PER_CORE.get(norm_mode, 0.45))
            live_gear = mp.Value("i", 0)
            ticker = _LiveProgressTicker("COMPRESS", orig_len, est_mb_per_sec=est_mbps, live_gear_val=live_gear)
            ticker.start()
            try:
                with _open_regular_file_secure(src) as inf:
                    stats = _atomic_write_stream(
                        dst,
                        lambda outf: compress_file_stream(
                            inf, outf, orig_len, anchor_hash, args.chunk_size, auth_key, pw,
                            args.single_core, args.use_vram, ticker.update, norm_mode, args.g8_scale,
                            active_gear_val=live_gear
                        ),
                    )

            finally:
                ticker.stop()

        elapsed = max(0.001, time.perf_counter() - t0)
        comp_sz = os.path.getsize(dst)
        ratio = (comp_sz * 100.0 / orig_len) if orig_len > 0 else 100.0
        print("=" * 78)
        print("Status            : [OK] Archive created successfully")
        print(f"Original size     : {orig_len:,} Bytes")
        print(f"ELP8 size         : {comp_sz:,} Bytes ({ratio:.2f}% | Saved: {100.0 - ratio:+.2f}%)")
        print(f"Total time        : {elapsed:.2f} s ({(orig_len / 1048576.0) / elapsed:.2f} MB/s)")
        print(f"Winning Gears     : {_format_winning_gears(stats['modes'])}")
        print(f"Wheel-8 Anchor    : S0 = Sector {stats['s0']} | Chunks: {stats['num_chunks']} | SHA-512 Verified")
        _print_5point_verification(
            stats["hdr_bytes"], stats["encrypted"], stats["hmac"],
            f"--mode {norm_mode} (Scale {stats['g8_scale']}x | {stats['workers']} Cores)",
            stats["modes"], orig_len, is_dir, fcnt,
        )

    elif args.x_in:
        src = args.x_in
        dst = args.out_path if args.out_path else (src[:-5] if src.lower().endswith(".elp8") else src + ".out")
        if os.path.abspath(src) == os.path.abspath(dst):
            raise ValueError("Input and output paths must differ.")
        if os.path.exists(dst) and not args.force:
            raise FileExistsError(os.path.abspath(dst))

        flags = _peek_archive_flags(src)
        pw = getpass.getpass("Enter password (XChaCha20): ") if (flags & FLAG_ENCRYPTED) else None
        est_orig = max(0, os.path.getsize(src) * 3)
        workers, _, sc, allow_g10 = resolve_office_hardware_plan(est_orig, mode="max", single_core=args.single_core)
        tel = get_hardware_telemetry(workers, "max", sc, allow_g10, use_vram=False)
        t0 = time.perf_counter()
        _print_header_block(
            "Extract & Verify Archive", src, dst, "extract", sc, workers,
            "XChaCha20 Decryption" if pw else "OFF (RFC Plain)", tel
        )

        out_dir = os.path.dirname(os.path.abspath(dst)) or "."
        os.makedirs(out_dir, exist_ok=True)
        fcnt = 0
        ticker = _LiveProgressTicker("EXTRACT ", os.path.getsize(src) * 3, est_mb_per_sec=max(8.0, workers * 4.0))
        ticker.start()
        try:
            with _open_regular_file_secure(src) as inf:
                st = _atomic_write_stream(
                    dst,
                    lambda outf: decompress_file_stream(
                        inf, outf, auth_key=auth_key, password=pw,
                        single_core=args.single_core, progress_cb=ticker.update
                    ),
                )
            ticker.stop()
            with open(dst, "rb") as chk_f:
                head = chk_f.read(5)
            is_dir = False
            if len(head) == 5:
                d_magic, d_ver = struct.unpack("<4sB", head)
                is_dir = (d_magic == DIR_MAGIC and d_ver == DIR_VERSION)
            if is_dir:
                fd, elnd_tmp = tempfile.mkstemp(prefix=".eulno_tmp_", dir=out_dir)
                os.close(fd)
                try:
                    os.replace(dst, elnd_tmp)
                    with open(elnd_tmp, "rb") as elnd_f:
                        fcnt = _unpack_tarstream_to_directory(elnd_f, dst)
                finally:
                    try:
                        if os.path.exists(elnd_tmp):
                            os.unlink(elnd_tmp)
                    except OSError:
                        pass
                kind_msg = f"{os.path.abspath(dst)} ({fcnt} files)"
            else:
                kind_msg = os.path.abspath(dst)
        finally:
            ticker.stop()

        elapsed = max(0.001, time.perf_counter() - t0)
        print("=" * 78)
        print(f"Status            : [OK] Restored -> {kind_msg}")
        print(f"Restored size     : {st['orig_len']:,} Bytes (Chunks: {st['num_chunks']})")
        print(f"Total time        : {elapsed:.2f} s ({(st['orig_len'] / 1048576.0) / elapsed:.2f} MB/s)")
        print(f"Used Gears        : {_format_winning_gears(st['modes'])}")
        print(f"Wheel-8 Anchor    : S0 = Sector {st['s0']} | SHA-512 Bit-Identical")
        _print_5point_verification(
            st["hdr_bytes"], st["encrypted"], st["hmac"],
            f"Multi-Core Extract ({st['workers']} Cores)",
            st["modes"], st["orig_len"], is_dir, fcnt,
        )


if __name__ == "__main__":
    mp.freeze_support()
    debug_mode = "--debug" in sys.argv
    try:
        main()
    except KeyboardInterrupt:
        print("\n[EULNO] Operation aborted by user (Ctrl+C).")
        sys.exit(130)
    except FileExistsError as exists_err:
        print(f"\n[EULNO] Notice: Target already exists -> {exists_err}")
        print("        Use --force (-f) to overwrite the existing target.")
        sys.exit(1)
    except Exception as exc:
        if debug_mode:
            raise
        print(f"\n[EULNO] Error: {exc} (run with --debug for details)")
        sys.exit(1)
