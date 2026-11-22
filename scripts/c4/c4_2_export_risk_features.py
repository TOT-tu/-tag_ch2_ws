#!/usr/bin/env python3
"""Export C4-2-B A/B corridor-risk features through the existing C++ core."""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "scripts/c4"), str(ROOT / "scripts/c2"),
                str(ROOT / "scripts/c3"), str(ROOT / "scripts/verification")]
from c1_problem_reader import c1
from c4_2_risk_source_preflight import (inventory, preflight, validate_output_path,
                                        validate_risk_configuration)
from build_reference_dataset import fsync_directory, rename_noreplace

TASK_ID = "TAG_CH2-C4-2-B"
PROTOCOL = "TAG_CH2_RISK_WORKER_V1"
CSV_FIELDS = ["schema_version", "problem_id", "reference_context_id", "reference_matrix_id",
              "risk_input_policy", "source_node_id", "target_node_id", "relation_identity",
              "occupancy_content_id", "costmap_content_id", "risk_configuration_id",
              "risk_implementation_sha", "corridor_half_width_m", "occupied_threshold",
              "corridor_cell_count", "occupied_cell_count", "unknown_cell_count",
              "occupied_ratio", "unknown_ratio", "valid_cost_sample_count",
              "cost_sample_coverage", "cost_exposure", "risk_score", "feature_status",
              "failure_reason"]
CORE_FILES = [
    "src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_risk_features.hpp",
    "src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_occupancy_features.hpp",
    "src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_cost_features.hpp",
    "src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_fast_corridor.hpp",
    "src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_grid_geometry.hpp",
    "src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_geometry.hpp",
    "src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_cost_model.hpp",
    "src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_types.hpp",
    "src/tag_ch2_path_refinement/src/tag_ch2_risk_features.cpp",
    "src/tag_ch2_path_refinement/src/tag_ch2_occupancy_features.cpp",
    "src/tag_ch2_path_refinement/src/tag_ch2_cost_features.cpp",
    "src/tag_ch2_path_refinement/src/tag_ch2_fast_corridor.cpp",
    "src/tag_ch2_path_refinement/src/tag_ch2_grid_geometry.cpp",
    "src/tag_ch2_path_refinement/src/tag_ch2_geometry.cpp",
    "src/tag_ch2_path_refinement/src/tag_ch2_cost_model.cpp",
]

def require(value: bool, message: str) -> None:
    if not value:
        raise ValueError(message)

def sha_bytes(value: bytes) -> str:
    return hashlib.sha256(value).hexdigest()

def finite_text(value: float) -> str:
    require(math.isfinite(float(value)), "NONFINITE_OUTPUT")
    return format(float(value), ".17g")

def risk_configuration(values: dict) -> tuple[dict, str]:
    checked = validate_risk_configuration(values)
    payload = {"schema": "tag_ch2_risk_configuration_v1",
               "corridor_half_width_m": float(checked["corridor_half_width_m"]),
               "occupied_threshold": checked["occupied_threshold"],
               "risk_weight_occupied": float(checked["risk_weight_occupied"]),
               "risk_weight_unknown": float(checked["risk_weight_unknown"]),
               "risk_weight_navigation_cost": float(checked["risk_weight_navigation_cost"])}
    return payload, c1.sha(c1.encoded(c1.canonical(payload)))

def verify_core(repo: Path, implementation_sha: str) -> dict[str, str]:
    require(len(implementation_sha) == 40 and all(c in "0123456789abcdef" for c in implementation_sha),
            "INVALID_RISK_IMPLEMENTATION_SHA")
    subprocess.run(["git", "-C", str(repo), "cat-file", "-e", implementation_sha + "^{commit}"], check=True)
    result = {}
    for name in CORE_FILES:
        current = (repo / name).read_bytes()
        committed = subprocess.check_output(["git", "-C", str(repo), "show", f"{implementation_sha}:{name}"])
        require(current == committed, "RISK_CORE_SOURCE_MISMATCH:" + name)
        result[name] = sha_bytes(current)
    return result

def geometry(binding: dict, kind: str) -> dict:
    return binding[kind + "_geometry"]

def make_request(path: Path, binding: dict, config: dict, relations: list[dict]) -> bytes:
    def geom(label: str, value: dict) -> str:
        return f"{label} {value['width']} {value['height']} {finite_text(value['resolution'])} " \
               f"{finite_text(value['origin_x'])} {finite_text(value['origin_y'])} {finite_text(value['origin_yaw'])}"
    lines = [PROTOCOL, geom("OCC", geometry(binding, "occupancy")),
             geom("COST", geometry(binding, "costmap")),
             "RISK " + " ".join((finite_text(config["corridor_half_width_m"]),
                                   str(config["occupied_threshold"]),
                                   finite_text(config["risk_weight_occupied"]),
                                   finite_text(config["risk_weight_unknown"]),
                                   finite_text(config["risk_weight_navigation_cost"]))),
             f"EDGE_COUNT {len(relations)}"]
    for row in relations:
        lines.append("EDGE {} {} {} {} {} {}".format(
            row["source_node_id"], row["target_node_id"],
            finite_text(row["requested_start"]["x"]), finite_text(row["requested_start"]["y"]),
            finite_text(row["requested_goal"]["x"]), finite_text(row["requested_goal"]["y"])))
    data = ("\n".join(lines) + "\n").encode("ascii")
    path.write_bytes(data)
    return data

def optional(value: str) -> str | None:
    if value == "-": return None
    number = float(value); require(math.isfinite(number), "NONFINITE_WORKER_OUTPUT")
    return finite_text(number)

def run_worker(worker: Path, request: Path, binding: dict, relations: list[dict]) -> tuple[list[dict], str]:
    completed = subprocess.run([str(worker), str(request), binding["occupancy_source"],
                                binding["costmap_source"]], text=True, capture_output=True)
    require(completed.returncode == 0, "WORKER_FAILED:" + completed.stderr.strip())
    lines = completed.stdout.splitlines(); require(lines and lines[0] == "TAG_CH2_RISK_RESULT_V1", "BAD_WORKER_HEADER")
    require(len(lines) == len(relations) + 1, "WORKER_RESULT_COUNT_MISMATCH")
    output = []
    for expected, line in zip(relations, lines[1:]):
        fields = line.split(); require(len(fields) == 15 and fields[0] == "RESULT", "BAD_WORKER_RESULT")
        source, target = int(fields[1]), int(fields[2])
        require((source, target) == (expected["source_node_id"], expected["target_node_id"]), "WORKER_EDGE_ORDER_MISMATCH")
        status = fields[3]; require(status in {"VALID", "TRUNCATED", "EMPTY_CORRIDOR", "NO_VALID_COST"}, "BAD_FEATURE_STATUS")
        row = {"source_node_id": source, "target_node_id": target, "feature_status": status,
               "corridor_cell_count": int(fields[4]), "occupied_cell_count": int(fields[5]),
               "unknown_cell_count": int(fields[6]), "occupied_ratio": optional(fields[7]),
               "unknown_ratio": optional(fields[8]), "valid_cost_sample_count": int(fields[9]),
               "cost_sample_coverage": optional(fields[10]), "cost_exposure": optional(fields[11]),
               "risk_score": optional(fields[12]), "corridor_cell_indices": [] if fields[13] == "-" else [int(v) for v in fields[13].split(",")],
               "failure_reason": "" if fields[14] == "-" else fields[14]}
        if status == "VALID": require(all(row[k] is not None for k in ("occupied_ratio", "unknown_ratio", "cost_sample_coverage", "cost_exposure", "risk_score")), "INCOMPLETE_VALID_FEATURE")
        else: require(row["failure_reason"], "MISSING_FAILURE_REASON")
        output.append(row)
    return output, completed.stdout

def write_csv(path: Path, rows: list[dict]) -> None:
    with path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=CSV_FIELDS, lineterminator="\n")
        writer.writeheader(); writer.writerows(rows)

def json_write(path: Path, value: object) -> None:
    path.write_text(json.dumps(value, indent=2, sort_keys=True, ensure_ascii=False, allow_nan=False) + "\n", encoding="utf-8")

def status_counts(rows: list[dict]) -> dict[str, int]:
    return {status: sum(row["feature_status"] == status for row in rows)
            for status in ("VALID", "TRUNCATED", "EMPTY_CORRIDOR", "NO_VALID_COST")}

def main(argv=None) -> int:
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("problem", "context", "dataset", "qualification", "output", "algorithm-repo", "worker"):
        p.add_argument("--" + name, required=True, type=Path)
    for name in ("problem-id", "reference-context-id", "reference-matrix-id", "batch-id"):
        p.add_argument("--" + name, required=True)
    p.add_argument("--risk-implementation-sha", required=True)
    p.add_argument("--full-evidence-root", type=Path); p.add_argument("--probe", type=Path)
    p.add_argument("--build-command", required=True)
    args = p.parse_args(argv)
    protected = (args.problem, args.context, args.dataset, args.qualification)
    target = validate_output_path(args.output, protected)
    pf = preflight(args)
    require(pf["status"] == "PASS", "SOURCE_PREFLIGHT_FAILED")
    config, config_id = risk_configuration(pf["risk_configuration"])
    core_sources = verify_core(args.algorithm_repo, args.risk_implementation_sha)
    require(args.worker.is_file(), "WORKER_UNAVAILABLE")
    worker_sha = sha_bytes(args.worker.read_bytes())
    parent = target.parent.resolve(); parent.mkdir(parents=True, exist_ok=True)
    stage = Path(tempfile.mkdtemp(prefix=".c4_2_b_", dir=parent))
    try:
        relations = pf["directed_relation_bindings"]
        all_rows, diagnostics, request_meta = {}, {}, {}
        for label, filename in (("risk_A", "risk_features_A.csv"), ("risk_B", "risk_features_B.csv")):
            binding = pf[label]
            request = stage / f"worker_request_{label[-1]}.txt"
            request_bytes = make_request(request, binding, config, relations)
            computed, stdout = run_worker(args.worker.resolve(), request, binding, relations)
            rows = []
            for relation, result in zip(relations, computed):
                rows.append({"schema_version": 1, "problem_id": pf["problem_id"],
                    "reference_context_id": pf["reference_context_id"], "reference_matrix_id": pf["reference_matrix_id"],
                    "risk_input_policy": binding["policy"], "source_node_id": result["source_node_id"],
                    "target_node_id": result["target_node_id"], "relation_identity": relation["relation_identity"],
                    "occupancy_content_id": binding["occupancy_content_id"], "costmap_content_id": binding["costmap_content_id"],
                    "risk_configuration_id": config_id, "risk_implementation_sha": args.risk_implementation_sha,
                    "corridor_half_width_m": finite_text(config["corridor_half_width_m"]),
                    "occupied_threshold": config["occupied_threshold"], "corridor_cell_count": result["corridor_cell_count"],
                    "occupied_cell_count": result["occupied_cell_count"], "unknown_cell_count": result["unknown_cell_count"],
                    "occupied_ratio": result["occupied_ratio"] or "", "unknown_ratio": result["unknown_ratio"] or "",
                    "valid_cost_sample_count": result["valid_cost_sample_count"],
                    "cost_sample_coverage": result["cost_sample_coverage"] or "", "cost_exposure": result["cost_exposure"] or "",
                    "risk_score": result["risk_score"] or "", "feature_status": result["feature_status"],
                    "failure_reason": result["failure_reason"]})
            write_csv(stage / filename, rows); all_rows[label] = rows
            diagnostics[label] = [{"source_node_id": x["source_node_id"], "target_node_id": x["target_node_id"],
                                   "corridor_cell_indices_sha256": sha_bytes(",".join(map(str, x["corridor_cell_indices"])).encode()),
                                   **{k: x[k] for k in ("valid_cost_sample_count", "occupied_ratio", "unknown_ratio", "cost_sample_coverage", "cost_exposure", "risk_score", "feature_status")}}
                                  for x in computed]
            request_meta[label] = {"sha256": sha_bytes(request_bytes), "protocol": PROTOCOL,
                                   "uses_requested_endpoints": True, "uses_reference_cost": False,
                                   "uses_planned_path": False, "worker_stdout_sha256": sha_bytes(stdout.encode())}
            request.unlink()
        post_export_inventory = {str(path.resolve()): inventory(path) for path in protected}
        require(post_export_inventory == pf["source_integrity"]["before"],
                "SOURCE_CHANGED_DURING_EXPORT")
        csv_hashes = {name: sha_bytes((stage / name).read_bytes()) for name in ("risk_features_A.csv", "risk_features_B.csv")}
        manifest = {"schema_version": 1, "task_id": TASK_ID, "problem_id": pf["problem_id"],
            "reference_context_id": pf["reference_context_id"], "reference_matrix_id": pf["reference_matrix_id"],
            "candidate_count": pf["candidate_count"], "planning_horizon": pf["planning_horizon"],
            "legal_relation_count": pf["legal_relation_count"], "risk_configuration_id": config_id,
            "risk_configuration_payload": config, "risk_implementation_sha": args.risk_implementation_sha,
            "risk_core_source_sha256": core_sources, "worker_executable_sha256": worker_sha,
            "worker_protocol": PROTOCOL, "worker_build_command": args.build_command,
            "source_preflight_status": pf["status"], "l3_recheck_level": pf["l3_qualification"]["l3_recheck_level"],
            "full_evidence_status": pf["l3_qualification"]["full_evidence_status"],
            "risk_A": {"policy": pf["risk_A"]["policy"], "occupancy_content_id": pf["risk_A"]["occupancy_content_id"],
                       "costmap_content_id": pf["risk_A"]["costmap_content_id"], "feature_file_sha256": csv_hashes["risk_features_A.csv"],
                       "row_count": len(all_rows["risk_A"]), "status_counts": status_counts(all_rows["risk_A"])},
            "risk_B": {"policy": pf["risk_B"]["policy"], "occupancy_content_id": pf["risk_B"]["occupancy_content_id"],
                       "costmap_content_id": pf["risk_B"]["costmap_content_id"], "feature_file_sha256": csv_hashes["risk_features_B.csv"],
                       "row_count": len(all_rows["risk_B"]), "status_counts": status_counts(all_rows["risk_B"])},
            "source_integrity": {"status": "PASS", "before": pf["source_integrity"]["before"],
                                 "after": post_export_inventory}, "export_validation_status": "PASS",
            "risk_ready_A": "NOT_GRANTED", "risk_ready_B": "NOT_GRANTED"}
        summary = {"schema": "tag_ch2_c4_2_b_export_validation_v1", "status": "PASS",
                   "row_counts": {k: len(v) for k, v in all_rows.items()}, "request_contract": request_meta,
                   "relation_diagnostics": diagnostics, "csv_sha256": csv_hashes,
                   "source_unchanged": pf["source_integrity"]["before"] == post_export_inventory}
        json_write(stage / "risk_export_manifest.json", manifest)
        json_write(stage / "risk_export_validation_summary.json", summary)
        for path in stage.iterdir():
            with path.open("rb") as stream: os.fsync(stream.fileno())
        fsync_directory(stage); rename_noreplace(stage, target); fsync_directory(parent)
        print(json.dumps({"status": "PASS", "output": str(target), "risk_configuration_id": config_id}, sort_keys=True))
        return 0
    except Exception:
        if stage.exists(): shutil.rmtree(stage)
        raise

if __name__ == "__main__":
    try: raise SystemExit(main())
    except (ValueError, KeyError, OSError, subprocess.SubprocessError) as error:
        print(json.dumps({"status": "FAIL", "error": str(error)}, sort_keys=True), file=sys.stderr)
        raise SystemExit(1)
