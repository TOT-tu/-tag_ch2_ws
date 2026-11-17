#!/usr/bin/env python3
"""Strict offline validation for C3-1 reference evidence and datasets."""
from __future__ import annotations

import argparse
import csv
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "c3"))
from reference_data import (CSV_FIELDS, ValidationError, build_edges, expected_edges,
                            load_inputs, matrix_identity, matrix_rows, strict_json)


def validate_edges(rows: list[dict], problem_id: str, context_id: str, m: int) -> None:
    expected = expected_edges(m)
    seen = set()
    for row in rows:
        edge = (int(row["source_node_id"]), int(row["target_node_id"]))
        if edge in seen or edge not in expected: raise ValidationError(f"duplicate/illegal edge {edge}")
        seen.add(edge)
        if row["problem_id"] != problem_id or row["reference_context_id"] != context_id:
            raise ValidationError("edge identity binding mismatch")
        if row["final_status"] not in {"SUCCESS", "NO_VALID_PATH", "TIMEOUT", "ACTION_FAILED", "CANCELED", "INVALID_RESULT", "CLEANUP_UNCONFIRMED", "BASELINE_MISMATCH", "NOT_QUERIED"}:
            raise ValidationError(f"unknown final status {row['final_status']}")
        if row["final_status"] == "SUCCESS":
            if row["l2_query_validity"] != "L2_QUERY_VALID" or not row["reference_cost"]:
                raise ValidationError(f"successful edge lacks finite reference cost {edge}")
        elif row["reference_cost"]:
            raise ValidationError(f"failed edge has reference cost {edge}")
    if seen != expected: raise ValidationError("M² relation coverage mismatch")


def validate_dataset(dataset: Path) -> dict:
    manifest = strict_json(dataset / "reference_manifest.json")
    if manifest.get("schema_version") != 1: raise ValidationError("unsupported reference manifest schema")
    edge_path = dataset / "edge_reference_costs.csv"
    with edge_path.open(newline="", encoding="utf-8") as stream:
        reader = csv.DictReader(stream)
        if reader.fieldnames != CSV_FIELDS: raise ValidationError("edge CSV field order mismatch")
        rows = list(reader)
    m = int(manifest["node_count"]) - 1
    validate_edges(rows, manifest["problem_id"], manifest["reference_context_id"], m)
    matrix_id, identity = matrix_identity([
        {**row, "source_node_id": int(row["source_node_id"]), "target_node_id": int(row["target_node_id"]),
         "schema_version": int(row["schema_version"]), "reference_cost": float(row["reference_cost"]) if row["reference_cost"] else ""}
        for row in rows], m, manifest["problem_id"], manifest["reference_context_id"])
    if matrix_id != manifest["reference_matrix_id"] or identity != manifest["identity_payload"]:
        raise ValidationError("reference_matrix_id or identity payload mismatch")
    values, statuses = matrix_rows([
        {**row, "source_node_id": int(row["source_node_id"]), "target_node_id": int(row["target_node_id"]),
         "reference_cost": float(row["reference_cost"]) if row["reference_cost"] else ""}
        for row in rows], m)
    def read_csv(path):
        with path.open(newline="", encoding="utf-8") as stream: return list(csv.reader(stream))
    if read_csv(dataset / "reference_matrix.csv") != [[str(v) for v in row] for row in values]:
        raise ValidationError("reference matrix is not deterministic")
    if read_csv(dataset / "reference_status_matrix.csv") != [[str(v) for v in row] for row in statuses]:
        raise ValidationError("status matrix is not deterministic")
    return {"status": "PASS", "reference_matrix_id": matrix_id, "relation_count": len(rows),
            "all_reference_costs_valid": all(row["final_status"] == "SUCCESS" for row in rows)}


def main() -> int:
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="command", required=True)
    evidence = sub.add_parser("evidence")
    evidence.add_argument("--problem", type=Path, required=True)
    evidence.add_argument("--context", type=Path, required=True)
    evidence.add_argument("--evidence", type=Path, required=True)
    dataset = sub.add_parser("dataset")
    dataset.add_argument("--directory", type=Path, required=True)
    args = parser.parse_args()
    try:
        if args.command == "evidence":
            inputs = load_inputs(args.problem, args.context, args.evidence)
            edges = build_edges(inputs)
            print(json.dumps({"status": "PASS", "relation_count": len(edges),
                              "problem_id": inputs["problem"].problem_id,
                              "reference_context_id": inputs["summary"]["reference_context_id"]}, sort_keys=True))
        else:
            print(json.dumps(validate_dataset(args.directory), sort_keys=True))
        return 0
    except (ValidationError, ValueError, KeyError, OSError) as error:
        print(json.dumps({"status": "FAIL", "error": str(error)}, sort_keys=True))
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
