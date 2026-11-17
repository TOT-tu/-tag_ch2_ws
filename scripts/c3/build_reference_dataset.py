#!/usr/bin/env python3
"""Build a C2_SAMPLE_DERIVED dataset after strict offline validation.

The default output is a test/diagnostic artifact.  Formal C3 publishing is
explicitly disabled unless --formal is supplied by a later C3-3 task.
"""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "c2")); sys.path.insert(0, str(ROOT / "verification"))
from c1_problem_reader import c1
from reference_data import CSV_FIELDS, ValidationError, build_edges, load_inputs, matrix_identity, matrix_rows, write_edge_csv, write_csv, sha_bytes
from validate_c3_reference import validate_dataset


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--problem", type=Path, required=True)
    parser.add_argument("--context", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--formal", action="store_true", help="reserved for C3-3; rejected in C3-1")
    args = parser.parse_args()
    if args.formal:
        raise SystemExit("formal publishing is reserved for C3-3")
    try:
        inputs = load_inputs(args.problem, args.context, args.evidence)
        edges = build_edges(inputs)
        m = len(inputs["problem"].loaded["candidates"]["candidates"])
        matrix_id, identity = matrix_identity(edges, m, inputs["problem"].problem_id, inputs["summary"]["reference_context_id"])
        stage_parent = args.output.parent.resolve(); stage_parent.mkdir(parents=True, exist_ok=True)
        stage = Path(tempfile.mkdtemp(prefix=".c2_sample_", dir=stage_parent))
        try:
            write_edge_csv(stage / "edge_reference_costs.csv", edges)
            values, statuses = matrix_rows(edges, m)
            write_csv(stage / "reference_matrix.csv", values)
            write_csv(stage / "reference_status_matrix.csv", statuses)
            provenance = {"schema_version": 1, "dataset_status": "C2_SAMPLE_DERIVED",
                          "problem_id": inputs["problem"].problem_id,
                          "reference_context_id": inputs["summary"]["reference_context_id"],
                          "source_evidence_directory": str(Path(args.evidence).resolve()),
                          "selection_policy": "readonly-c2-3-adapter; no retry selection"}
            (stage / "provenance.json").write_bytes(c1.encoded(provenance) + b"\n")
            for path in (stage / "provenance.json",):
                with path.open("rb") as stream: os.fsync(stream.fileno())
            files = ["edge_reference_costs.csv", "reference_matrix.csv", "reference_status_matrix.csv", "provenance.json"]
            manifest = {"schema_version": 1, "dataset_status": "C2_SAMPLE_DERIVED",
                        "problem_id": inputs["problem"].problem_id,
                        "reference_context_id": inputs["summary"]["reference_context_id"],
                        "node_count": m + 1, "legal_relation_count": m * m,
                        "reference_matrix_id": matrix_id, "identity_payload": identity,
                        "file_sha256": {name: sha_bytes((stage / name).read_bytes()) for name in files},
                        "relation_accounting_complete": len(edges) == m * m,
                        "query_coverage_complete": all(row["selected_attempt_id"] for row in edges),
                        "all_reference_costs_valid": all(row["final_status"] == "SUCCESS" for row in edges)}
            (stage / "reference_manifest.json").write_bytes(c1.encoded(manifest) + b"\n")
            validation = {**validate_dataset(stage), "dataset_status": "C2_SAMPLE_DERIVED",
                          "l3_qualification": "NOT_GRANTED_IN_C3_1"}
            (stage / "validation_report.json").write_bytes(c1.encoded(validation) + b"\n")
            target = args.output.resolve()
            if target.exists():
                raise ValidationError(f"output exists; refusing overwrite: {target}")
            os.replace(stage, target)
            print(json.dumps(validation, sort_keys=True))
        finally:
            if stage.exists(): shutil.rmtree(stage)
        return 0
    except (ValidationError, ValueError, KeyError, OSError) as error:
        print(json.dumps({"status": "FAIL", "error": str(error)}, sort_keys=True))
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
