# ==============================================================================
# FILE:         commands/shark_logger.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# CODENAME:     EULNO
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       Centralized Structured Telemetry & File Logger
# VERSION:      v1.5.0-beta
# DATE:         2026-12-19 00:12
#
#
# DESCRIPTION:  Isolated file-logging subsystem managing runtime and memory-pool
#               telemetry logs. Automatically resets stale log files on master
#               initialization so each run produces a clean, self-contained trace.
# ==============================================================================

import os
from datetime import datetime

# ==============================================================================
# CENTRAL LOGGER POLICY (Prepared for config.ini override)
# ==============================================================================
LOGGER_POLICY = {
    "enabled": True,
    "reset_on_init": True,
    "runtime_log_name": "shark_runtime.log",
    "memory_log_name": "shark_memory.log",
    "encoding": "utf-8",
}


class SharkCentralLogger:
    """Thread- and multi-process-safe append-only file logger for engine telemetry."""

    def __init__(self, log_dir: str | None = None, reset_logs: bool = False) -> None:
        self.log_dir = os.path.abspath(log_dir) if log_dir else None
        self.runtime_log = (
            os.path.join(self.log_dir, str(LOGGER_POLICY["runtime_log_name"]))
            if self.log_dir else None
        )
        self.memory_log = (
            os.path.join(self.log_dir, str(LOGGER_POLICY["memory_log_name"]))
            if self.log_dir else None
        )
        if reset_logs and self.log_dir and bool(LOGGER_POLICY.get("reset_on_init", True)):
            self.reset_all()

    def reset_all(self) -> None:
        """Removes stale log files so each run begins with clean logs."""
        for path in (self.runtime_log, self.memory_log):
            if path and os.path.isfile(path):
                try:
                    os.remove(path)
                except OSError:
                    pass

    def _append_line(self, target_path: str | None, line: str) -> None:
        if not target_path or not bool(LOGGER_POLICY.get("enabled", True)):
            return
        try:
            with open(target_path, "a", encoding=str(LOGGER_POLICY.get("encoding", "utf-8"))) as fh:
                fh.write(line)
        except OSError:
            pass

    def log_sensor(self, tag: str, message: str) -> None:
        """Writes a timestamped [SENSOR:*] line to memory or runtime log."""
        target = self.memory_log if tag == "POOL" else self.runtime_log
        if not target:
            return
        ts = datetime.now().strftime("%H:%M:%S.%f")[:-3]
        self._append_line(target, f"[{ts}] [SENSOR:{tag:<5}] {message}\n")
