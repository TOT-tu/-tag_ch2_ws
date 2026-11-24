#!/usr/bin/env python3
"""Independent disk-based validation for a C4-3 pilot freeze."""
from __future__ import annotations
import argparse, csv, hashlib, json
from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[2]
sys.path[:0]=[str(ROOT/"scripts/c2"),str(ROOT/"scripts/c4")]
import c4_3_selection_protocol as selection

def sha(p): return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def validate(freeze, protocol_path):
    freeze=Path(freeze); protocol=selection.validate_protocol(Path(protocol_path))
    manifest=json.loads((freeze/"capture_records_manifest.json").read_text())
    files={n:sha(freeze/n) for n in ("capture_attempts.json","capture_records.csv","selection_result.json")}
    if files != manifest.get("files"): raise ValueError("FREEZE_FILE_HASH_MISMATCH")
    result=json.loads((freeze/"selection_result.json").read_text())
    records=result.get("records",[])
    recomputed=selection.select_problems(protocol, records)
    if recomputed != records: raise ValueError("SELECTION_RESULT_RECOMPUTE_MISMATCH")
    return {"status":"PASS","record_count":len(records),"selected_count":sum(r.get("selection_status")=="SELECTED_PRE_QUERY" for r in records),"manifest_sha256":sha(freeze/"capture_records_manifest.json"),"selection_sha256":sha(freeze/"selection_result.json")}
def main():
    ap=argparse.ArgumentParser();ap.add_argument("--freeze",type=Path,required=True);ap.add_argument("--protocol",type=Path,required=True);a=ap.parse_args(); print(json.dumps(validate(a.freeze,a.protocol),sort_keys=True))
if __name__=="__main__":
    try: main()
    except Exception as e: print(json.dumps({"status":"FAIL","error":str(e)})); raise SystemExit(1)
