#!/usr/bin/env python3
"""Generic, evidence-bound C4-3 pilot capture preparation helpers.

The real bookstore capture remains a separately authorized operation.  This
module only validates protocol/configuration identity and publishes immutable
offline capture records for tests or for a future runner.
"""
from __future__ import annotations
import argparse,csv,hashlib,json,os,tempfile
from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[2]
sys.path[:0]=[str(ROOT/"scripts/c2"),str(ROOT/"scripts/c4")]
import c4_3_selection_protocol as selection
from c1_problem_reader import c1

def sha(path): return hashlib.sha256(Path(path).read_bytes()).hexdigest()
def save(path,value):
    Path(path).write_text(json.dumps(value,indent=2,sort_keys=True,allow_nan=False)+"\n",encoding="utf-8")
def config_id(config):
    payload={k:v for k,v in config.items() if k not in ("capture_configuration_id","provenance")}
    return c1.sha(c1.encoded(c1.canonical(payload)))
def load_config(path):
    d=json.loads(Path(path).read_text()); expected=config_id(d)
    if d.get("capture_configuration_id") != expected: raise ValueError("CAPTURE_CONFIGURATION_ID_INVALID")
    if d.get("selection_protocol_id") != selection.validate_protocol(ROOT/"TAG_CH2_C4_3_SELECTION_PROTOCOL_V1.json")["selection_protocol_id"]: raise ValueError("SELECTION_PROTOCOL_BINDING_INVALID")
    return d
def validate_slot(protocol,slot):
    entries={x["pilot_slot_id"]:x for x in protocol["identity_payload"]["episode_plan"]}
    if slot not in entries: raise ValueError("PILOT_SLOT_UNKNOWN")
    return entries[slot]
def build_records(protocol,records):
    validated=[]
    slot_episode={}; seen_episodes=set(); episode_keys={}
    for raw in records:
        r=selection.validate_capture_record(protocol,raw)
        slot=r["pilot_slot_id"]; episode=r["episode_id"]; key=(episode,r["capture_sequence"])
        if slot in slot_episode and slot_episode[slot] != episode: raise ValueError("PILOT_SLOT_EPISODE_CONFLICT")
        if key in episode_keys and episode_keys[key] != r["problem_id"]:
            raise ValueError("EPISODE_CAPTURE_SEQUENCE_CONFLICT")
        slot_episode[slot]=episode; seen_episodes.add(episode); episode_keys[key]=r["problem_id"]; validated.append(r)
    return selection.select_problems(protocol,validated)
def freeze_records(records,protocol,config,out):
    out=Path(out)
    if out.exists(): raise ValueError("OUTPUT_ALREADY_EXISTS")
    stage=Path(tempfile.mkdtemp(prefix="c4_3_capture_",dir=out.parent))
    try:
        attempts=[]
        for slot in protocol["identity_payload"]["episode_plan"]:
            found=[r for r in records if r["pilot_slot_id"]==slot["pilot_slot_id"]]
            attempts.append({"pilot_slot_id":slot["pilot_slot_id"],"target_candidate_count":slot["target_candidate_count"],"status":"NOT_RUN","records":found})
        save(stage/"capture_attempts.json",{"schema":"tag_ch2_c4_capture_attempts_v1","evidence_type":"SYNTHETIC_TEST_ONLY","attempts":attempts})
        fields=["pilot_slot_id","environment_id","episode_id","capture_sequence","problem_id","candidate_count","actual_effective_horizon","legal_relation_count","c1_valid","capture_metadata_status","selection_status","problem_manifest_sha256"]
        with (stage/"capture_records.csv").open("w",newline="",encoding="utf-8") as f:
            w=csv.DictWriter(f,fieldnames=fields,lineterminator="\n");w.writeheader();w.writerows([{k:r.get(k,"") for k in fields} for r in records])
        save(stage/"selection_result.json",{"schema":"tag_ch2_c4_selection_result_v1","evidence_type":"SYNTHETIC_TEST_ONLY","selection_protocol_id":protocol["selection_protocol_id"],"capture_configuration_id":config["capture_configuration_id"],"records":records})
        manifest={"schema":"tag_ch2_c4_capture_records_manifest_v1","evidence_type":"SYNTHETIC_TEST_ONLY","selection_protocol_id":protocol["selection_protocol_id"],"capture_configuration_id":config["capture_configuration_id"],"files":{n:sha(stage/n) for n in ("capture_attempts.json","capture_records.csv","selection_result.json")}}
        save(stage/"capture_records_manifest.json",manifest)
        for p in stage.rglob("*"):
            if p.is_file():
                with p.open("rb") as f: os.fsync(f.fileno())
        os.replace(stage,out)
    except Exception:
        import shutil; shutil.rmtree(stage,ignore_errors=True); raise
    return out
def main():
    ap=argparse.ArgumentParser();ap.add_argument("--protocol",type=Path,required=True);ap.add_argument("--configuration",type=Path,required=True);ap.add_argument("--records",type=Path);ap.add_argument("--output",type=Path,required=True);ap.add_argument("--real",action="store_true");a=ap.parse_args()
    if a.real: raise SystemExit("REAL_CAPTURE_NOT_AUTHORIZED_IN_PREPARATION")
    protocol=selection.validate_protocol(a.protocol);config=load_config(a.configuration)
    records=json.loads(a.records.read_text()) if a.records else []
    result=build_records(protocol,records); print(json.dumps({"status":"PASS","output":str(freeze_records(result,protocol,config,a.output))},sort_keys=True)); return 0
if __name__=="__main__":
    try: raise SystemExit(main())
    except Exception as e: print(json.dumps({"status":"FAIL","error":str(e)},sort_keys=True),file=sys.stderr); raise SystemExit(1)
