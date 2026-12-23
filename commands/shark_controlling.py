# ==============================================================================
# FILE:         commands/shark_controlling.py
# AUTHOR:       Robin Heilos (McCalm) <mccalm@outlook.de>
# LICENSE:      GNU AGPLv3 (or Commercial Enterprise License — see LICENSE & NOTICE.md)
# PROJECT:      enshark (.elp8) — Deterministic Integer & Neural Compression Engine
# MODULE:       SOLL/IST Controlling Auditor & ENSH Ground-Truth Span Recorder
# VERSION:      v2.0.2-beta
# DATE:         2026-12-22 08:57
#
# DESCRIPTION:  Records exact byte intervals during ENSH bundling and compares
#               dominant SOLL content categories against v2.0.2 3D-Tetrahedron
#               Pyramid AI IST routing decisions (CORE_00 .. CORE_05).
# ==============================================================================

import os
import json
import time
import tempfile

def normalize_truth_category(fmt_key: str, rel_path: str = "") -> str:
    """Maps ground-truth file extension & format keys onto canonical semantic classes."""
    fk = (fmt_key or "").upper()
    ext = os.path.splitext(rel_path)[1].lower()
    if fk == "_RAW_MEDIA":
        return "RAW_MEDIA"
    if fk.startswith("CODE_") or ext in (".exe", ".dll", ".sys", ".pyd", ".so", ".dylib"):
        return "CODE_X86"
    if "FLOAT" in fk or "TENSOR" in fk or ext in (".onnx", ".safetensors", ".pt", ".pth", ".bin", ".npy"):
        return "FLOAT_TENSOR"
    if fk.startswith("WAV_") or fk.startswith("DDS_"):
        return "STRUCT_MEDIA"
    if "EZIP" in fk or "TEXT" in fk or "XML" in fk or "JSON" in fk or ext in (
        ".py", ".c", ".h", ".cu", ".txt", ".md", ".json", ".xml", ".yaml", ".yml", ".csv", ".ini", ".lng"
    ):
        return "TEXT_DOC"
    return "SOLID_DATA"

def normalize_detected_category(core_name: str, decision_tag: str = "", core_id: int = -1) -> str:
    """Maps v2.0.2 Pyramid AI routing output (CORE_00..CORE_05 + operators) onto semantic classes."""
    cn = (core_name or "").upper()
    dt = (decision_tag or "").upper()
    if core_id == 0 or "CORE_00" in cn or "RAW_BYPASS" in dt:
        return "RAW_MEDIA"
    if "E8E9" in dt or "XOR" in dt or core_id == 2 or "CORE_02" in cn:
        return "CODE_X86"
    if "FP32" in dt or "BITPLANE" in dt or "SIMPLEX" in dt or "TETRA" in dt or "HAAR" in dt or core_id == 3 or "CORE_03" in cn:
        return "FLOAT_TENSOR"
    if "HELIX" in dt or "NIBBLE" in dt or core_id == 4 or "CORE_04" in cn:
        return "STRUCT_MEDIA"
    if core_id == 1 or "CORE_01" in cn or "AFFINE" in dt or "MTF256" in dt:
        return "TEXT_DOC"
    return "SOLID_DATA"

class GroundTruthRecorder:
    """Records exact byte intervals during ENSH bundling and maps them onto final chunks."""

    def __init__(self, enabled: bool = True, debug_manifest: bool = False):
        self.enabled = bool(enabled)
        self.debug_manifest = bool(debug_manifest)
        self.spans: list[tuple[int, int, str, str]] = []

    def record_span(self, start_off: int, end_off: int, fmt_key: str, rel_path: str) -> None:
        if self.enabled and end_off > start_off:
            self.spans.append((int(start_off), int(end_off), str(fmt_key), str(rel_path)))

    def remap_with_b2(self, ref_records: list[tuple], header_prefix_bytes: int | None = None) -> None:
        """Maps original ENSH byte intervals onto the B2-compacted stream coordinates."""
        if not self.enabled or not self.spans or not ref_records:
            return
        hdr_off = int(header_prefix_bytes) if header_prefix_bytes is not None else (24 + len(ref_records) * 16)
        removed: list[tuple[int, int]] = []
        for rec in ref_records:
            if len(rec) >= 3:
                o_pos, r_len = int(rec[0]), int(rec[2])
                if r_len > 0:
                    removed.append((o_pos, o_pos + r_len))
        removed.sort()

        def _map_orig_pos(p: int) -> int:
            sub = 0
            for r_s, r_e in removed:
                if r_s >= p:
                    break
                sub += min(p, r_e) - r_s
            return hdr_off + max(0, p - sub)

        remapped: list[tuple[int, int, str, str]] = []
        for s_start, s_end, fmt_k, r_path in self.spans:
            ns = _map_orig_pos(s_start)
            ne = _map_orig_pos(s_end)
            if ne > ns:
                remapped.append((ns, ne, fmt_k, r_path))
        self.spans = remapped

    def build_chunk_metadata(self, chunk_plan: list[int]) -> list[dict]:
        """Computes dominant SOLL category and extension hint for every final chunk."""
        if not self.enabled or not chunk_plan:
            return []
        chunks_meta: list[dict] = []
        cursor = 0
        span_idx = 0
        n_spans = len(self.spans)

        for c_idx, c_len in enumerate(chunk_plan):
            c_start = cursor
            c_end = cursor + int(c_len)
            cursor = c_end
            cat_bytes: dict[str, int] = {}
            top_file = ""
            top_file_bytes = -1

            while span_idx < n_spans and self.spans[span_idx][1] <= c_start:
                span_idx += 1

            scan_i = span_idx
            while scan_i < n_spans and self.spans[scan_i][0] < c_end:
                s_start, s_end, fmt_k, r_path = self.spans[scan_i]
                ov_start = max(c_start, s_start)
                ov_end = min(c_end, s_end)
                ov = ov_end - ov_start
                if ov > 0:
                    sem = normalize_truth_category(fmt_k, r_path)
                    cat_bytes[sem] = cat_bytes.get(sem, 0) + ov
                    if ov > top_file_bytes:
                        top_file_bytes = ov
                        top_file = os.path.basename(r_path)
                scan_i += 1

            tot_mapped = sum(cat_bytes.values())
            unmapped = max(0, int(c_len) - tot_mapped)
            if unmapped > 0:
                cat_bytes["ENSH_META"] = cat_bytes.get("ENSH_META", 0) + unmapped

            if cat_bytes:
                dom_cat, dom_b = max(cat_bytes.items(), key=lambda kv: kv[1])
                dom_pct = round((dom_b * 100.0) / max(1, int(c_len)), 1)
                mix_str = ", ".join(
                    f"{k}:{round((v * 100.0) / max(1, int(c_len)), 1)}%"
                    for k, v in sorted(cat_bytes.items(), key=lambda kv: -kv[1])
                )
            else:
                dom_cat, dom_pct, mix_str = "SOLID_DATA", 100.0, "SOLID_DATA:100.0%"

            chunks_meta.append({
                "chunk_idx": c_idx,
                "start_off": c_start,
                "end_off": c_end,
                "bytes": int(c_len),
                "soll_category": dom_cat,
                "soll_dominance_pct": dom_pct,
                "soll_mix": mix_str,
                "top_file": top_file or "ENSH_CATALOG",
            })
        return chunks_meta

    def build_chunk_hints(self, chunk_plan: list[int]) -> list[str]:
        """Returns lightweight optimistic extension hints per chunk."""
        meta = self.build_chunk_metadata(chunk_plan)
        return [m["soll_category"] if m["soll_dominance_pct"] >= 60.0 else "" for m in meta]

    def finalize_manifest(self, chunk_plan: list[int], out_json_path: str | None = None) -> str | None:
        if not self.debug_manifest or not chunk_plan:
            return None
        chunks_meta = self.build_chunk_metadata(chunk_plan)
        if not out_json_path:
            fd, out_json_path = tempfile.mkstemp(prefix="shark_gt_", suffix=".json")
            os.close(fd)
        with open(out_json_path, "w", encoding="utf-8") as jf:
            json.dump({"chunks": chunks_meta}, jf, indent=2)
        return out_json_path

class ControllingAuditor:
    """Compares SOLL (Ground Truth) vs. IST (v2.0.2 3D-Tetrahedron Pyramid AI) per chunk."""

    def __init__(self, manifest_path: str | None = None, log_dir: str | None = None):
        self.soll_by_idx: dict[int, dict] = {}
        self.records: dict[int, dict] = {}
        self.log_path = os.path.join(log_dir, "shark_controlling.log") if log_dir else None
        if manifest_path and os.path.isfile(manifest_path):
            try:
                with open(manifest_path, "r", encoding="utf-8") as jf:
                    data = json.load(jf)
                for item in data.get("chunks", []):
                    self.soll_by_idx[int(item["chunk_idx"])] = item
            except (OSError, ValueError, KeyError):
                pass

    def evaluate_chunk(self, chunk_idx: int, ledger: dict) -> dict:
        soll = self.soll_by_idx.get(int(chunk_idx), {})
        soll_cat = soll.get("soll_category", "UNKNOWN")
        soll_mix = soll.get("soll_mix", "n/a")
        top_file = soll.get("top_file", "n/a")

        core_id = int(ledger.get("core_class_id", ledger.get("winner", -1)))
        core_name = str(ledger.get("core_name", ""))
        decision_tag = str(ledger.get("decision_tag", ledger.get("sub_mode", "")))
        orig_len = int(ledger.get("orig_bytes", ledger.get("orig_len", 0)))
        comp_len = int(ledger.get("comp_bytes", ledger.get("comp_len", 0)))
        conf_pm = int(ledger.get("confidence_pm", 0))
        ist_cat = normalize_detected_category(core_name, decision_tag, core_id)

        if soll_cat in ("UNKNOWN", "ENSH_META") or (soll_cat == "CODE_X86" and top_file.lower().endswith(".exe") and ist_cat == "RAW_MEDIA"):
            verdict = "INFO"
        elif soll_cat == ist_cat:
            verdict = "MATCH"
        elif soll_cat == "FLOAT_TENSOR" and ist_cat == "SOLID_DATA":
            verdict = "MISSED_TENSOR"
        elif soll_cat != "FLOAT_TENSOR" and ist_cat == "FLOAT_TENSOR":
            verdict = "FALSE_TENSOR"
        else:
            verdict = "DRIFT"

        rec = {
            "chunk_idx": int(chunk_idx),
            "orig_len": orig_len,
            "comp_len": comp_len,
            "core_id": core_id,
            "core_name": core_name,
            "decision_tag": decision_tag,
            "confidence_pm": conf_pm,
            "soll_cat": soll_cat,
            "soll_mix": soll_mix,
            "top_file": top_file,
            "ist_cat": ist_cat,
            "verdict": verdict,
        }
        self.records[int(chunk_idx)] = rec
        return rec

    def build_summary(self) -> dict:
        ordered = [self.records[k] for k in sorted(self.records)]
        gradable = [r for r in ordered if r["verdict"] != "INFO"]
        matches = [r for r in gradable if r["verdict"] == "MATCH"]
        drifts = [r for r in gradable if r["verdict"] != "MATCH"]
        acc_pct = (len(matches) * 100.0 / len(gradable)) if gradable else 100.0

        tot_o = max(1, len(ordered))
        s_cnt = sum(1 for r in ordered if r.get("core_id", 0) > 0)
        brain_line = (
            f"AI Brain Cortex -> S={s_cnt * 100.0 / tot_o:.1f}% | "
            f"{s_cnt}/{len(ordered)} Chunks"
        )

        drift_nums = ", ".join(f"#{d['chunk_idx'] + 1}" for d in drifts)
        summary_line = (
            f"SOLL/IST -> {len(matches)}/{len(gradable)} ({acc_pct:.1f}%)"
            + (f" | Drift: {drift_nums}" if drifts else " | 0 Drift")
        )

        if self.log_path and ordered:
            ts = time.strftime("%Y-%m-%d %H:%M:%S")
            lines = [
                "=" * 110,
                f"[{ts}] ENSHARK CONTROLLING AUDIT (SOLL vs. IST v2.0.2)",
                summary_line,
                brain_line,
                "-" * 110,
            ]
            for r in ordered:
                o_mb = r["orig_len"] / 1048576.0
                c_mb = r["comp_len"] / 1048576.0
                pct = (r["comp_len"] * 100.0) / max(1, r["orig_len"])
                lines.append(
                    f"Chunk#{r['chunk_idx'] + 1:02d} ({o_mb:6.2f}MiB -> {c_mb:6.2f}MiB, {pct:5.2f}%) | "
                    f"SOLL={r['soll_cat']:<12} [{r['top_file']}] ({r['soll_mix']}) | "
                    f"IST={r['ist_cat']:<12} [Tag={r['decision_tag']}, Conf={r['confidence_pm']}pm] -> {r['verdict']}"
                )
            lines.append("=" * 110)
            try:
                with open(self.log_path, "w", encoding="utf-8") as lf:
                    lf.write("\n".join(lines) + "\n")
            except OSError:
                pass

        return {
            "total": len(ordered),
            "gradable": len(gradable),
            "matches": len(matches),
            "accuracy_pct": round(acc_pct, 1),
            "drifts": [d["chunk_idx"] + 1 for d in drifts],
            "summary_line": summary_line,
            "log_path": self.log_path or "",
        }

