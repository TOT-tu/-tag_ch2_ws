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
def validate(freeze, protocol_path, configuration_path=None):
    freeze=Path(freeze); protocol=selection.validate_protocol(Path(protocol_path))
    config=None
    if configuration_path:
        import c4_3_pilot_capture as capture
        config=capture.load_config(Path(configuration_path),Path(protocol_path))
    manifest=json.loads((freeze/"capture_records_manifest.json").read_text())
    files={n:sha(freeze/n) for n in ("capture_attempts.json","capture_records.csv","selection_result.json")}
    if files != manifest.get("files"): raise ValueError("FREEZE_FILE_HASH_MISMATCH")
    attempts=json.loads((freeze/"capture_attempts.json").read_text())
    if configuration_path and attempts.get("evidence_type") != "REAL_ROS_EVIDENCE": raise ValueError("REAL_EVIDENCE_TYPE_REQUIRED")
    planned={x["pilot_slot_id"] for x in protocol["identity_payload"]["episode_plan"]}
    actual={x.get("pilot_slot_id") for x in attempts.get("attempts",[])}
    if actual != planned: raise ValueError("NINE_SLOT_ACCOUNTING_INVALID")
    result=json.loads((freeze/"selection_result.json").read_text())
    if configuration_path and result.get("evidence_type") != "REAL_ROS_EVIDENCE": raise ValueError("SELECTION_EVIDENCE_TYPE_INVALID")
    if config and result.get("capture_configuration_id") != config["capture_configuration_id"]: raise ValueError("CONFIGURATION_BINDING_INVALID")
    records=result.get("records",[])
    recomputed=selection.select_problems(protocol, records)
    if recomputed != records: raise ValueError("SELECTION_RESULT_RECOMPUTE_MISMATCH")
    return {"status":"PASS","record_count":len(records),"selected_count":sum(r.get("selection_status")=="SELECTED_PRE_QUERY" for r in records),"manifest_sha256":sha(freeze/"capture_records_manifest.json"),"selection_sha256":sha(freeze/"selection_result.json"),"source_revalidation":"DISK_RELOADED"}
def main():
    ap=argparse.ArgumentParser();ap.add_argument("--freeze",type=Path,required=True);ap.add_argument("--protocol",type=Path,required=True);ap.add_argument("--configuration",type=Path);a=ap.parse_args(); print(json.dumps(validate(a.freeze,a.protocol,a.configuration),sort_keys=True))
if __name__=="__main__":
    try: main()
    except Exception as e: print(json.dumps({"status":"FAIL","error":str(e)})); raise SystemExit(1)
