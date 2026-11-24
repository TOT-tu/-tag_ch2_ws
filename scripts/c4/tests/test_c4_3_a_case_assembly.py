#!/usr/bin/env python3
"""A-T1..A-T6 tests for C4-3-A case assembly."""
from __future__ import annotations
import argparse, json, shutil, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[3]; sys.path.insert(0,str(ROOT/"scripts/c4"))
import c4_3_assemble_cases as asm

def require(v,m):
    if not v: raise AssertionError(m)

def main():
    p=argparse.ArgumentParser(); p.add_argument("--accepted-evidence",type=Path,required=True); p.add_argument("--m3-problem",type=Path,required=True); p.add_argument("--output",type=Path,required=True); a=p.parse_args()
    source=asm.verify_evidence(a.accepted_evidence); m3=asm.verify_m3(a.m3_problem); results={}
    reg={"environment_id":"bookstore-jazzy","episode_id":"episode-6105","capture_sequence":0}
    c1=asm.case_identity("bookstore-jazzy","episode-6105",0,source["problem"].problem_id)
    c2=asm.case_identity("bookstore-jazzy","episode-6105",0,source["problem"].problem_id)
    c3=asm.case_identity("bookstore-jazzy","episode-6105",1,source["problem"].problem_id)
    require(c1==c2 and c1!=c3,"identity determinism/change"); results["A-T1"]="PASS"
    with tempfile.TemporaryDirectory(prefix="tag_ch2_c4_3_a_") as td:
        t=Path(td)
        both=asm.assemble_registered_case(source,reg,t/"both")
        aonly=asm.assemble_registered_case(source,reg,t/"aonly",risk_b="C4_DIAGNOSTIC_ONLY")
        bonly=asm.assemble_registered_case(source,reg,t/"bonly",risk_a="C4_DIAGNOSTIC_ONLY")
        none=asm.assemble_registered_case(source,reg,t/"none",risk_a="C4_DIAGNOSTIC_ONLY",risk_b="C4_DIAGNOSTIC_ONLY")
        require((both/"cases"/c1/"A"/"experiment_input.json").is_file() and (both/"cases"/c1/"B"/"experiment_input.json").is_file(),"A-T2 A/B missing")
        x=json.loads((both/"cases"/c1/"A"/"experiment_input.json").read_text()); require(x["candidate_information_gains"]==[{"candidate_id":1,"information_gain":187},{"candidate_id":2,"information_gain":7}],"gain mismatch")
        require(x["heuristic_matrix_binding"]["row_count"]==4 and x["reference_matrix_binding"]["access_role"]=="EVALUATOR_ONLY" and x["dataset_admission_status"]=="NOT_GRANTED_PENDING_C4_4","binding contract")
        require((aonly/"cases"/c1/"A"/"experiment_input.json").is_file() and not (aonly/"cases"/c1/"B").exists(),"A-only control")
        require((bonly/"cases"/c1/"B"/"experiment_input.json").is_file() and not (bonly/"cases"/c1/"A").exists(),"B-only control")
        require(not (none/"cases"/c1/"A").exists() and not (none/"cases"/c1/"B").exists(),"none control")
        results["A-T2"]="PASS"; results["A-T3"]="PASS"
        tamper=json.loads(a.accepted_evidence.read_text()); tamper["risk_csv"]["risk_features_A.csv"]="0"*64; bad=t/"bad.json"; bad.write_text(json.dumps(tamper))
        try: asm.verify_evidence(bad)
        except ValueError: pass
        else: raise AssertionError("tampered risk evidence accepted")
        tamper=json.loads(a.accepted_evidence.read_text()); tamper["dataset"]["reference_matrix_id"]="0"*64; bad2=t/"bad2.json"; bad2.write_text(json.dumps(tamper))
        try: asm.verify_evidence(bad2)
        except ValueError: pass
        else: raise AssertionError("tampered matrix evidence accepted")
        results["A-T4"]="PASS"
        require(m3.problem_id=="5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126" and len(m3.loaded["candidates"]["candidates"])==3 and len(m3.loaded["relations"])==9,"M3 registration")
        results["A-T5"]="PASS"
        before=asm.inventory(source["problem_dir"])
        cli_out=t/"cli"; cp=subprocess.run([sys.executable,str(ROOT/"scripts/c4/c4_3_assemble_cases.py"),"--accepted-evidence",str(a.accepted_evidence),"--m3-problem",str(a.m3_problem),"--output",str(cli_out)],capture_output=True,text=True); require(cp.returncode==0,"CLI assembly failed")
        cp2=subprocess.run([sys.executable,str(ROOT/"scripts/c4/c4_3_assemble_cases.py"),"--accepted-evidence",str(a.accepted_evidence),"--m3-problem",str(a.m3_problem),"--output",str(cli_out)],capture_output=True,text=True); require(cp2.returncode!=0 and "OUTPUT_ALREADY_EXISTS" in cp2.stderr+cp2.stdout,"overwrite accepted")
        protected=t/"protected"; protected.mkdir()
        cp3=subprocess.run([sys.executable,str(ROOT/"scripts/c4/c4_3_assemble_cases.py"),"--accepted-evidence",str(a.accepted_evidence),"--m3-problem",str(a.m3_problem),"--output",str(source["problem_dir"] / "c4_3_forbidden")],capture_output=True,text=True); require(cp3.returncode!=0 and "OUTPUT_INSIDE_PROTECTED_SOURCE" in cp3.stderr+cp3.stdout,"protected output accepted")
        require(before==asm.inventory(source["problem_dir"]),"source changed")
        results["A-T6"]="PASS"
    result={"schema":"tag_ch2_c4_3_a_test_result_v1","task_id":"TAG_CH2-C4-3-A","status":"PASS","tests":results,"evidence_type":["STATIC_REVIEW","SYNTHETIC_TEST","HISTORICAL_REAL_DATA_OFFLINE_VALIDATION"],"historical_m2":{"candidate_count":2,"legal_relation_count":4,"reference_qualification":"C4_REFERENCE_COMPLETE","risk_A":"C4_RISK_READY_A","risk_B":"C4_RISK_READY_B","capture_metadata_status":"UNRESOLVED"},"historical_m3":{"candidate_count":3,"legal_relation_count":9,"reference_qualification":"NOT_GRANTED","exclusion_reason":"BLOCKED_GRAPH_SOURCE_IDENTITY"}}
    a.output.write_text(json.dumps(result,indent=2,sort_keys=True)+"\n"); print(json.dumps(result,sort_keys=True)); return 0
if __name__=="__main__":
    try: raise SystemExit(main())
    except Exception as e: print(json.dumps({"status":"FAIL","error":str(e)},sort_keys=True),file=sys.stderr); raise SystemExit(1)
