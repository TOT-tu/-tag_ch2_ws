#!/usr/bin/env python3
"""Independent structural and candidate-binding validator for an L3 package."""
from __future__ import annotations
import argparse, hashlib, json, re
from pathlib import Path
HEX64=re.compile(r"[0-9a-f]{64}\Z")
def digest(p): return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def validate_package(directory, dataset=None):
    d=Path(directory); q=json.loads((d/"l3_qualification.json").read_text()); e=json.loads((d/"evidence_index.json").read_text()); r=json.loads((d/"verification_report.json").read_text())
    if q.get("qualification_status")!="REFERENCE_DATA_VALID" or r.get("qualification_status")!="REFERENCE_DATA_VALID": raise ValueError("qualification status invalid")
    if q.get("evidence_index_sha256")!=digest(d/"evidence_index.json") or q.get("verification_report_sha256")!=digest(d/"verification_report.json"): raise ValueError("package hash mismatch")
    if q.get("reference_matrix_id")!=r.get("reference_matrix_id") or len(e.get("attempts",[]))!=4: raise ValueError("package identity/coverage invalid")
    for f,h in q.get("candidate_file_sha256",{}).items():
        if not HEX64.fullmatch(h): raise ValueError("invalid candidate SHA")
    if dataset:
        ds=Path(dataset)
        for f,h in q["candidate_file_sha256"].items():
            if digest(ds/f)!=h: raise ValueError("candidate binding mismatch: "+f)
    return {"status":"PASS","qualification_status":q["qualification_status"],"reference_matrix_id":q["reference_matrix_id"]}
def main():
    p=argparse.ArgumentParser(); p.add_argument("--directory",required=True,type=Path); p.add_argument("--dataset",type=Path); a=p.parse_args()
    try: print(json.dumps(validate_package(a.directory,a.dataset),sort_keys=True)); return 0
    except Exception as e: print(json.dumps({"status":"FAIL","error":str(e)},sort_keys=True)); return 1
if __name__=="__main__": raise SystemExit(main())
