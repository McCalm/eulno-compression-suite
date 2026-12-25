# ==============================================================================
# FILE:         commands/shark_engine.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     EULNO
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       v2.1.0 ELP8 Core Engine (RFC-88/152B Container & Autonomous Pyramid AI)
# VERSION:      v2.1.0-beta
# DATE:         2026-12-25 21:20
#
# DESCRIPTION:  Implements the RFC draft-heilos-enshark-elp8-00 Big-Endian container
#               (88B / 152B header), Argon2id + XChaCha20-Poly1305 AEAD vault
#               (with SHARK_TAG_FINAL truncation defense & header AAD binding),
#               autonomous 3D-Tetrahedron Pyramid AI routing (CORE_00 .. CORE_05)
#               with Z^4 baton propagation, and SHA-512 verification.
# ==============================================================================


from __future__ import annotations

import ctypes
import hashlib
import hmac
import os
import shutil
import struct
import sys
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor, as_completed

from shark_ai_brain import (
    compress_chunk_autonomous_v2,
    decompress_chunk_autonomous_v2,
    estimate_chunk_ki_work_weights,
    get_autonomous_pyramid_brain,
)
from shark_config import (
    MEMORY_POLICY,
    SYMMETRIC_CORE_CLASS_NAMES,
    SharkUserError,
    get_mode_profile,
    load_global_config,
    normalize_mode_name,
)
from shark_controlling import ControllingAuditor
from shark_memory import SharedMemoryPool, query_system_memory

if sys.platform == "win32" and hasattr(os, "add_dll_directory"):
    _dll_dir = os.path.realpath(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "dll"))
    if os.path.isdir(_dll_dir):
        os.add_dll_directory(_dll_dir)

def get_host_ram_bytes() -> tuple[int, int]:
    mem = query_system_memory()
    return mem["avail_phys"], mem["total_phys"]

class _SharkVaultStreamState(ctypes.Structure):
    _fields_ = [("key", ctypes.c_uint8 * 32), ("nonce", ctypes.c_uint8 * 12), ("_pad", ctypes.c_uint8 * 8)]

def _load_shark_vault_dll():
    base_dir = os.path.dirname(os.path.abspath(__file__))
    root_dir = os.path.dirname(base_dir)
    lib_name = "shark_vault.dll" if sys.platform == "win32" else "libshark_vault.so"
    for cand_dir in (os.path.join(root_dir, "dll"), os.path.join(base_dir, "dll"), base_dir):
        cand = os.path.realpath(os.path.join(cand_dir, lib_name))
        if os.path.isfile(cand):
            try:
                if os.name == "nt" and hasattr(os, "add_dll_directory"):
                    os.add_dll_directory(os.path.dirname(cand))
                lib = ctypes.CDLL(cand, winmode=0) if sys.platform == "win32" else ctypes.CDLL(cand)
                lib.shark_vault_ct_memcmp.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t]
                lib.shark_vault_ct_memcmp.restype = ctypes.c_bool
                lib.shark_vault_hmac_sha512.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p]
                lib.shark_vault_hmac_sha512.restype = None
                lib.shark_vault_argon2id_derive.argtypes = [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_void_p]
                lib.shark_vault_argon2id_derive.restype = ctypes.c_int32
                lib.shark_vault_stream_init_push.argtypes = [ctypes.POINTER(_SharkVaultStreamState), ctypes.c_void_p, ctypes.c_void_p]
                lib.shark_vault_stream_init_push.restype = ctypes.c_int32
                lib.shark_vault_stream_push.argtypes = [ctypes.POINTER(_SharkVaultStreamState), ctypes.c_void_p, ctypes.POINTER(ctypes.c_size_t), ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_uint8]
                lib.shark_vault_stream_push.restype = ctypes.c_int32
                lib.shark_vault_stream_init_pull.argtypes = [ctypes.POINTER(_SharkVaultStreamState), ctypes.c_void_p, ctypes.c_void_p]
                lib.shark_vault_stream_init_pull.restype = ctypes.c_int32
                lib.shark_vault_stream_pull.argtypes = [ctypes.POINTER(_SharkVaultStreamState), ctypes.c_void_p, ctypes.POINTER(ctypes.c_size_t), ctypes.POINTER(ctypes.c_uint8), ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t]
                lib.shark_vault_stream_pull.restype = ctypes.c_int32
                return lib
            except (OSError, AttributeError):
                continue
    return None

_VAULT_C99_LIB = _load_shark_vault_dll()
HAS_SHARK_VAULT = _VAULT_C99_LIB is not None

def _load_shark_dedup_dll():
    base_dir = os.path.dirname(os.path.abspath(__file__))
    root_dir = os.path.dirname(base_dir)
    lib_name = "shark_deduplicate.dll" if sys.platform == "win32" else "libshark_deduplicate.so"
    for cand_dir in (os.path.join(root_dir, "dll"), os.path.join(base_dir, "dll"), base_dir):
        cand = os.path.realpath(os.path.join(cand_dir, lib_name))
        if os.path.isfile(cand):
            try:
                if os.name == "nt" and hasattr(os, "add_dll_directory"):
                    os.add_dll_directory(os.path.dirname(cand))
                lib = ctypes.CDLL(cand, winmode=0) if sys.platform == "win32" else ctypes.CDLL(cand)
                lib.shark_dedup_extract_dict.argtypes = [
                    ctypes.c_char_p, ctypes.c_uint64, ctypes.c_char_p, ctypes.c_uint64,
                    ctypes.c_uint64, ctypes.c_uint64, ctypes.c_char_p, ctypes.c_uint64,
                    ctypes.POINTER(ctypes.c_uint64),
                ]
                lib.shark_dedup_extract_dict.restype = ctypes.c_int32
                return lib
            except (OSError, AttributeError):
                continue
    return None

_DEDUP_C99_LIB = _load_shark_dedup_dll()

def _extract_dedup_dict_c99(ref_bytes: bytes, tgt_bytes: bytes, max_out: int = 8 * 1024 * 1024) -> bytes | None:
    if not ref_bytes or len(ref_bytes) < 64 or len(tgt_bytes) < 64:
        return None
    if _DEDUP_C99_LIB is None:
        return ref_bytes
    cap = min(max_out, len(ref_bytes))
    out_buf = ctypes.create_string_buffer(cap)
    saved_u64 = ctypes.c_uint64(0)
    rc = _DEDUP_C99_LIB.shark_dedup_extract_dict(
        ref_bytes, ctypes.c_uint64(len(ref_bytes)),
        tgt_bytes, ctypes.c_uint64(len(tgt_bytes)),
        ctypes.c_uint64(0x3FF), ctypes.c_uint64(64),
        out_buf, ctypes.c_uint64(cap), ctypes.byref(saved_u64),
    )
    if rc > 0 and saved_u64.value >= 1024:
        return out_buf.raw[:rc]
    return None

ELP8_MAGIC = b"ELP8"
ELP8_VERSION = 1
ELP8_BASE_HDR_FMT = ">4sBBBBQQ"
ELP8_BASE_HDR_LEN = 24
ELP8_ANCHOR_LEN = 64
ELP8_FULL_HDR_LEN = 88
FLAG_MULTI_CHUNK = 0x04
FLAG_AUTH_HMAC = 0x08
FLAG_ENCRYPTED = 0x10
VAULT_TAG_MESSAGE = 0x00
VAULT_TAG_FINAL = 0x03
DEFAULT_CHUNK_SIZE = 16 * 1024 * 1024
MAX_SAFE_CHUNK_SIZE = 256 * 1024 * 1024
MAX_TRAILING_DICT_BYTES = 128 * 1024 * 1024


def sha512_bytes(data: bytes) -> bytes:
    return hashlib.sha512(data).digest()

def compute_s0_sector(anchor_hash: bytes, modulus: int = 8) -> int:
    (val,) = struct.unpack(">Q", anchor_hash[:8])
    return val % modulus

def _derive_aead_key(password: str, salt16: bytes) -> bytes:
    if not HAS_SHARK_VAULT:
        raise SharkUserError("shark_vault.dll is required for Argon2id + XChaCha20-Poly1305 encryption.")
    pw_b = password.encode("utf-8")
    out_key = ctypes.create_string_buffer(32)
    rc = _VAULT_C99_LIB.shark_vault_argon2id_derive(
        pw_b, ctypes.c_size_t(len(pw_b)), ctypes.cast(salt16, ctypes.c_void_p),
        ctypes.c_uint32(2), ctypes.c_uint32(65536), out_key,
    )
    if rc != 0:
        raise SharkUserError("shark_vault.dll: Argon2id key derivation failed.")
    return out_key.raw

def _aead_init_push(state: _SharkVaultStreamState, key: bytes) -> bytes:
    hdr = ctypes.create_string_buffer(24)
    if _VAULT_C99_LIB.shark_vault_stream_init_push(ctypes.byref(state), hdr, ctypes.cast(key, ctypes.c_void_p)) != 0:
        raise SharkUserError("shark_vault.dll: stream_init_push failed.")
    return hdr.raw

def _aead_push(state: _SharkVaultStreamState, msg: bytes, aad: bytes | None, tag: int) -> bytes:
    out_buf = ctypes.create_string_buffer(len(msg) + 17)
    out_len = ctypes.c_size_t(0)
    aad_ptr = ctypes.cast(aad, ctypes.c_void_p) if aad else None
    rc = _VAULT_C99_LIB.shark_vault_stream_push(
        ctypes.byref(state), out_buf, ctypes.byref(out_len),
        ctypes.cast(msg, ctypes.c_void_p), ctypes.c_size_t(len(msg)),
        aad_ptr, ctypes.c_size_t(len(aad) if aad else 0), ctypes.c_uint8(tag),
    )
    if rc != 0:
        raise SharkUserError("shark_vault.dll: AEAD encryption failed.")
    return out_buf.raw[:out_len.value]

def _aead_init_pull(state: _SharkVaultStreamState, hdr: bytes, key: bytes) -> None:
    if _VAULT_C99_LIB.shark_vault_stream_init_pull(ctypes.byref(state), ctypes.cast(hdr, ctypes.c_void_p), ctypes.cast(key, ctypes.c_void_p)) != 0:
        raise SharkUserError("shark_vault.dll: stream_init_pull failed.")

def _aead_pull(state: _SharkVaultStreamState, ct: bytes, aad: bytes | None) -> tuple[bytes, int]:
    if len(ct) < 17:
        raise SharkUserError("Encrypted ELP8 frame truncated.")
    out_buf = ctypes.create_string_buffer(len(ct) - 17)
    out_len = ctypes.c_size_t(0)
    out_tag = ctypes.c_uint8(0)
    aad_ptr = ctypes.cast(aad, ctypes.c_void_p) if aad else None
    rc = _VAULT_C99_LIB.shark_vault_stream_pull(
        ctypes.byref(state), out_buf, ctypes.byref(out_len), ctypes.byref(out_tag),
        ctypes.cast(ct, ctypes.c_void_p), ctypes.c_size_t(len(ct)),
        aad_ptr, ctypes.c_size_t(len(aad) if aad else 0),
    )
    if rc != 0:
        raise SharkUserError("AEAD authentication failed (wrong password or tampered archive).")
    return out_buf.raw[:out_len.value], int(out_tag.value)

def _detect_hardware_topology() -> tuple[int, int, str]:
    """Detects (physical_cores, logical_threads, cache_summary_str) on Windows & POSIX."""
    logical = os.cpu_count() or 4
    phys_cores = 0
    l1_per_core = l2_per_core = l3_total = 0
    try:
        if sys.platform == "win32":
            class CACHE_DESCRIPTOR(ctypes.Structure):
                _fields_ = [("Level", ctypes.c_ubyte), ("Associativity", ctypes.c_ubyte),
                            ("LineSize", ctypes.c_ushort), ("Size", ctypes.c_ulong), ("Type", ctypes.c_int)]
            class INFO_UNION(ctypes.Union):
                _fields_ = [("Cache", CACHE_DESCRIPTOR), ("Pad", ctypes.c_ulonglong * 2)]
            class SLPI(ctypes.Structure):
                _fields_ = [("ProcessorMask", ctypes.c_size_t), ("Relationship", ctypes.c_int), ("u", INFO_UNION)]
            k32 = ctypes.windll.kernel32
            buf_len = ctypes.c_ulong(0)
            k32.GetLogicalProcessorInformation(None, ctypes.byref(buf_len))
            if buf_len.value > 0:
                raw = ctypes.create_string_buffer(buf_len.value)
                if k32.GetLogicalProcessorInformation(raw, ctypes.byref(buf_len)):
                    step = ctypes.sizeof(SLPI)
                    seen_l3 = set()
                    for off in range(0, buf_len.value, step):
                        item = SLPI.from_buffer_copy(raw.raw[off : off + step])
                        if item.Relationship == 0:
                            phys_cores += 1
                        elif item.Relationship == 2 and item.u.Cache.Type != 1:
                            lvl, sz = item.u.Cache.Level, int(item.u.Cache.Size)
                            if lvl == 1:
                                l1_per_core = max(l1_per_core, sz)
                            elif lvl == 2:
                                l2_per_core = max(l2_per_core, sz)
                            elif lvl == 3 and item.ProcessorMask not in seen_l3:
                                seen_l3.add(item.ProcessorMask)
                                l3_total += sz
    except OSError:
        pass
    if phys_cores <= 0 or (logical >= 4 and phys_cores == 1):
        phys_cores = max(1, logical // 2)
    if l1_per_core == 0 and l2_per_core == 0 and l3_total == 0:
        cache_str = "Auto (Hardware-Managed)"
    else:
        fmt = lambda b: f"{b / 1048576.0:.1f} MB" if b >= 1048576 else f"{b // 1024} KB"
        cache_str = f"L1d: {fmt(l1_per_core)}/core | L2: {fmt(l2_per_core)}/core | L3: {fmt(l3_total)}"
    return phys_cores, logical, cache_str

def resolve_office_hardware_plan(
    orig_len: int, mode: str = "balanced", single_core: bool = False,
    g8_scale: int | None = None, chunk_size: int | None = None,
) -> tuple[int, int, int, bool]:
    norm_mode = "extract" if (mode or "").strip().lower() == "extract" else normalize_mode_name(mode)
    m_prof = {"chunk_mb": 16, "rans_scale": 16, "single_core_only": False} if norm_mode == "extract" else get_mode_profile(norm_mode)
    ini = load_global_config()
    avail_ram, _ = get_host_ram_bytes()
    phys_cores, logical_threads, _ = _detect_hardware_topology()
    if ini["physical_cores"] is not None:
        phys_cores = ini["physical_cores"]
    if ini["ram_gb"] is not None:
        avail_ram = min(avail_ram, ini["ram_gb"] * (1024 ** 3))
    cpu_85_budget = max(1, (logical_threads * 85) // 100)
    base_cores = min(phys_cores, cpu_85_budget)
    max_workers = 1 if (single_core or bool(m_prof.get("single_core_only", False))) else (min(base_cores, ini["max_cores"]) if ini["max_cores"] else base_cores)
    max_workers = max(1, min(60, max_workers) if sys.platform == "win32" else max_workers)
    c_sz = max(1, min(MAX_SAFE_CHUNK_SIZE, (min(orig_len, int(m_prof.get("chunk_mb", 16)) * 1024 * 1024) if orig_len > 0 else DEFAULT_CHUNK_SIZE) if chunk_size is None else chunk_size))
    sc = g8_scale if g8_scale in (1, 2, 4, 16, 32, 64) else (ini["rans_scale"] or int(m_prof.get("rans_scale", 16)))
    per_worker = (240 + (sc * 6)) * 1024 * 1024 + (3 * c_sz)
    safe_ram = (avail_ram * (100 - int(MEMORY_POLICY.get("os_free_reserve_pct", 15)))) // 100
    workers = max(1, min(max_workers, max(1, safe_ram // max(1, per_worker))))
    return workers, c_sz, sc, False

def get_hardware_telemetry(
    workers: int, mode: str, g8_scale: int, allow_g10: bool, use_vram: bool, chunk_size: int = DEFAULT_CHUNK_SIZE,
) -> dict:
    avail_ram, total_ram = get_host_ram_bytes()
    phys_cores, logical_threads, cache_str = _detect_hardware_topology()
    per_worker_mb = 260 + ((3 * max(0, chunk_size)) // (1024 * 1024))
    ram_budget_mb = workers * per_worker_mb
    brain_obj = get_autonomous_pyramid_brain()
    brain_state = f"3D-Tetrahedron Pyramid AI (SBW2 v4 | {brain_obj.sample_count} samples)" if brain_obj is not None else "3D-Tetrahedron Pyramid AI (Cold-Start Integer Mode)"
    live_pool = _get_mem_pool() or SharedMemoryPool(phys_cores=phys_cores, log_dir=None)
    return {
        "phys_cores": phys_cores, "logical_threads": logical_threads,
        "ram_budget_mb": ram_budget_mb,
        "ram_line": f"~{ram_budget_mb / 1024.0:.2f} GB | Free: {avail_ram / (1024 ** 3):.1f} / {total_ram / (1024 ** 3):.1f} GB",
        "vram_budget_mb": 0, "vram_line": "Pure-Integer CPU Cache Mode (0 VRAM)",
        "cache_line": cache_str, "pipeline_line": f"v2.1.0-beta {brain_state} -> CORE_00..CORE_05",
        "has_b1": False, "mem_pool_line": live_pool.format_status_line(),
    }

_ACTIVE_MEM_POOL: SharedMemoryPool | None = None
_WORKER_POOL_V2: SharedMemoryPool | None = None

def _get_mem_pool() -> SharedMemoryPool | None:
    return _WORKER_POOL_V2 if _WORKER_POOL_V2 is not None else _ACTIVE_MEM_POOL

def _init_worker_v2(pool_handle: tuple | None) -> None:
    global _WORKER_POOL_V2
    if pool_handle is not None:
        _WORKER_POOL_V2 = SharedMemoryPool.from_worker_handle(pool_handle)

def _worker_encode_v2(
    chunk: bytes, mode: str, rans_scale: int, shm_ref: tuple[str, int] | bytes | None,
    baton_in: tuple[int, int, int, int] = (0, 0, 500, 0),
    allow_custom_brain: bool = False,
) -> tuple[int, bytes, dict]:
    from multiprocessing.shared_memory import SharedMemory
    dict_buf: bytes | None = None
    if isinstance(shm_ref, tuple):
        s_name, s_len = shm_ref
        shm = SharedMemory(name=s_name, create=False)
        try:
            dict_buf = bytes(shm.buf[:s_len])
        finally:
            shm.close()
    elif isinstance(shm_ref, bytes):
        dict_buf = shm_ref

    ticket = _WORKER_POOL_V2.acquire(1, len(chunk), table_scale=rans_scale) if _WORKER_POOL_V2 is not None else 0
    try:
        ledger: dict = {}
        core_id, comp = compress_chunk_autonomous_v2(
            chunk, mode=mode, rans_scale=rans_scale, dict_buf=dict_buf, ledger_out=ledger, baton_in=baton_in,
            allow_custom_brain=allow_custom_brain,
        )
        return core_id, comp, ledger
    finally:
        if _WORKER_POOL_V2 is not None and ticket > 0:
            _WORKER_POOL_V2.release(1, ticket)


def compress_file_stream(
    in_stream, out_stream, orig_len: int, anchor_hash: bytes, chunk_size: int | None = None,
    auth_key: bytes | None = None, password: str | None = None, single_core: bool = False,
    use_vram: bool = False, progress_cb=None, mode: str = "balanced", g8_scale: int | None = None,
    cancel_event=None, active_gear_val=None, chunk_plan: list[int] | None = None,
    chunk_labels: list[str] | None = None, b2_dedup_permille: int = 0,
    chunk_hints: list[str] | None = None, master_plan=None,
    log_dir: str | None = None, gt_manifest_path: str | None = None,
    allow_custom_brain: bool = False,
) -> dict:

    """Compresses stream into RFC-compliant 88/152B ELP8 container governed exclusively by Pyramid AI."""
    (use_vram, b2_dedup_permille, chunk_hints, master_plan)
    norm_mode = normalize_mode_name(mode)
    if not getattr(out_stream, "seekable", lambda: False)():
        raise ValueError("Output stream must be seekable for ELP8 header finalization.")
    ini_cfg = load_global_config()
    if hasattr(out_stream, "name") and isinstance(out_stream.name, str):
        pdir = os.path.dirname(os.path.abspath(out_stream.name))
        if os.path.exists(pdir) and shutil.disk_usage(pdir).free < orig_len + ini_cfg["disk_safety_buffer_mb"] * 1024 * 1024:
            raise SharkUserError("Insufficient disk space for ELP8 output container.")

    eff_workers, eff_chunk_sz, sc, _ = resolve_office_hardware_plan(orig_len, norm_mode, single_core, g8_scale, chunk_size)
    if chunk_plan:
        plan_sizes = [int(sz) for sz in chunk_plan if int(sz) > 0]
        if sum(plan_sizes) != orig_len:
            raise ValueError("Invalid chunk_plan: sum of chunk sizes != orig_len.")
    else:
        plan_sizes = []
        rem = orig_len
        while rem > 0:
            step = min(eff_chunk_sz, rem)
            plan_sizes.append(step)
            rem -= step
    num_chunks = len(plan_sizes)
    is_multi = num_chunks > 1

    flags = (FLAG_MULTI_CHUNK if is_multi else 0) | (FLAG_AUTH_HMAC if auth_key else 0) | (FLAG_ENCRYPTED if password else 0)
    aead_state = _SharkVaultStreamState()
    base_hdr = struct.pack(ELP8_BASE_HDR_FMT, ELP8_MAGIC, ELP8_VERSION, flags, 0, 0, orig_len, 0)
    header_aad = base_hdr[:16] + anchor_hash
    emitted_frames = 0
    if password:
        salt16 = os.urandom(16)
        aead_key = _derive_aead_key(password, salt16)
        aead_hdr24 = _aead_init_push(aead_state, aead_key)
        crypto_prefix = salt16 + aead_hdr24
        out_stream.write(base_hdr + anchor_hash + (b"\x00" * 64 if auth_key else b"") + crypto_prefix)
    else:
        out_stream.write(base_hdr + anchor_hash + (b"\x00" * 64 if auth_key else b""))
        if is_multi:
            out_stream.write(struct.pack(">I", num_chunks))

    def _emit_wire(raw_bytes: bytes, is_final: bool = False) -> int:
        nonlocal emitted_frames
        if password:
            aad_now = header_aad if emitted_frames == 0 else None
            tag_now = VAULT_TAG_FINAL if is_final else VAULT_TAG_MESSAGE
            ct = _aead_push(aead_state, raw_bytes, aad_now, tag_now)
            emitted_frames += 1
            out_stream.write(struct.pack(">I", len(ct)) + ct)
            return 4 + len(ct)
        out_stream.write(raw_bytes)
        return len(raw_bytes)

    if orig_len == 0:
        if password:
            _emit_wire(b"", is_final=True)
        total_comp = 0
        final_hdr = struct.pack(ELP8_BASE_HDR_FMT, ELP8_MAGIC, ELP8_VERSION, flags, 0, 0, 0, 0) + anchor_hash
        out_stream.seek(0)
        if auth_key:
            mac = hmac.new(auth_key, final_hdr, hashlib.sha512).digest()
            out_stream.write(final_hdr + mac)
        else:
            out_stream.write(final_hdr)
        out_stream.seek(0, os.SEEK_END)
        return {"orig_len": 0, "comp_len": 0, "num_chunks": 0, "s0": compute_s0_sector(anchor_hash), "modes": {}, "workers": 1, "chunk_size": eff_chunk_sz, "g8_scale": sc}

    global _ACTIVE_MEM_POOL
    phys_cores, _, _ = _detect_hardware_topology()
    debug_on = os.environ.get("SHARK_DEBUG", "").strip() == "1"
    eff_log_dir = log_dir if log_dir else (os.path.dirname(os.path.abspath(__file__)) if debug_on else None)
    mem_pool = SharedMemoryPool(phys_cores=phys_cores, log_dir=eff_log_dir)
    _ACTIVE_MEM_POOL = mem_pool
    ctrl_auditor = ControllingAuditor(manifest_path=gt_manifest_path, log_dir=eff_log_dir) if debug_on else None

    modes_used: dict[str, int] = {}
    total_comp = 0
    done_b = 0
    steered_cnt = 0
    dict_buf = bytearray()
    cur_baton: tuple[int, int, int, int] = (0, 0, 500, 0)
    max_dict_bytes = 64 * 1024 * 1024

    def _consume_result(idx: int, raw_c: bytes, c_id: int, comp_c: bytes, ledger: dict) -> None:
        nonlocal total_comp, done_b, steered_cnt, cur_baton
        if c_id > 0:
            steered_cnt += 1
        if "next_baton" in ledger:
            cur_baton = tuple(ledger["next_baton"])
        if active_gear_val is not None:
            active_gear_val.value = int(c_id)
        if ctrl_auditor is not None:
            ctrl_auditor.evaluate_chunk(idx, ledger)
        c_name = SYMMETRIC_CORE_CLASS_NAMES.get(c_id, f"CORE_{c_id:02d}")
        d_tag = ledger.get("decision_tag", "")
        lbl = f"{c_name} ({d_tag})" if d_tag else c_name
        modes_used[lbl] = modes_used.get(lbl, 0) + 1
        frame = struct.pack(">BII", c_id, len(raw_c), len(comp_c)) + comp_c
        total_comp += _emit_wire(frame, is_final=(idx == num_chunks - 1))
        done_b += len(raw_c)
        mem_pool.add_live_bytes(len(raw_c))
        if progress_cb is not None:
            cur_lbl = chunk_labels[idx] if (chunk_labels and idx < len(chunk_labels)) else ""
            progress_cb(idx + 1, num_chunks, done_b, orig_len, c_name, cur_lbl)

    try:
        if eff_workers <= 1 or num_chunks <= 1:
            for idx, c_len in enumerate(plan_sizes):
                if cancel_event is not None and cancel_event.is_set():
                    raise SharkUserError("Compression cancelled by user.")
                raw_c = in_stream.read(c_len)
                if len(raw_c) != c_len:
                    raise SharkUserError("Unexpected EOF while reading input stream.")
                matched_dict = bytes(dict_buf) if dict_buf else None
                if len(raw_c) >= 65536 and max_dict_bytes > 0:
                    dict_buf.extend(raw_c)
                    if len(dict_buf) > max_dict_bytes:
                        del dict_buf[: len(dict_buf) - max_dict_bytes]
                ticket = mem_pool.acquire(1, c_len, table_scale=sc, chunk_idx=idx)
                try:
                    ledger: dict = {}
                    c_id, comp_c = compress_chunk_autonomous_v2(
                        raw_c, mode=norm_mode, rans_scale=sc,
                        dict_buf=matched_dict, ledger_out=ledger, baton_in=cur_baton,
                        allow_custom_brain=allow_custom_brain,
                    )
                finally:
                    if ticket > 0:
                        mem_pool.release(1, ticket, chunk_idx=idx)
                _consume_result(idx, raw_c, c_id, comp_c, ledger)
        else:
            from multiprocessing.shared_memory import SharedMemory
            eff_w = min(eff_workers, num_chunks)
            with ProcessPoolExecutor(max_workers=eff_w, initializer=_init_worker_v2, initargs=(mem_pool.export_worker_handle(),)) as pool:
                next_idx = 0
                inflight = {}
                active_shms = {}
                while next_idx < num_chunks or inflight:
                    while next_idx < num_chunks and len(inflight) < eff_w:
                        if cancel_event is not None and cancel_event.is_set():
                            raise SharkUserError("Compression cancelled by user.")
                        c_len = plan_sizes[next_idx]
                        raw_c = in_stream.read(c_len)
                        if len(raw_c) != c_len:
                            raise SharkUserError("Unexpected EOF while reading input stream.")
                        shm_ref = None
                        d_bytes = bytes(dict_buf) if dict_buf else None
                        if len(raw_c) >= 65536 and max_dict_bytes > 0:
                            dict_buf.extend(raw_c)
                            if len(dict_buf) > max_dict_bytes:
                                del dict_buf[: len(dict_buf) - max_dict_bytes]
                        if d_bytes:
                            shm = SharedMemory(create=True, size=len(d_bytes))
                            shm.buf[: len(d_bytes)] = d_bytes
                            active_shms[next_idx] = shm
                            shm_ref = (shm.name, len(d_bytes))
                        fut = pool.submit(_worker_encode_v2, raw_c, norm_mode, sc, shm_ref, cur_baton, allow_custom_brain)
                        inflight[next_idx] = (fut, raw_c)
                        next_idx += 1
                    done_idx = min(inflight.keys())
                    fut, raw_c = inflight.pop(done_idx)
                    try:
                        c_id, comp_c, ledger = fut.result()
                    finally:
                        shm_obj = active_shms.pop(done_idx, None)
                        if shm_obj is not None:
                            try:
                                shm_obj.close()
                                shm_obj.unlink()
                            except OSError:
                                pass
                    _consume_result(done_idx, raw_c, c_id, comp_c, ledger)
    finally:
        _ACTIVE_MEM_POOL = None


    final_hdr = struct.pack(ELP8_BASE_HDR_FMT, ELP8_MAGIC, ELP8_VERSION, flags, 0, 0, orig_len, total_comp) + anchor_hash
    out_stream.seek(0)
    if auth_key:
        mac = hmac.new(auth_key, final_hdr, hashlib.sha512).digest()
        out_stream.write(final_hdr + mac)
    else:
        out_stream.write(final_hdr)
    out_stream.seek(0, os.SEEK_END)

    ctrl_summary = ctrl_auditor.build_summary() if ctrl_auditor is not None else {}
    s_pct = (steered_cnt * 100.0 / max(1, num_chunks))
    return {
        "orig_len": orig_len, "comp_len": total_comp, "num_chunks": num_chunks,
        "s0": compute_s0_sector(anchor_hash), "modes": modes_used,
        "workers": eff_workers, "chunk_size": eff_chunk_sz, "g8_scale": sc,
        "brain": {"steer_pct": s_pct, "learn_pct": 100.0, "forget_pct": 0.0, "steered": steered_cnt, "total": num_chunks, "reset": 0},
        "controlling": ctrl_summary,
    }

def _worker_decode_v2(
    core_id: int, comp_data: bytes, orig_len: int, shm_ref: tuple[str, int] | bytes | None,
) -> bytes:
    from multiprocessing.shared_memory import SharedMemory
    dict_buf: bytes | None = None
    if isinstance(shm_ref, tuple):
        s_name, s_len = shm_ref
        shm = SharedMemory(name=s_name, create=False)
        try:
            dict_buf = bytes(shm.buf[:s_len])
        finally:
            shm.close()
    elif isinstance(shm_ref, bytes):
        dict_buf = shm_ref

    ticket = _WORKER_POOL_V2.acquire(1, orig_len, table_scale=16) if _WORKER_POOL_V2 is not None else 0
    try:
        return decompress_chunk_autonomous_v2(core_id, comp_data, orig_len, dict_buf=dict_buf)
    finally:
        if _WORKER_POOL_V2 is not None and ticket > 0:
            _WORKER_POOL_V2.release(1, ticket)


def decompress_file_stream(
    in_stream, out_stream, auth_key: bytes | None = None, password: str | None = None,
    progress_cb=None, cancel_event=None, single_core: bool = False, active_gear_val=None,
) -> dict:
    """Decompresses an RFC-compliant ELP8 archive with SHA-512 verification."""
    base_hdr = in_stream.read(ELP8_BASE_HDR_LEN)
    if len(base_hdr) != ELP8_BASE_HDR_LEN:
        raise SharkUserError("Truncated ELP8 container header.")
    magic, ver, flags, _, _, orig_len, total_comp = struct.unpack(ELP8_BASE_HDR_FMT, base_hdr)
    if magic != ELP8_MAGIC or ver != ELP8_VERSION:
        raise SharkUserError("Invalid ELP8 container magic or version.")
    anchor_hash = in_stream.read(ELP8_ANCHOR_LEN)
    if len(anchor_hash) != ELP8_ANCHOR_LEN:
        raise SharkUserError("Truncated ELP8 SHA-512 anchor.")
    hdr_for_mac = base_hdr + anchor_hash
    has_hmac = bool(flags & FLAG_AUTH_HMAC)
    is_enc = bool(flags & FLAG_ENCRYPTED)
    is_multi = bool(flags & FLAG_MULTI_CHUNK)
    hdr_bytes = ELP8_FULL_HDR_LEN
    if has_hmac:
        stored_mac = in_stream.read(64)
        if len(stored_mac) != 64:
            raise SharkUserError("Truncated ELP8 HMAC-SHA512 trailer.")
        hdr_bytes += 64
        if auth_key:
            exp_mac = hmac.new(auth_key, hdr_for_mac, hashlib.sha512).digest()
            if not hmac.compare_digest(stored_mac, exp_mac):
                raise SharkUserError("ELP8 container HMAC-SHA512 authentication failed.")

    aead_state = _SharkVaultStreamState()
    header_aad = base_hdr[:16] + anchor_hash
    pulled_frames = 0
    final_tag_seen = False
    if is_enc:
        if not password:
            raise SharkUserError("Password required to decrypt this encrypted ELP8 archive.")
        crypto_prefix = in_stream.read(40)
        if len(crypto_prefix) != 40:
            raise SharkUserError("Truncated ELP8 encryption header.")
        hdr_bytes += 40
        aead_key = _derive_aead_key(password, crypto_prefix[:16])
        _aead_init_pull(aead_state, crypto_prefix[16:40], aead_key)
        num_chunks = -1
    elif is_multi:
        cnt_raw = in_stream.read(4)
        if len(cnt_raw) != 4:
            raise SharkUserError("Truncated ELP8 multi-chunk count.")
        (num_chunks,) = struct.unpack(">I", cnt_raw)
    else:
        num_chunks = 1

    def _read_next_frame() -> tuple[int, int, bytes] | None:
        nonlocal pulled_frames, final_tag_seen
        if is_enc:
            if final_tag_seen:
                return None
            len_b = in_stream.read(4)
            if not len_b:
                raise SharkUserError("Truncated encrypted ELP8 stream (missing SHARK_TAG_FINAL frame).")
            if len(len_b) != 4:
                raise SharkUserError("Truncated encrypted ELP8 frame length.")
            (ct_len,) = struct.unpack(">I", len_b)
            if ct_len < 17 or ct_len > MAX_SAFE_CHUNK_SIZE + 65536:
                raise SharkUserError(f"Invalid encrypted ELP8 frame length: {ct_len}")
            ct = in_stream.read(ct_len)
            if len(ct) != ct_len:
                raise SharkUserError("Truncated encrypted ELP8 frame payload.")
            aad_now = header_aad if pulled_frames == 0 else None
            plain, f_tag = _aead_pull(aead_state, ct, aad_now)
            pulled_frames += 1
            if f_tag == VAULT_TAG_FINAL:
                final_tag_seen = True
            elif f_tag != VAULT_TAG_MESSAGE:
                raise SharkUserError(f"Unexpected AEAD stream frame tag: 0x{f_tag:02x}")
            if len(plain) == 0:
                return None
            if len(plain) < 9:
                raise SharkUserError("Truncated decrypted ELP8 chunk frame header.")
            c_id, c_orig, c_comp = struct.unpack(">BII", plain[:9])
            if c_orig > MAX_SAFE_CHUNK_SIZE or c_comp > MAX_SAFE_CHUNK_SIZE or (9 + c_comp) != len(plain):
                raise SharkUserError("Corrupted decrypted ELP8 chunk frame bounds.")
            return c_id, c_orig, plain[9 : 9 + c_comp]
        fh = in_stream.read(9)
        if not fh:
            return None
        if len(fh) != 9:
            raise SharkUserError("Truncated ELP8 chunk frame header.")
        c_id, c_orig, c_comp = struct.unpack(">BII", fh)
        if c_orig > MAX_SAFE_CHUNK_SIZE or c_comp > MAX_SAFE_CHUNK_SIZE:
            raise SharkUserError("Corrupted ELP8 chunk frame bounds.")
        pay = in_stream.read(c_comp)
        if len(pay) != c_comp:
            raise SharkUserError("Truncated ELP8 chunk payload.")
        return c_id, c_orig, pay

    def _chunk_needs_dict(c_id: int, pay: bytes) -> bool:
        if c_id == 0 or len(pay) < 11 or pay[:4] != b"SP20":
            return False
        n_ops, col_id = pay[4], pay[5]
        ezf_off = 6 + n_ops
        return (col_id == 2) and (len(pay) >= ezf_off + 5) and (pay[ezf_off : ezf_off + 4] == b"EZF2") and (pay[ezf_off + 4] == 21)

    global _ACTIVE_MEM_POOL
    hasher = hashlib.sha512()
    modes_used: dict[str, int] = {}
    written = 0
    idx = 0
    dict_buf = bytearray()
    max_dict_bytes = 64 * 1024 * 1024

    avail_ram, _ = get_host_ram_bytes()
    phys_cores, _, _ = _detect_hardware_topology()
    debug_on = os.environ.get("SHARK_DEBUG", "").strip() == "1"
    eff_log_dir = os.path.dirname(os.path.abspath(__file__)) if debug_on else None
    mem_pool = SharedMemoryPool(phys_cores=phys_cores, log_dir=eff_log_dir)
    _ACTIVE_MEM_POOL = mem_pool

    if single_core or num_chunks == 1:
        eff_w = 1
    else:
        safe_ram = (avail_ram * (100 - int(MEMORY_POLICY.get("os_free_reserve_pct", 15)))) // 100
        per_extract_worker = 320 * 1024 * 1024
        ram_capped_w = max(1, safe_ram // per_extract_worker)
        eff_w = max(1, min(phys_cores, ram_capped_w))
        if num_chunks > 1:
            eff_w = min(eff_w, num_chunks)
        if sys.platform == "win32":
            eff_w = min(60, eff_w)

    def _write_decoded(c_id: int, raw_c: bytes) -> None:
        nonlocal written, idx
        if active_gear_val is not None:
            active_gear_val.value = int(c_id)
        out_stream.write(raw_c)
        hasher.update(raw_c)
        written += len(raw_c)
        mem_pool.add_live_bytes(len(raw_c))
        c_name = SYMMETRIC_CORE_CLASS_NAMES.get(c_id, f"CORE_{c_id:02d}")
        modes_used[c_name] = modes_used.get(c_name, 0) + 1
        if len(raw_c) >= 65536:
            dict_buf.extend(raw_c)
            if len(dict_buf) > max_dict_bytes:
                del dict_buf[: len(dict_buf) - max_dict_bytes]
        idx += 1
        if progress_cb is not None:
            progress_cb(idx, max(idx, num_chunks if num_chunks > 0 else idx), written, orig_len, c_name, "")

    try:
        if eff_w <= 1:
            while True:
                if num_chunks >= 0 and idx >= num_chunks:
                    break
                if cancel_event is not None and cancel_event.is_set():
                    raise SharkUserError("Extraction cancelled by user.")
                frm = _read_next_frame()
                if frm is None:
                    break
                c_id, c_orig, pay = frm
                d_snap = bytes(dict_buf) if (_chunk_needs_dict(c_id, pay) and dict_buf) else None
                ticket = mem_pool.acquire(1, c_orig, table_scale=16, chunk_idx=idx)
                try:
                    raw_c = decompress_chunk_autonomous_v2(c_id, pay, c_orig, dict_buf=d_snap)
                finally:
                    if ticket > 0:
                        mem_pool.release(1, ticket, chunk_idx=idx)
                del d_snap, pay
                _write_decoded(c_id, raw_c)
                del raw_c
        else:
            from multiprocessing.shared_memory import SharedMemory
            with ProcessPoolExecutor(
                max_workers=eff_w,
                initializer=_init_worker_v2,
                initargs=(mem_pool.export_worker_handle(),),
            ) as pool:
                inflight: dict[int, tuple[int, object]] = {}
                active_shms: dict[int, SharedMemory] = {}
                next_rd = 0
                next_wr = 0
                eof_hit = False
                try:
                    while not eof_hit or inflight:
                        while not eof_hit and len(inflight) < eff_w:
                            if num_chunks >= 0 and next_rd >= num_chunks:
                                eof_hit = True
                                break
                            if cancel_event is not None and cancel_event.is_set():
                                raise SharkUserError("Extraction cancelled by user.")
                            frm = _read_next_frame()
                            if frm is None:
                                eof_hit = True
                                break
                            c_id, c_orig, pay = frm
                            needs_dict = _chunk_needs_dict(c_id, pay)
                            if needs_dict and next_rd > next_wr:
                                while next_wr < next_rd:
                                    w_cid, w_fut = inflight.pop(next_wr)
                                    try:
                                        raw_c = w_fut.result()
                                    finally:
                                        shm_obj = active_shms.pop(next_wr, None)
                                        if shm_obj is not None:
                                            try:
                                                shm_obj.close()
                                                shm_obj.unlink()
                                            except OSError:
                                                pass
                                    del w_fut
                                    _write_decoded(w_cid, raw_c)
                                    del raw_c
                                    next_wr += 1
                            shm_ref = None
                            if needs_dict and dict_buf:
                                shm = SharedMemory(create=True, size=len(dict_buf))
                                shm.buf[: len(dict_buf)] = dict_buf
                                active_shms[next_rd] = shm
                                shm_ref = (shm.name, len(dict_buf))
                            fut = pool.submit(_worker_decode_v2, c_id, pay, c_orig, shm_ref)
                            del pay
                            inflight[next_rd] = (c_id, fut)
                            del fut
                            next_rd += 1
                            if needs_dict:
                                break
                        if inflight:
                            w_cid, w_fut = inflight.pop(next_wr)
                            try:
                                raw_c = w_fut.result()
                            finally:
                                shm_obj = active_shms.pop(next_wr, None)
                                if shm_obj is not None:
                                    try:
                                        shm_obj.close()
                                        shm_obj.unlink()
                                    except OSError:
                                        pass
                            del w_fut
                            _write_decoded(w_cid, raw_c)
                            del raw_c
                            next_wr += 1
                finally:
                    for _, pending_fut in inflight.values():
                        pending_fut.cancel()
                    inflight.clear()
                    for shm_obj in active_shms.values():
                        try:
                            shm_obj.close()
                            shm_obj.unlink()
                        except OSError:
                            pass
                    active_shms.clear()
    finally:
        _ACTIVE_MEM_POOL = None
        dict_buf.clear()

    if is_enc and not final_tag_seen:
        raise SharkUserError("Truncated encrypted ELP8 archive (missing final AEAD tag).")
    if written != orig_len:
        raise SharkUserError(f"ELP8 decompressed byte count mismatch: expected {orig_len}, got {written}.")
    if hasher.digest() != anchor_hash:
        raise SharkUserError("ELP8 SHA-512 integrity check failed after decompression.")
    return {
        "orig_len": orig_len, "comp_len": total_comp, "num_chunks": idx,
        "s0": compute_s0_sector(anchor_hash), "workers": eff_w,
        "hdr_bytes": hdr_bytes, "encrypted": is_enc, "has_hmac": has_hmac,
        "modes": modes_used,
    }
