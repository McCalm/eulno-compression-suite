# ==============================================================================
# FILE:         commands/shark_engine.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     ENSHARK
# PROJECT:      enshark (.esk) — Deterministic Integer & Neural Compression Engine
# MODULE:       v2.2.0 ESK Core Engine (RFC draft-enshark-esk-00 & Autonomous Pyramid AI)
# VERSION:      v2.2.0-beta
# DATE:         2026-12-31
#
# DESCRIPTION:  Implements the RFC draft-enshark-esk-00 Big-Endian container
#               (88B primary header + TLV extensions + socket streaming 0x20),
#               Argon2id + XChaCha20-Poly1305 AEAD vault (with SHARK_TAG_FINAL
#               truncation defense & full header AAD binding), autonomous
#               3D-Tetrahedron Pyramid AI routing (CORE_00 .. CORE_05), and
#               backward-compatible .elp8 decoding.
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
    SHARK_VERSION,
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


ESK_MAGIC = b"ESK!"
LEGACY_ELP8_MAGIC = b"ELP8"
ESK_VERSION = 1
ESK_BASE_HDR_FMT = ">4sBBHQQ"
ESK_BASE_HDR_LEN = 24
ESK_ANCHOR_LEN = 64
ESK_FULL_HDR_LEN = 88

# Backward-compatible aliases for external callers
ELP8_MAGIC = ESK_MAGIC
ELP8_VERSION = ESK_VERSION
ELP8_BASE_HDR_FMT = ESK_BASE_HDR_FMT
ELP8_BASE_HDR_LEN = ESK_BASE_HDR_LEN
ELP8_ANCHOR_LEN = ESK_ANCHOR_LEN
ELP8_FULL_HDR_LEN = ESK_FULL_HDR_LEN

FLAG_ADVISORY_MASK = 0x03
FLAG_MULTI_CHUNK = 0x04
FLAG_AUTH_HMAC = 0x08
FLAG_ENCRYPTED = 0x10
FLAG_STREAMING = 0x20
FLAG_CRITICAL_MASK = 0xC0

CODEC_RAW_BYPASS = 0x00
CODEC_CONTROL_PROBE = 0xFE
CODEC_CONTROL_EOS = 0xFF

MAX_TLV_RECORDS = 64
RFC_HARD_FRAME_MAX = 1 << 30  # 2^30 bytes (1 GiB)

VAULT_TAG_MESSAGE = 0x00
VAULT_TAG_REKEY = 0x02
VAULT_TAG_FINAL = 0x03

DEFAULT_CHUNK_SIZE = 16 * 1024 * 1024
MAX_SAFE_CHUNK_SIZE = 256 * 1024 * 1024
MAX_TRAILING_DICT_BYTES = 128 * 1024 * 1024
MAX_GOP_CHUNKS = 32
MAX_GOP_RAW_BYTES = 512 * 1024 * 1024

def sha512_bytes(data: bytes) -> bytes:
    return hashlib.sha512(data).digest()

def compute_s0_sector(anchor_hash: bytes, modulus: int = 8) -> int:
    (val,) = struct.unpack(">Q", anchor_hash[:8])
    return val % modulus

def encode_tlv_extensions(records: list[tuple[int, int, bytes]] | None) -> bytes:
    """Encodes RFC Section 3.2 TLV records: (ext_type, ext_flags, ext_value)."""
    if not records:
        return b""
    if len(records) > MAX_TLV_RECORDS:
        raise SharkUserError(f"ESK Extension Block exceeds maximum {MAX_TLV_RECORDS} TLV records.")
    out = bytearray()
    for ext_type, ext_flags, ext_val in records:
        if not (0 <= ext_type <= 0xFF) or not (0 <= ext_flags <= 0xFF):
            raise SharkUserError("Invalid TLV Ext Type or Ext Flags.")
        if not ext_val or len(ext_val) > 0xFFFF:
            raise SharkUserError("RFC Section 3.2: TLV Ext Value Length must be 1..65535 bytes.")
        out.extend(struct.pack(">BBH", ext_type, ext_flags, len(ext_val)))
        out.extend(ext_val)
    if len(out) > 0xFFFF:
        raise SharkUserError("ESK Extension Header Length exceeds uint16_t maximum (65535 bytes).")
    return bytes(out)

def parse_tlv_extensions(tlv_bytes: bytes) -> list[tuple[int, int, bytes]]:
    """Validates and parses RFC Section 3.2 TLV Extension Block (max 64 records, value >= 1)."""
    pos = 0
    total = len(tlv_bytes)
    parsed: list[tuple[int, int, bytes]] = []
    while pos < total:
        if len(parsed) >= MAX_TLV_RECORDS:
            raise SharkUserError(f"RFC Section 3.2 violation: >{MAX_TLV_RECORDS} TLV records in Extension Block.")
        if pos + 4 > total:
            raise SharkUserError("Truncated TLV record header in ESK Extension Block.")
        ext_type, ext_flags, val_len = struct.unpack(">BBH", tlv_bytes[pos : pos + 4])
        pos += 4
        if val_len < 1:
            raise SharkUserError("RFC Section 3.2 violation: TLV Ext Value Length must be >= 1.")
        if pos + val_len > total:
            raise SharkUserError("Truncated TLV record value in ESK Extension Block.")
        if ext_flags & 0x80:
            raise SharkUserError(f"Unsupported Critical TLV Extension encountered (Ext Type 0x{ext_type:02x}).")
        parsed.append((ext_type, ext_flags, tlv_bytes[pos : pos + val_len]))
        pos += val_len
    if pos != total:
        raise SharkUserError("TLV record sum mismatch against Extension Header Length.")
    return parsed

def build_esk_probe_challenge() -> tuple[bytes, bytes]:
    """Builds RFC Section 5 Codec ID 0xFE Self-Test Handshake challenge frame + 32B Nonce_C."""
    nonce_c = os.urandom(32)
    frame = struct.pack(">BII", CODEC_CONTROL_PROBE, 0, 32) + nonce_c
    return frame, nonce_c

def respond_esk_probe(
    probe_frame: bytes, primary_hdr_88b: bytes,
    max_chunk_size: int = DEFAULT_CHUNK_SIZE, cap_mask: int = 0x0000003F,
) -> bytes:
    """Validates incoming 0xFE challenge frame and emits RFC 104B PROBE_ACK frame."""
    if len(probe_frame) != 41:
        raise SharkUserError("Invalid ESK 0xFE probe frame length.")
    c_id, c_orig, c_comp = struct.unpack(">BII", probe_frame[:9])
    if c_id != CODEC_CONTROL_PROBE or c_orig != 0 or c_comp != 32:
        raise SharkUserError("Malformed ESK 0xFE probe header.")
    nonce_c = probe_frame[9:41]
    nonce_r = os.urandom(32)
    digest = hashlib.sha512(b"ESK-PROBE-ACK-V1" + nonce_c + nonce_r + primary_hdr_88b).digest()
    ack_payload = nonce_r + digest + struct.pack(">II", int(max_chunk_size), int(cap_mask))
    return struct.pack(">BII", CODEC_CONTROL_PROBE, 0, 104) + ack_payload

def verify_esk_probe_ack(ack_frame: bytes, nonce_c: bytes, primary_hdr_88b: bytes) -> tuple[int, int]:
    """Verifies 104B PROBE_ACK frame and returns (max_accepted_chunk_size, receiver_cap_mask)."""
    if len(ack_frame) != 113:
        raise SharkUserError("Invalid ESK 0xFE PROBE_ACK frame length.")
    c_id, c_orig, c_comp = struct.unpack(">BII", ack_frame[:9])
    if c_id != CODEC_CONTROL_PROBE or c_orig != 0 or c_comp != 104:
        raise SharkUserError("Malformed ESK 0xFE PROBE_ACK header.")
    payload = ack_frame[9:113]
    nonce_r = payload[:32]
    got_digest = payload[32:96]
    exp_digest = hashlib.sha512(b"ESK-PROBE-ACK-V1" + nonce_c + nonce_r + primary_hdr_88b).digest()
    if not hmac.compare_digest(got_digest, exp_digest):
        raise SharkUserError("ESK 0xFE Self-Test Handshake digest mismatch.")
    max_chunk_sz, cap_mask = struct.unpack(">II", payload[96:104])
    return int(max_chunk_sz), int(cap_mask)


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
    per_worker = max(1100 * 1024 * 1024, (240 + (sc * 6)) * 1024 * 1024 + (3 * c_sz)) if sc >= 64 else ((240 + (sc * 6)) * 1024 * 1024 + (3 * c_sz))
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
        "cache_line": cache_str, "pipeline_line": f"{SHARK_VERSION} {brain_state} -> CORE_00..CORE_05",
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

def _worker_encode_gop(
    gop_chunks: list[bytes], mode: str, rans_scale: int,
    baton_in: tuple[int, int, int, int] = (0, 0, 500, 0),
    allow_custom_brain: bool = False,
) -> list[tuple[int, bytes, dict]]:
    results: list[tuple[int, bytes, dict]] = []
    group_dict = bytearray()
    cur_b = baton_in
    prev_col = -1
    prev_ascii = -1
    for ch in gop_chunks:
        ticket = _WORKER_POOL_V2.acquire(1, len(ch), table_scale=rans_scale) if _WORKER_POOL_V2 is not None else 0
        try:
            ledger: dict = {}
            d_snap = bytes(group_dict) if group_dict else None
            core_id, comp = compress_chunk_autonomous_v2(
                ch, mode=mode, rans_scale=rans_scale, dict_buf=d_snap, ledger_out=ledger, baton_in=cur_b,
                allow_custom_brain=allow_custom_brain,
            )
            cur_col = int(ledger.get("collector_id", -1))
            cur_ascii = int(ledger.get("ascii_pm", 0))
            has_dict_bit = bool(len(comp) >= 5 and comp[:4] == b"SP20" and (comp[4] & 0x80))
            if core_id == 0 or len(ch) < 65536 or not has_dict_bit or (prev_col >= 0 and cur_col != prev_col) or (prev_ascii >= 0 and abs(cur_ascii - prev_ascii) > 250):
                group_dict.clear()
            if core_id > 0 and len(ch) >= 65536 and cur_col in (1, 2, 6):
                group_dict.extend(ch)
                if len(group_dict) > MAX_TRAILING_DICT_BYTES:
                    del group_dict[: len(group_dict) - MAX_TRAILING_DICT_BYTES]
            cur_b = tuple(ledger.get("next_baton", cur_b))
            prev_col = cur_col
            prev_ascii = cur_ascii
            results.append((core_id, comp, ledger))
        finally:
            if _WORKER_POOL_V2 is not None and ticket > 0:
                _WORKER_POOL_V2.release(1, ticket)
    return results

def compress_file_stream(
    in_stream, out_stream, orig_len: int, anchor_hash: bytes, chunk_size: int | None = None,
    auth_key: bytes | None = None, password: str | None = None, single_core: bool = False,
    use_vram: bool = False, progress_cb=None, mode: str = "balanced", g8_scale: int | None = None,
    cancel_event=None, active_gear_val=None, chunk_plan: list[int] | None = None,
    chunk_labels: list[str] | None = None, b2_dedup_permille: int = 0,
    chunk_hints: list[str] | None = None, master_plan=None,
    log_dir: str | None = None, gt_manifest_path: str | None = None,
    allow_custom_brain: bool = False, streaming_mode: bool = False,
    tlv_records: list[tuple[int, int, bytes]] | None = None,
) -> dict:

    """Compresses stream into RFC draft-enshark-esk-00 compliant ESK container governed by Pyramid AI."""
    (use_vram, b2_dedup_permille, chunk_hints, master_plan)
    norm_mode = normalize_mode_name(mode)
    is_seekable = bool(getattr(out_stream, "seekable", lambda: False)())
    if not is_seekable and not streaming_mode:
        streaming_mode = True
    ini_cfg = load_global_config()
    if hasattr(out_stream, "name") and isinstance(out_stream.name, str):
        pdir = os.path.dirname(os.path.abspath(out_stream.name))
        if os.path.exists(pdir) and shutil.disk_usage(pdir).free < orig_len + ini_cfg["disk_safety_buffer_mb"] * 1024 * 1024:
            raise SharkUserError("Insufficient disk space for ESK output container.")

    tlv_blob = encode_tlv_extensions(tlv_records)
    ext_len = len(tlv_blob)
    eff_workers, eff_chunk_sz, sc, _ = resolve_office_hardware_plan(orig_len, norm_mode, single_core, g8_scale, chunk_size)
    if streaming_mode:
        plan_sizes = []
        num_chunks = 0
        is_multi = False
    elif chunk_plan:
        plan_sizes = [int(sz) for sz in chunk_plan if int(sz) > 0]
        if sum(plan_sizes) != orig_len:
            raise ValueError("Invalid chunk_plan: sum of chunk sizes != orig_len.")
        num_chunks = len(plan_sizes)
        is_multi = num_chunks > 1
    else:
        plan_sizes = []
        rem = orig_len
        while rem > 0:
            step = min(eff_chunk_sz, rem)
            plan_sizes.append(step)
            rem -= step
        num_chunks = len(plan_sizes)
        is_multi = num_chunks > 1

    flags = (
        (FLAG_MULTI_CHUNK if is_multi else 0)
        | (FLAG_AUTH_HMAC if auth_key else 0)
        | (FLAG_ENCRYPTED if password else 0)
        | (FLAG_STREAMING if streaming_mode else 0)
    )
    hdr_orig_len = 0 if streaming_mode else orig_len
    hdr_anchor = (b"\x00" * 64) if streaming_mode else anchor_hash
    base_hdr = struct.pack(ESK_BASE_HDR_FMT, ESK_MAGIC, ESK_VERSION, flags, ext_len, hdr_orig_len, 0)
    primary_hdr = base_hdr + hdr_anchor
    mac_tag = hmac.new(auth_key, primary_hdr + tlv_blob, hashlib.sha512).digest() if auth_key else b""
    header_aad = primary_hdr + mac_tag + tlv_blob

    aead_state = _SharkVaultStreamState()
    emitted_frames = 0
    if password:
        salt16 = os.urandom(16)
        aead_key = _derive_aead_key(password, salt16)
        aead_hdr24 = _aead_init_push(aead_state, aead_key)
        crypto_prefix = salt16 + aead_hdr24
        out_stream.write(primary_hdr + mac_tag + tlv_blob + crypto_prefix)
    else:
        out_stream.write(primary_hdr + mac_tag + tlv_blob)
        if is_multi and not streaming_mode:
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

    if streaming_mode:
        stream_hasher = hashlib.sha512()
        stream_orig_total = 0
        total_comp = 0
        modes_used: dict[str, int] = {}
        idx = 0
        while True:
            if cancel_event is not None and cancel_event.is_set():
                raise SharkUserError("Streaming compression cancelled by user.")
            raw_c = in_stream.read(eff_chunk_sz)
            if not raw_c:
                break
            stream_hasher.update(raw_c)
            stream_orig_total += len(raw_c)
            ledger: dict = {}
            c_id, comp_c = compress_chunk_autonomous_v2(
                raw_c, mode=norm_mode, rans_scale=sc, ledger_out=ledger, allow_custom_brain=allow_custom_brain,
            )
            c_name = SYMMETRIC_CORE_CLASS_NAMES.get(c_id, f"CORE_{c_id:02d}")
            modes_used[c_name] = modes_used.get(c_name, 0) + 1
            frame = struct.pack(">BII", c_id, len(raw_c), len(comp_c)) + comp_c
            total_comp += _emit_wire(frame, is_final=False)
            idx += 1
            if progress_cb is not None:
                progress_cb(idx, idx, stream_orig_total, stream_orig_total, c_name, "")
        final_digest = stream_hasher.digest()
        eos_payload = struct.pack(">Q", stream_orig_total) + final_digest
        eos_frame = struct.pack(">BII", CODEC_CONTROL_EOS, 0, 72) + eos_payload
        total_comp += _emit_wire(eos_frame, is_final=True)
        out_stream.flush()
        return {
            "orig_len": stream_orig_total, "comp_len": total_comp, "num_chunks": idx,
            "s0": compute_s0_sector(final_digest), "modes": modes_used,
            "workers": 1, "chunk_size": eff_chunk_sz, "g8_scale": sc,
        }

    if orig_len == 0:
        if password:
            _emit_wire(b"", is_final=True)
        out_stream.flush()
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
    max_dict_bytes = 0 if norm_mode == "fast" else MAX_TRAILING_DICT_BYTES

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
            prev_col = -1
            prev_ascii = -1
            for idx, c_len in enumerate(plan_sizes):
                if cancel_event is not None and cancel_event.is_set():
                    raise SharkUserError("Compression cancelled by user.")
                raw_c = in_stream.read(c_len)
                if len(raw_c) != c_len:
                    raise SharkUserError("Unexpected EOF while reading input stream.")
                matched_dict = bytes(dict_buf) if (dict_buf and max_dict_bytes > 0) else None
                ticket = mem_pool.acquire(1, c_len, table_scale=sc, chunk_idx=idx)
                try:
                    ledger: dict = {}
                    c_id, comp_c = compress_chunk_autonomous_v2(
                        raw_c, mode=norm_mode, rans_scale=sc,
                        dict_buf=matched_dict, ledger_out=ledger, baton_in=cur_baton,
                        allow_custom_brain=allow_custom_brain,
                    )
                    cur_col = int(ledger.get("collector_id", -1))
                    cur_ascii = int(ledger.get("ascii_pm", 0))
                    has_dict_bit = bool(len(comp_c) >= 5 and comp_c[:4] == b"SP20" and (comp_c[4] & 0x80))
                    if c_id == 0 or len(raw_c) < 65536 or not has_dict_bit or (prev_col >= 0 and cur_col != prev_col) or (prev_ascii >= 0 and abs(cur_ascii - prev_ascii) > 250):
                        dict_buf.clear()
                    if max_dict_bytes > 0 and c_id > 0 and len(raw_c) >= 65536 and cur_col in (1, 2, 6):
                        dict_buf.extend(raw_c)
                        if len(dict_buf) > max_dict_bytes:
                            del dict_buf[: len(dict_buf) - max_dict_bytes]
                    prev_col = cur_col
                    prev_ascii = cur_ascii

                finally:
                    if ticket > 0:
                        mem_pool.release(1, ticket, chunk_idx=idx)
                _consume_result(idx, raw_c, c_id, comp_c, ledger)
        else:
            eff_w = min(eff_workers, num_chunks)
            gop_len = 1 if norm_mode == "fast" else max(2, min(4, num_chunks // max(1, 2 * eff_w)))
            with ProcessPoolExecutor(max_workers=eff_w, initializer=_init_worker_v2, initargs=(mem_pool.export_worker_handle(),)) as pool:
                next_idx = 0
                inflight = {}
                while next_idx < num_chunks or inflight:
                    while next_idx < num_chunks and len(inflight) < eff_w:
                        if cancel_event is not None and cancel_event.is_set():
                            raise SharkUserError("Compression cancelled by user.")
                        gop_start = next_idx
                        gop_raws: list[bytes] = []
                        while next_idx < num_chunks and len(gop_raws) < gop_len:
                            c_len = plan_sizes[next_idx]
                            raw_c = in_stream.read(c_len)
                            if len(raw_c) != c_len:
                                raise SharkUserError("Unexpected EOF while reading input stream.")
                            gop_raws.append(raw_c)
                            next_idx += 1
                        fut = pool.submit(_worker_encode_gop, gop_raws, norm_mode, sc, cur_baton, allow_custom_brain)
                        inflight[gop_start] = (fut, gop_raws)
                    done_start = min(inflight.keys())
                    fut, gop_raws = inflight.pop(done_start)
                    gop_res = fut.result()
                    for off_i, (raw_c, (c_id, comp_c, ledger)) in enumerate(zip(gop_raws, gop_res)):
                        _consume_result(done_start + off_i, raw_c, c_id, comp_c, ledger)
    finally:

        _ACTIVE_MEM_POOL = None

    hdr_payload_len = 0 if password else total_comp
    final_hdr = struct.pack(ESK_BASE_HDR_FMT, ESK_MAGIC, ESK_VERSION, flags, ext_len, orig_len, hdr_payload_len) + anchor_hash
    out_stream.seek(0)
    if auth_key:
        mac = hmac.new(auth_key, final_hdr + tlv_blob, hashlib.sha512).digest()
        out_stream.write(final_hdr + mac + tlv_blob)
    else:
        out_stream.write(final_hdr + tlv_blob)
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

def _calc_ascii_permille_fast(buf: bytes) -> int:
    n = len(buf)
    if n < 16:
        return 0
    if n <= 65536:
        probe = buf
    else:
        mv = memoryview(buf)
        win = 16384
        mid1 = max(win, (n - win) // 3)
        mid2 = max(mid1 + win, ((n - win) * 2) // 3)
        end_off = n - win
        probe = b"".join((bytes(mv[0:win]), bytes(mv[mid1 : mid1 + win]), bytes(mv[mid2 : mid2 + win]), bytes(mv[end_off:n])))
    m = len(probe)
    ascii_cnt = sum(1 for b in probe if (32 <= b <= 126) or b in (9, 10, 13))
    return (ascii_cnt * 1000) // m


def _worker_decode_gop(
    gop_frames: list[tuple[int, int, bytes]],
) -> list[tuple[int, bytes]]:
    out: list[tuple[int, bytes]] = []
    group_dict = bytearray()
    prev_col = -1
    prev_ascii = -1
    for core_id, orig_len, comp_data in gop_frames:
        acq_core = int(core_id) if 0 <= int(core_id) <= 5 else 2
        ticket = _WORKER_POOL_V2.acquire(acq_core, orig_len, table_scale=1) if _WORKER_POOL_V2 is not None else 0
        try:
            d_snap = bytes(group_dict) if group_dict else None
            raw_c = decompress_chunk_autonomous_v2(core_id, comp_data, orig_len, dict_buf=d_snap)
            has_sp20 = bool(len(comp_data) >= 6 and comp_data[:4] == b"SP20")
            cur_col = int(comp_data[5]) if has_sp20 else -1
            has_dict_bit = bool(has_sp20 and (comp_data[4] & 0x80))
            cur_ascii = _calc_ascii_permille_fast(raw_c) if len(raw_c) >= 16 else 0
            if core_id == 0 or len(raw_c) < 65536 or not has_dict_bit or (prev_col >= 0 and cur_col != prev_col) or (prev_ascii >= 0 and abs(cur_ascii - prev_ascii) > 250):
                group_dict.clear()
            if core_id > 0 and len(raw_c) >= 65536 and cur_col in (1, 2, 6):
                group_dict.extend(raw_c)
                if len(group_dict) > MAX_TRAILING_DICT_BYTES:
                    del group_dict[: len(group_dict) - MAX_TRAILING_DICT_BYTES]
            prev_col = cur_col
            prev_ascii = cur_ascii
            out.append((core_id, raw_c))
        finally:
            if _WORKER_POOL_V2 is not None and ticket > 0:
                _WORKER_POOL_V2.release(acq_core, ticket)
    return out

def decompress_file_stream(
    in_stream, out_stream, auth_key: bytes | None = None, password: str | None = None,
    progress_cb=None, cancel_event=None, single_core: bool = False, active_gear_val=None,
    require_encrypted: bool = False, require_hmac: bool = False,
) -> dict:
    """Decompresses an RFC draft-enshark-esk-00 (.esk) or legacy .elp8 archive with SHA-512 verification."""
    base_hdr = in_stream.read(ESK_BASE_HDR_LEN)
    if len(base_hdr) != ESK_BASE_HDR_LEN:
        raise SharkUserError("Truncated ESK container header.")
    magic, ver, flags, ext_len, orig_len, total_comp = struct.unpack(ESK_BASE_HDR_FMT, base_hdr)
    if magic not in (ESK_MAGIC, LEGACY_ELP8_MAGIC) or ver != ESK_VERSION:
        raise SharkUserError("Invalid ESK container magic or version.")
    is_legacy_elp8 = (magic == LEGACY_ELP8_MAGIC)

    if not is_legacy_elp8 and (flags & FLAG_CRITICAL_MASK):
        raise SharkUserError(f"Unsupported critical ESK header flags: 0x{flags & FLAG_CRITICAL_MASK:02x}")

    has_hmac = bool(flags & FLAG_AUTH_HMAC)
    is_enc = bool(flags & FLAG_ENCRYPTED)
    is_streaming = bool(flags & FLAG_STREAMING)
    is_multi = bool(flags & FLAG_MULTI_CHUNK) and not (is_enc or is_streaming)

    if require_encrypted and not is_enc:
        raise SharkUserError("Security policy violation: encrypted ESK container required.")
    if require_hmac and not has_hmac:
        raise SharkUserError("Security policy violation: HMAC-authenticated ESK container required.")

    anchor_hash = in_stream.read(ESK_ANCHOR_LEN)
    if len(anchor_hash) != ESK_ANCHOR_LEN:
        raise SharkUserError("Truncated ESK SHA-512 anchor.")
    primary_hdr = base_hdr + anchor_hash
    hdr_bytes = ESK_FULL_HDR_LEN

    stored_mac = b""
    if has_hmac:
        stored_mac = in_stream.read(64)
        if len(stored_mac) != 64:
            raise SharkUserError("Truncated ESK HMAC-SHA512 tag.")
        hdr_bytes += 64

    tlv_blob = b""
    if ext_len > 0:
        tlv_blob = in_stream.read(ext_len)
        if len(tlv_blob) != ext_len:
            raise SharkUserError("Truncated ESK TLV Extension Block.")
        parse_tlv_extensions(tlv_blob)
        hdr_bytes += ext_len

    if has_hmac and auth_key:
        exp_mac = hmac.new(auth_key, primary_hdr + tlv_blob, hashlib.sha512).digest()
        if not hmac.compare_digest(stored_mac, exp_mac):
            raise SharkUserError("ESK container HMAC-SHA512 authentication failed.")

    aead_state = _SharkVaultStreamState()
    header_aad = (base_hdr[:16] + anchor_hash) if is_legacy_elp8 else (primary_hdr + stored_mac + tlv_blob)
    pulled_frames = 0
    final_tag_seen = False
    eos_trailer_seen = False
    eos_expected_size = 0
    eos_expected_hash = b""

    if is_enc:
        if not password:
            raise SharkUserError("Password required to decrypt this encrypted ESK archive.")
        crypto_prefix = in_stream.read(40)
        if len(crypto_prefix) != 40:
            raise SharkUserError("Truncated ESK encryption header.")
        hdr_bytes += 40
        aead_key = _derive_aead_key(password, crypto_prefix[:16])
        _aead_init_pull(aead_state, crypto_prefix[16:40], aead_key)
        num_chunks = -1
    elif is_streaming:
        num_chunks = -1
    elif is_multi:
        cnt_raw = in_stream.read(4)
        if len(cnt_raw) != 4:
            raise SharkUserError("Truncated ESK multi-chunk count.")
        (num_chunks,) = struct.unpack(">I", cnt_raw)
    else:
        num_chunks = 1

    def _validate_and_unpack_frame(fh_bytes: bytes, pay_bytes: bytes | None) -> tuple[int, int, bytes] | None:
        nonlocal eos_trailer_seen, eos_expected_size, eos_expected_hash
        c_id, c_orig, c_comp = struct.unpack(">BII", fh_bytes)
        if c_orig > MAX_SAFE_CHUNK_SIZE or c_comp > MAX_SAFE_CHUNK_SIZE:
            raise SharkUserError("Corrupted ESK chunk frame bounds.")
        if pay_bytes is None:
            pay_bytes = in_stream.read(c_comp)
            if len(pay_bytes) != c_comp:
                raise SharkUserError("Truncated ESK chunk payload.")
        if c_id == CODEC_CONTROL_PROBE:
            if pulled_frames > 1:
                raise SharkUserError("RFC Section 5 violation: Codec ID 0xFE probe only allowed at frame index 0.")
            return None
        if c_id == CODEC_CONTROL_EOS:
            if c_orig != 0 or c_comp != 72 or len(pay_bytes) != 72:
                raise SharkUserError("Malformed ESK 0xFF End-of-Stream Trailer Frame.")
            (eos_expected_size,) = struct.unpack(">Q", pay_bytes[:8])
            eos_expected_hash = pay_bytes[8:72]
            eos_trailer_seen = True
            return None
        if not is_legacy_elp8 and (c_orig < 1 or c_comp < 1):
            raise SharkUserError("RFC Section 4.2 violation: data frame cannot have zero length.")
        if c_id == CODEC_RAW_BYPASS and not pay_bytes.startswith(b"SP20") and c_comp != c_orig:
            raise SharkUserError("RFC Section 4.1 violation: Raw Bypass (0x00) size mismatch.")
        return c_id, c_orig, pay_bytes

    def _read_next_frame() -> tuple[int, int, bytes] | None:
        nonlocal pulled_frames, final_tag_seen
        if eos_trailer_seen:
            return None
        if is_enc:
            if final_tag_seen:
                return None
            len_b = in_stream.read(4)
            if not len_b:
                raise SharkUserError("Truncated encrypted ESK stream (missing SHARK_TAG_FINAL frame).")
            if len(len_b) != 4:
                raise SharkUserError("Truncated encrypted ESK frame length.")
            (ct_len,) = struct.unpack(">I", len_b)
            if ct_len < 17 or ct_len > MAX_SAFE_CHUNK_SIZE + 65536:
                raise SharkUserError(f"Invalid encrypted ESK frame length: {ct_len}")
            ct = in_stream.read(ct_len)
            if len(ct) != ct_len:
                raise SharkUserError("Truncated encrypted ESK frame payload.")
            aad_now = header_aad if pulled_frames == 0 else None
            plain, f_tag = _aead_pull(aead_state, ct, aad_now)
            pulled_frames += 1
            if f_tag == VAULT_TAG_FINAL:
                final_tag_seen = True
            elif f_tag not in (VAULT_TAG_MESSAGE, VAULT_TAG_REKEY):
                raise SharkUserError(f"Unexpected AEAD stream frame tag: 0x{f_tag:02x}")
            if len(plain) == 0:
                return None
            if len(plain) < 9:
                raise SharkUserError("Truncated decrypted ESK chunk frame header.")
            c_id, c_orig, c_comp = struct.unpack(">BII", plain[:9])
            if (9 + c_comp) != len(plain):
                raise SharkUserError("Corrupted decrypted ESK chunk frame bounds.")
            return _validate_and_unpack_frame(plain[:9], plain[9 : 9 + c_comp])
        fh = in_stream.read(9)
        if not fh:
            return None
        if len(fh) != 9:
            raise SharkUserError("Truncated ESK chunk frame header.")
        pulled_frames += 1
        return _validate_and_unpack_frame(fh, None)

    def _chunk_needs_dict(c_id: int, pay: bytes) -> bool:
        if c_id == 0 or len(pay) < 6 or pay[:4] != b"SP20":
            return False
        raw_n_ops, col_id = pay[4], pay[5]
        if (raw_n_ops & 0x80) != 0:
            return True
        n_ops = raw_n_ops & 0x7F
        ezf_off = 6 + n_ops
        return (col_id == 2) and (len(pay) >= ezf_off + 5) and (pay[ezf_off : ezf_off + 4] == b"EZF2") and (pay[ezf_off + 4] == 21)

    global _ACTIVE_MEM_POOL

    hasher = hashlib.sha512()
    modes_used: dict[str, int] = {}
    written = 0
    idx = 0
    dict_buf = bytearray()
    max_dict_bytes = MAX_TRAILING_DICT_BYTES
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
        idx += 1
        if progress_cb is not None:
            progress_cb(idx, max(idx, num_chunks if num_chunks > 0 else idx), written, orig_len, c_name, "")

    try:
        if eff_w <= 1:
            prev_col = -1
            prev_ascii = -1
            while True:
                if num_chunks >= 0 and idx >= num_chunks:
                    break
                if cancel_event is not None and cancel_event.is_set():
                    raise SharkUserError("Extraction cancelled by user.")
                frm = _read_next_frame()
                if frm is None:
                    break
                c_id, c_orig, pay = frm
                needs_d = _chunk_needs_dict(c_id, pay)
                if not needs_d:
                    dict_buf.clear()
                d_snap = bytes(dict_buf) if (needs_d and dict_buf) else None
                ticket = mem_pool.acquire(1, c_orig, table_scale=16, chunk_idx=idx)
                try:
                    raw_c = decompress_chunk_autonomous_v2(c_id, pay, c_orig, dict_buf=d_snap)
                finally:
                    if ticket > 0:
                        mem_pool.release(1, ticket, chunk_idx=idx)
                has_sp20 = bool(len(pay) >= 6 and pay[:4] == b"SP20")
                cur_col = int(pay[5]) if has_sp20 else -1
                has_dict_bit = bool(has_sp20 and (pay[4] & 0x80))
                cur_ascii = _calc_ascii_permille_fast(raw_c) if len(raw_c) >= 16 else 0
                if c_id == 0 or len(raw_c) < 65536 or not has_dict_bit or (prev_col >= 0 and cur_col != prev_col) or (prev_ascii >= 0 and abs(cur_ascii - prev_ascii) > 250):
                    dict_buf.clear()
                if max_dict_bytes > 0 and c_id > 0 and len(raw_c) >= 65536 and cur_col in (1, 2, 6):
                    dict_buf.extend(raw_c)
                    if len(dict_buf) > max_dict_bytes:
                        del dict_buf[: len(dict_buf) - max_dict_bytes]
                prev_col = cur_col
                prev_ascii = cur_ascii
                del d_snap, pay
                _write_decoded(c_id, raw_c)
                del raw_c
        else:
            from concurrent.futures import FIRST_COMPLETED, wait

            with ProcessPoolExecutor(
                max_workers=eff_w,
                initializer=_init_worker_v2,
                initargs=(mem_pool.export_worker_handle(),),
            ) as pool:
                inflight: dict[int, object] = {}
                fut_to_gop: dict[object, int] = {}
                ready_gops: dict[int, list[tuple[int, bytes]]] = {}
                pending_frm: tuple[int, int, bytes] | None = None
                next_gop_id = 0
                next_wr_gop = 0
                next_rd_chunk = 0
                eof_hit = False

                def _read_next_gop() -> list[tuple[int, int, bytes]] | None:
                    nonlocal pending_frm, next_rd_chunk, eof_hit
                    if pending_frm is None:
                        if num_chunks >= 0 and next_rd_chunk >= num_chunks:
                            eof_hit = True
                            return None
                        pending_frm = _read_next_frame()
                        if pending_frm is None:
                            eof_hit = True
                            return None
                        next_rd_chunk += 1
                    gop: list[tuple[int, int, bytes]] = [pending_frm]
                    gop_raw_bytes = pending_frm[1]
                    pending_frm = None
                    while True:
                        if num_chunks >= 0 and next_rd_chunk >= num_chunks:
                            eof_hit = True
                            break
                        nxt = _read_next_frame()
                        if nxt is None:
                            eof_hit = True
                            break
                        next_rd_chunk += 1
                        if _chunk_needs_dict(nxt[0], nxt[2]):
                            gop_raw_bytes += nxt[1]
                            if len(gop) + 1 > MAX_GOP_CHUNKS or gop_raw_bytes > MAX_GOP_RAW_BYTES:
                                raise SharkUserError("ELP8 GOP packet exceeds safe memory limit.")
                            gop.append(nxt)
                        else:
                            pending_frm = nxt
                            break
                    return gop

                try:
                    while not eof_hit or pending_frm is not None or inflight or ready_gops:
                        while (not eof_hit or pending_frm is not None) and len(inflight) < eff_w and len(ready_gops) < eff_w * 2:
                            if cancel_event is not None and cancel_event.is_set():
                                raise SharkUserError("Extraction cancelled by user.")
                            gop_frames = _read_next_gop()
                            if not gop_frames:
                                break
                            fut = pool.submit(_worker_decode_gop, gop_frames)
                            inflight[next_gop_id] = fut
                            fut_to_gop[fut] = next_gop_id
                            next_gop_id += 1
                        if inflight:
                            done_futs, _ = wait(tuple(fut_to_gop.keys()), return_when=FIRST_COMPLETED)
                            for d_fut in done_futs:
                                gid = fut_to_gop.pop(d_fut)
                                inflight.pop(gid)
                                ready_gops[gid] = d_fut.result()
                            while next_wr_gop in ready_gops:
                                for w_cid, raw_c in ready_gops.pop(next_wr_gop):
                                    _write_decoded(w_cid, raw_c)
                                    del raw_c
                                next_wr_gop += 1
                finally:
                    for pending_fut in inflight.values():
                        pending_fut.cancel()
                    inflight.clear()
                    fut_to_gop.clear()
                    ready_gops.clear()
    finally:

        _ACTIVE_MEM_POOL = None
        dict_buf.clear()

    if is_enc and not final_tag_seen:
        raise SharkUserError("Truncated encrypted ESK archive (missing final AEAD tag).")
    if is_streaming and not eos_trailer_seen:
        raise SharkUserError("Truncated streaming ESK container (missing 0xFF End-of-Stream Trailer Frame).")
    if not is_legacy_elp8 and in_stream.read(1):
        raise SharkUserError("RFC Section 5/6.2 violation: unexpected trailing bytes after ESK stream termination.")

    exp_size = eos_expected_size if is_streaming else orig_len
    exp_hash = eos_expected_hash if is_streaming else anchor_hash
    if written != exp_size:
        raise SharkUserError(f"ESK decompressed byte count mismatch: expected {exp_size}, got {written}.")
    if hasher.digest() != exp_hash:
        raise SharkUserError("ESK SHA-512 integrity check failed after decompression.")
    return {
        "orig_len": exp_size, "comp_len": total_comp, "num_chunks": idx,
        "s0": compute_s0_sector(exp_hash), "workers": eff_w,
        "hdr_bytes": hdr_bytes, "encrypted": is_enc, "has_hmac": has_hmac,
        "modes": modes_used,
    }
