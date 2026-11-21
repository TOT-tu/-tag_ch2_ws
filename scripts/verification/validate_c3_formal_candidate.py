#!/usr/bin/env python3
"""Standalone structural validator for a C3-3-B candidate directory."""
from __future__ import annotations

import argparse
import csv
import json
import math
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "c3"))
from c3_formal_matrix_model import format_csv_value, serialize_matrix_csv
from reference_data import CSV_FIELDS, expected_edges, matrix_identity, matrix_rows, sha_bytes


class CandidateError(RuntimeError): pass


def fail(message: str) -> None: raise CandidateError(message)


def regular(path: Path) -> None:
    if path.is_symlink() or not path.is_file(): fail(f"missing/non-regular file: {path.name}")


def read_json(path: Path) -> dict:
    regular(path)
    try: value = json.loads(path.read_text())
    except json.JSONDecodeError as error: fail(f"invalid JSON {path.name}: {error}")
    if not isinstance(value, dict): fail(f"JSON object required: {path.name}")
    return value


def read_edge(path: Path, manifest: dict) -> list[dict]:
    regular(path)
    with path.open(newline="", encoding="utf-8") as stream: rows = list(csv.DictReader(stream))
    if not rows or rows[0].keys() != dict.fromkeys(CSV_FIELDS).keys(): fail("edge CSV field order mismatch")
    m = manifest["node_count"] - 1
    if len(rows) != m * m: fail("edge row count mismatch")
    expected = sorted(expected_edges(m)); typed_rows=[]
    float_fields = {"requested_start_x","requested_start_y","requested_start_yaw","requested_goal_x","requested_goal_y","requested_goal_yaw","target_information_gain","heuristic_cost","path_polyline_length_m","start_endpoint_deviation_m","goal_endpoint_deviation_m","refined_length_m","reference_cost"}
    for i,row in enumerate(rows):
        edge=(int(row["source_node_id"]),int(row["target_node_id"]))
        if edge != expected[i]: fail("edge ordering/coverage mismatch")
        if row["final_status"] != "SUCCESS" or row["l2_query_validity"] != "L2_QUERY_VALID": fail("formal candidate contains non-success edge")
        for field in float_fields:
            if not row[field] or not math.isfinite(float(row[field])): fail(f"invalid finite value {field}")
        typed=dict(row)
        for field in float_fields: typed[field]=float(row[field])
        for field in ("schema_version","source_node_id","target_node_id","path_point_count"):
            typed[field] = int(row[field])
        typed_rows.append(typed)
    return typed_rows


def validate(directory: Path) -> dict:
    directory=directory.resolve()
    files=("edge_reference_costs.csv","reference_matrix.csv","reference_status_matrix.csv","provenance.json","reference_manifest.json","validation_report.json")
    for name in files: regular(directory/name)
    manifest=read_json(directory/"reference_manifest.json")
    if manifest.get("schema_version") != 1 or manifest.get("dataset_status") != "FORMAL_C3_BATCH_PENDING_L3": fail("dataset status/schema invalid")
    if manifest.get("l3_qualification") != "NOT_GRANTED_PENDING_C3_3_C": fail("L3 status invalid")
    if manifest.get("relation_accounting_complete") is not True or manifest.get("query_coverage_complete") is not True or manifest.get("all_reference_costs_valid") is not True: fail("coverage flags invalid")
    hashes=manifest.get("file_sha256")
    official=("edge_reference_costs.csv","reference_matrix.csv","reference_status_matrix.csv","provenance.json")
    if not isinstance(hashes,dict) or set(hashes)!=set(official): fail("manifest hash set invalid")
    for name in official:
        if sha_bytes((directory/name).read_bytes()) != hashes[name]: fail(f"file hash mismatch: {name}")
    rows=read_edge(directory/"edge_reference_costs.csv",manifest)
    matrix_id,identity=matrix_identity(rows,manifest["node_count"]-1,manifest["problem_id"],manifest["reference_context_id"])
    if matrix_id != manifest.get("reference_matrix_id") or identity != manifest.get("identity_payload"): fail("matrix identity mismatch")
    values,statuses=matrix_rows(rows,manifest["node_count"]-1)
    def raw_csv(path):
        with path.open(newline="",encoding="utf-8") as s:return list(csv.reader(s))
    expected_values=[[format_csv_value("matrix_value",v) if isinstance(v,float) else str(v) for v in row] for row in values]
    expected_status=[[str(v) for v in row] for row in statuses]
    if raw_csv(directory/"reference_matrix.csv") != expected_values: fail("numeric matrix mismatch")
    if raw_csv(directory/"reference_status_matrix.csv") != expected_status: fail("status matrix mismatch")
    provenance=read_json(directory/"provenance.json")
    if provenance.get("dataset_status") != manifest["dataset_status"] or provenance.get("batch_id") != manifest.get("batch_id") or provenance.get("problem_id") != manifest.get("problem_id") or provenance.get("reference_context_id") != manifest.get("reference_context_id"): fail("provenance identity mismatch")
    attempts=provenance.get("attempts")
    if not isinstance(attempts,list) or len(attempts)!=len(rows): fail("provenance coverage mismatch")
    by_edge={(a.get("source_node_id"),a.get("target_node_id")):a for a in attempts}
    if set(by_edge)!=set((r["source_node_id"],r["target_node_id"]) for r in rows) or len(by_edge)!=len(rows): fail("provenance edge uniqueness mismatch")
    for row in rows:
        a=by_edge[(row["source_node_id"],row["target_node_id"])]
        if a.get("attempt_identity_kind") != "C3_IMMUTABLE_BATCH" or a.get("selected_attempt_id") != row["selected_attempt_id"] or not re.fullmatch(r"[0-9a-f]{64}",str(a.get("audit_sha256"))): fail("provenance attempt binding mismatch")
    report=read_json(directory/"validation_report.json")
    if report.get("structure_status") != "PASS" or report.get("builder_source_recomputation_status") != "PASS" or report.get("formal_candidate_published") is not True or report.get("l3_qualification") != "NOT_GRANTED_PENDING_C3_3_C" or report.get("reference_matrix_id") != matrix_id: fail("validation report mismatch")
    return {"status":"PASS","structure_status":"PASS","reference_matrix_id":matrix_id,"relation_count":len(rows),"l3_qualification":manifest["l3_qualification"]}


def main():
    parser=argparse.ArgumentParser(); parser.add_argument("--directory",type=Path,required=True); args=parser.parse_args()
    try: print(json.dumps(validate(args.directory),sort_keys=True)); return 0
    except (CandidateError,ValueError,KeyError,OSError) as error: print(json.dumps({"status":"FAIL","error":str(error)},sort_keys=True)); return 1


if __name__ == "__main__": raise SystemExit(main())
