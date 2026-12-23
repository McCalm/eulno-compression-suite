# ==============================================================================
# FILE:         commands/shark_memory.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     EULNO
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       Shared-Memory Global RAM Pool & Per-Core Gatekeeper
# VERSION:      v2.0.0-beta
# DATE:         2026-12-21 21:42
#
# DESCRIPTION:  Multiprocessing shared-memory budget manager, FIFO ticket core
#               gatekeeper, and live OS RAM guard (GlobalMemoryStatusEx / procfs)
#               enforcing deterministic O(1) memory bounds across workers.
# ==============================================================================

import os
import sys
import time
import ctypes
import multiprocessing as mp

from shark_config import (
    MEMORY_POLICY,
    CORE_RAM_PROFILES,
    EXTRACT_CORE_RAM_PROFILES,
    CORE_SCALE_BONUS_MB,
    get_mode_profile,
)
from shark_logger import SharkCentralLogger

_MB = 1024 * 1024
_GB = 1024 * 1024 * 1024
_MAX_CORE_SLOTS = 8


def query_process_working_set_bytes() -> int:
    """Reads exact physical RAM usage (WorkingSetSize / RSS) of this process from the OS kernel."""
    try:
        if sys.platform == "win32":
            class PROCESS_MEMORY_COUNTERS(ctypes.Structure):
                _fields_ = [
                    ("cb", ctypes.c_ulong),
                    ("PageFaultCount", ctypes.c_ulong),
                    ("PeakWorkingSetSize", ctypes.c_size_t),
                    ("WorkingSetSize", ctypes.c_size_t),
                    ("QuotaPeakPagedPoolUsage", ctypes.c_size_t),
                    ("QuotaPagedPoolUsage", ctypes.c_size_t),
                    ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t),
                    ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
                    ("PagefileUsage", ctypes.c_size_t),
                    ("PeakPagefileUsage", ctypes.c_size_t),
                ]
            pmc = PROCESS_MEMORY_COUNTERS(cb=ctypes.sizeof(PROCESS_MEMORY_COUNTERS))
            h_proc = ctypes.windll.kernel32.GetCurrentProcess()
            if ctypes.windll.psapi.GetProcessMemoryInfo(h_proc, ctypes.byref(pmc), pmc.cb):
                return int(pmc.WorkingSetSize)
        elif os.path.isfile("/proc/self/statm"):
            with open("/proc/self/statm", "r", encoding="utf-8") as sf:
                parts = sf.read().split()
                if len(parts) >= 2:
                    return int(parts[1]) * os.sysconf("SC_PAGE_SIZE")
    except Exception:
        pass
    return 0


def query_system_memory() -> dict:
    """Queries physical RAM and OS commit limit (including 16 GB simulation via SHARK_SIM_16GB=1)."""
    sim_16gb = os.environ.get("SHARK_SIM_16GB", "").strip() == "1"
    if sim_16gb:
        tot_phys = 16 * _GB
        avail_phys = 10 * _GB + 512 * _MB
        avail_commit = 11 * _GB
    else:
        tot_phys = 8 * _GB
        avail_phys = 4 * _GB
        avail_commit = 4 * _GB
        try:
            if sys.platform == "win32":
                class MEMORYSTATUSEX(ctypes.Structure):
                    _fields_ = [
                        ("dwLength", ctypes.c_ulong),
                        ("dwMemoryLoad", ctypes.c_ulong),
                        ("ullTotalPhys", ctypes.c_ulonglong),
                        ("ullAvailPhys", ctypes.c_ulonglong),
                        ("ullTotalPageFile", ctypes.c_ulonglong),
                        ("ullAvailPageFile", ctypes.c_ulonglong),
                        ("ullTotalVirtual", ctypes.c_ulonglong),
                        ("ullAvailVirtual", ctypes.c_ulonglong),
                        ("ullAvailExtendedVirtual", ctypes.c_ulonglong),
                    ]
                st = MEMORYSTATUSEX(dwLength=ctypes.sizeof(MEMORYSTATUSEX))
                if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(st)):
                    tot_phys = int(st.ullTotalPhys)
                    avail_phys = int(st.ullAvailPhys)
                    avail_commit = int(st.ullAvailPageFile)
            elif hasattr(os, "sysconf") and "SC_AVPHYS_PAGES" in os.sysconf_names:
                pg = os.sysconf("SC_PAGE_SIZE")
                avail_phys = int(os.sysconf("SC_AVPHYS_PAGES") * pg)
                tot_phys = int(os.sysconf("SC_PHYS_PAGES") * pg)
                avail_commit = avail_phys
        except Exception:
            pass

    effective_free = min(avail_phys, avail_commit)
    reserve_pct = max(5, min(50, int(MEMORY_POLICY["os_free_reserve_pct"])))
    os_reserve_bytes = (tot_phys * reserve_pct) // 100
    usable_budget = max(256 * _MB, effective_free - os_reserve_bytes)
    is_office_class = tot_phys <= (int(MEMORY_POLICY["office_16gb_threshold_gb"]) * _GB)

    return {
        "simulated_16gb": sim_16gb,
        "total_phys": tot_phys,
        "avail_phys": avail_phys,
        "avail_commit": avail_commit,
        "effective_free": effective_free,
        "os_reserve_pct": reserve_pct,
        "os_reserve_bytes": os_reserve_bytes,
        "usable_budget": usable_budget,
        "is_office_class": is_office_class,
    }


class SharedMemoryPool:
    """Cross-process O(1) shared-memory budget pool for ProcessPoolExecutor and single-core runs."""

    def __init__(self, phys_cores: int, log_dir: str | None = None, trace_path: str | None = None, shared_state: tuple | None = None, is_extract: bool = False):
        self.phys_cores = max(1, int(phys_cores))
        self.is_extract = bool(is_extract)
        resolved_dir = log_dir if log_dir is not None else (os.path.dirname(trace_path) if trace_path else None)
        self.log_dir = resolved_dir
        self._logger = SharkCentralLogger(log_dir=resolved_dir, reset_logs=(shared_state is None))
        self.runtime_log = self._logger.runtime_log
        self.memory_log = self._logger.memory_log
        self.sys_info = query_system_memory()
        self.budget_bytes = self.sys_info["usable_budget"]

        if shared_state is not None:
            self._cond, self._used_val, self._peak_val, self._waits_val, self._wait_ms_val, self._core_arr, self._live_bytes_val, self._q_next, self._q_serve = shared_state
        else:
            self._cond = mp.Condition(mp.Lock())
            self._used_val = mp.Value("q", 0, lock=False)
            self._peak_val = mp.Value("q", 0, lock=False)
            self._waits_val = mp.Value("i", 0, lock=False)
            self._wait_ms_val = mp.Value("q", 0, lock=False)
            self._core_arr = mp.Array("i", _MAX_CORE_SLOTS, lock=False)
            self._live_bytes_val = mp.Value("q", 0, lock=False)
            self._q_next = mp.Value("q", 0, lock=False)
            self._q_serve = mp.Value("q", 0, lock=False)
            mode_tag = "EXTRACT" if self.is_extract else "COMPRESS"
            self.log_sensor(
                "SYS",
                f"Mode={mode_tag} | Cores={self.phys_cores} | TotalRAM={self.sys_info['total_phys'] / _GB:.2f}GB | "
                f"AvailPhys={self.sys_info['avail_phys'] / _GB:.2f}GB | AvailCommit={self.sys_info['avail_commit'] / _GB:.2f}GB | "
                f"Budget={self.budget_bytes / _GB:.2f}GB (OS-Reserve {self.sys_info['os_reserve_pct']}%) | "
                f"Office16GB={self.sys_info['is_office_class']}",
            )

    def export_worker_handle(self) -> tuple:
        """Returns a picklable handle for child worker processes."""
        return (
            self.phys_cores,
            self.log_dir,
            self.is_extract,
            (self._cond, self._used_val, self._peak_val, self._waits_val, self._wait_ms_val, self._core_arr, self._live_bytes_val, self._q_next, self._q_serve),
        )

    def add_live_bytes(self, n_bytes: int) -> None:
        if n_bytes > 0:
            with self._cond:
                self._live_bytes_val.value += int(n_bytes)

    def get_live_bytes(self) -> int:
        with self._cond:
            return int(self._live_bytes_val.value)

    @classmethod
    def from_worker_handle(cls, handle: tuple) -> "SharedMemoryPool":
        if len(handle) == 4:
            phys_cores, log_dir, is_extract, shared_state = handle
            return cls(phys_cores=phys_cores, log_dir=log_dir, shared_state=shared_state, is_extract=is_extract)
        phys_cores, log_dir, shared_state = handle
        return cls(phys_cores=phys_cores, log_dir=log_dir, shared_state=shared_state)

    def log_sensor(self, tag: str, message: str) -> None:
        self._logger.log_sensor(tag, message)

    def estimate_core_bytes(self, core_id: int, chunk_bytes: int, table_scale: int = 16) -> int:
        tbl = EXTRACT_CORE_RAM_PROFILES if self.is_extract else CORE_RAM_PROFILES
        prof = tbl.get(core_id) or tbl.get(2) or next(iter(tbl.values()))
        bonus_map = CORE_SCALE_BONUS_MB.get(core_id)
        scale_bonus_mb = bonus_map.get(table_scale, 160 if core_id in (1, 5) else 40) if bonus_map else 0
        if self.is_extract:
            scale_bonus_mb //= 2
        return ((prof["base_mb"] + scale_bonus_mb) * _MB) + (prof["chunk_mult"] * max(0, chunk_bytes))

    def resolve_optimal_scale(self, mode: str, chunk_bytes: int, workers: int) -> int:
        """Returns the deterministic, RAM-independent rans_scale defined in shark_config.py."""
        if (mode or "").strip().lower() == "extract":
            return 1
        return int(get_mode_profile(mode).get("rans_scale", 16))

    def max_cores_for_core(self, core_id: int, req_bytes: int = 0) -> int:
        tbl = EXTRACT_CORE_RAM_PROFILES if self.is_extract else CORE_RAM_PROFILES
        prof = tbl.get(core_id) or tbl.get(2) or next(iter(tbl.values()))
        if req_bytes <= 0:
            req_bytes = self.estimate_core_bytes(core_id, 64 * _MB, table_scale=16)
        ram_slots = self.budget_bytes // max(_MB, req_bytes)
        if ram_slots <= 0:
            return 0
        cap = min(self.phys_cores, int(ram_slots))
        if "max_parallel" in prof:
            cap = min(cap, int(prof["max_parallel"]))
        return max(1, cap)

    def _active_cores_locked(self) -> int:
        tot = 0
        for i in range(_MAX_CORE_SLOTS):
            tot += self._core_arr[i]
        return tot

    def acquire(self, core_id: int, chunk_bytes: int, table_scale: int = 16, chunk_idx: int = -1) -> int:
        slot = core_id if 0 <= core_id < _MAX_CORE_SLOTS else 5
        req_bytes = self.estimate_core_bytes(core_id, chunk_bytes, table_scale)
        max_c_cores = self.max_cores_for_core(core_id, req_bytes)
        if max_c_cores <= 0:
            self.log_sensor("GUARD", f"Blocked CORE_{core_id:02d} Chunk#{chunk_idx} (max_cores=0 on current profile)")
            return 0
        if req_bytes > self.budget_bytes:
            self.log_sensor(
                "GUARD",
                f"Denied CORE_{core_id:02d} Chunk#{chunk_idx}: req={req_bytes / _MB:.0f}MB > budget={self.budget_bytes / _MB:.0f}MB",
            )
            return 0

        t_wait0 = time.perf_counter()
        waited = False
        deadline = t_wait0 + float(MEMORY_POLICY["acquire_timeout_sec"])
        with self._cond:
            my_turn = self._q_next.value
            self._q_next.value = my_turn + 1
            while True:
                live_sys = query_system_memory()
                self.sys_info = live_sys
                os_floor = (live_sys["total_phys"] * int(MEMORY_POLICY.get("os_free_reserve_pct", 15))) // 100
                live_safe_headroom = live_sys["avail_phys"] - os_floor
                c_active = self._core_arr[slot]
                tot_active = self._active_cores_locked()
                if (
                    my_turn == self._q_serve.value
                    and c_active < max_c_cores
                    and tot_active < self.phys_cores
                    and (self._used_val.value + req_bytes) <= self.budget_bytes
                    and (tot_active == 0 or live_safe_headroom >= req_bytes)
                ):
                    self._q_serve.value = my_turn + 1
                    tracked_bytes = req_bytes
                    self._used_val.value += tracked_bytes
                    if self._used_val.value > self._peak_val.value:
                        self._peak_val.value = self._used_val.value
                    self._core_arr[slot] = c_active + 1
                    if waited:
                        w_ms = int((time.perf_counter() - t_wait0) * 1000.0)
                        self._waits_val.value += 1
                        self._wait_ms_val.value += w_ms
                        self.log_sensor("POOL", f"Granted CORE_{core_id:02d} Chunk#{chunk_idx} after {w_ms}ms | {self._status_locked()}")
                    else:
                        self.log_sensor("POOL", f"Acquire CORE_{core_id:02d} (+{tracked_bytes / _MB:.0f}MB) Chunk#{chunk_idx} | {self._status_locked()}")
                    self._cond.notify_all()
                    return tracked_bytes

                rem = deadline - time.perf_counter()
                if rem <= 0.0:
                    if my_turn == self._q_serve.value:
                        self._q_serve.value = my_turn + 1
                        self._cond.notify_all()
                    self.log_sensor("GUARD", f"Timeout waiting for CORE_{core_id:02d} Chunk#{chunk_idx}")
                    return 0
                waited = True
                self._cond.wait(timeout=min(float(MEMORY_POLICY["poll_interval_sec"]), rem))

    def release(self, core_id: int, granted_bytes: int, chunk_idx: int = -1) -> None:
        if granted_bytes <= 0:
            return
        slot = core_id if 0 <= core_id < _MAX_CORE_SLOTS else 5
        with self._cond:
            self._used_val.value = max(0, self._used_val.value - granted_bytes)
            self._core_arr[slot] = max(0, self._core_arr[slot] - 1)
            self.log_sensor("POOL", f"Release CORE_{core_id:02d} (-{granted_bytes / _MB:.0f}MB) Chunk#{chunk_idx} | {self._status_locked()}")
            self._cond.notify_all()

    def _status_locked(self) -> str:
        live = query_system_memory()
        win_used_gb = max(0.0, (live["total_phys"] - live["avail_phys"]) / _GB)
        win_cap_gb = max(0.01, (live["total_phys"] - live["os_reserve_bytes"]) / _GB)
        pct = min(100, int((win_used_gb * 100.0) / win_cap_gb))
        act_cores = self._active_cores_locked()
        res_gb = live["os_reserve_bytes"] / _GB
        res_pct = live["os_reserve_pct"]
        return (
            f"{win_used_gb:.2f} / {win_cap_gb:.2f} GB ({pct}%) | "
            f"Cores: {act_cores}/{self.phys_cores} | OS-Reserve: {res_pct}% ({res_gb:.1f} GB)"
        )

    def format_status_line(self) -> str:
        with self._cond:
            return self._status_locked()

    def get_summary(self) -> dict:
        with self._cond:
            return {
                "peak_bytes": self._peak_val.value,
                "budget_bytes": self.budget_bytes,
                "waits": self._waits_val.value,
                "wait_ms": self._wait_ms_val.value,
            }
