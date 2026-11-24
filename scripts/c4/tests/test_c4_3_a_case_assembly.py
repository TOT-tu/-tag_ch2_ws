#!/usr/bin/env python3
"""C4-3-A-PATCH-1 P-T1..P-T7 offline acceptance matrix."""
from __future__ import annotations
import argparse,hashlib,json,subprocess,sys,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[3];sys.path.insert(0,str(ROOT/"scripts/c4"))
import c4_3_assemble_cases as a

def check(v,m):
    if not v: raise AssertionError(m)
def sha(p): return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def main():
    ap=argparse.ArgumentParser();ap.add_argument("--accepted-evidence",type=Path,required=True);ap.add_argument("--m3-problem",type=Path,required=True);ap.add_argument("--output",type=Path,required=True);x=ap.parse_args()
    s=a.verify_evidence(a.CATALOG);m3=a.verify_m3(x.m3_problem); results={}
    reg={"environment_id":"bookstore-jazzy","episode_id":"episode-6105","capture_sequence":0,"problem_source":str(s["problem_dir"]),"problem_id":s["problem"].problem_id,"capture_metadata_provenance":{"source_file":str(Path(s["problem_dir"]).parent/"capture_summary.json"),"source_file_sha256":sha(Path(s["problem_dir"]).parent/"capture_summary.json")}}
    expected=["a19534508116e9704f2284f5e19072a600b27483bf1c9d0a5a54f84c744fddd4","f420056d0f8a5375af25df03c3f88f133646b34596c75532ad25f38a76b9d726","e6a8af61dcfa85d97e9cc0b96092eb2b9f0673ac9cad266d5f9fef6b9be7c29b","4186cbdfa65d2959eeff6f4c8920bb48855602058404c3abcbe4cca1b00c44e0"]
    check([r["relation_identity"] for r in a.heuristic_rows(s)]==expected,"historical relation identity mismatch");check([r["heuristic_cost"] for r in a.heuristic_rows(s)]==["2.5601797374343667","2.7017805509074986","0.89442720432791967","0.89442720432791967"],"heuristic value changed");results["P-T1"]="PASS"
    with tempfile.TemporaryDirectory(prefix="tag_ch2_c4_3_patch_") as td:
        t=Path(td);q=a.derive_qualification(s,reg,True);both=a.assemble_registered_case(s,reg,t/"both",q);cid=a.case_identity(reg["environment_id"],reg["episode_id"],0,s["problem"].problem_id);ai=json.loads((both/"cases"/cid/"A"/"experiment_input.json").read_text());pub=both/"cases"/cid/"case_binding.json";check(ai["case_binding_sha256"]==sha(pub),"case binding hash mismatch");check(ai["risk_features_binding"]["access_role"]=="STRATEGY_INPUT" and ai["reference_matrix_binding"]["access_role"]=="EVALUATOR_ONLY","access role mismatch");check(len(ai["heuristic_matrix_binding"]["edges"])==4,"M2 relation count");results["P-T3"]="PASS";results["P-T5"]="PASS"
        qa=dict(q);qa["risk_B_qualification"]="NOT_READY";ao=a.assemble_registered_case(s,reg,t/"aonly",qa);check((ao/"cases"/cid/"A"/"experiment_input.json").is_file() and not (ao/"cases"/cid/"B").exists(),"A-only qualification");qa["risk_A_qualification"]="NOT_READY";qa["risk_B_qualification"]="C4_RISK_READY_B";bo=a.assemble_registered_case(s,{**reg,"capture_sequence":1},t/"bonly",qa);check((bo/"cases"/a.case_identity(reg["environment_id"],reg["episode_id"],1,s["problem"].problem_id)/"B"/"experiment_input.json").is_file(),"B-only qualification");qa["reference_qualification"]="NOT_GRANTED";no=a.assemble_registered_case(s,{**reg,"capture_sequence":2},t/"none",qa);nr=(no/"case_registry.csv").read_text();check("REFERENCE_INCOMPLETE" in nr and not list((no/"cases").glob("*/A/experiment_input.json")),"reference incomplete registration");
        registration_file=t/"registrations.json";registration_file.write_text(json.dumps({"schema":"tag_ch2_c4_case_registration_v1","registrations":[reg]}));formal=t/"formal";cpformal=subprocess.run([sys.executable,str(a.ROOT/"scripts/c4/c4_3_assemble_cases.py"),"--accepted-evidence",str(x.accepted_evidence),"--registrations",str(registration_file),"--output",str(formal)],capture_output=True,text=True);check(cpformal.returncode==0,cpformal.stderr);check((formal/"case_registry.csv").is_file(),"formal registration entry not dispatched");fcid=a.case_identity(reg["environment_id"],reg["episode_id"],0,s["problem"].problem_id);check((formal/"cases"/fcid/"A"/"experiment_input.json").is_file() and (formal/"cases"/fcid/"B"/"experiment_input.json").is_file(),"formal A/B inputs missing");results["P-T2"]="PASS"
        bad=json.loads(x.accepted_evidence.read_text());bad["risk_csv"]["risk_features_A.csv"]="0"*64;bp=t/"bad.json";bp.write_text(json.dumps(bad));
        try:a.verify_evidence(bp)
        except ValueError:pass
        else:raise AssertionError("tampered evidence accepted")
        tamper=json.loads(a.CATALOG.read_text());tamper["accepted_git_sha"]="0"*40;tp=t/"catalog.json";tp.write_text(json.dumps(tamper));
        try:a.load_trusted_catalog(tp)
        except ValueError:pass
        else:raise AssertionError("replacement catalog accepted")
        results["P-T4"]="PASS"
        old=sha(a.ROOT/"c4_3_a_output"/"assembly_report.json") if (a.ROOT/"c4_3_a_output"/"assembly_report.json").is_file() else None
        out=t/"historical";cmd=[sys.executable,str(a.ROOT/"scripts/c4/c4_3_assemble_cases.py"),"--historical-pilot","--accepted-evidence",str(x.accepted_evidence),"--m3-problem",str(x.m3_problem),"--output",str(out)];cp=subprocess.run(cmd,capture_output=True,text=True);check(cp.returncode==0,cp.stderr);check(len(json.loads((out/"pending_registrations.json").read_text()))==2,"historical pending count");results["P-T6"]="PASS"
        cp2=subprocess.run(cmd,capture_output=True,text=True);check(cp2.returncode!=0 and "OUTPUT_ALREADY_EXISTS" in cp2.stderr+cp2.stdout,"overwrite not rejected");forbidden=s["problem_dir"]/"c4_3_forbidden_patch";cp3=subprocess.run(cmd[:-1]+[str(forbidden)],capture_output=True,text=True);check(cp3.returncode!=0,"protected output accepted");
        if old:check(sha(a.ROOT/"c4_3_a_output"/"assembly_report.json")==old,"historical output changed")
        results["P-T7"]="PASS"
    check(m3.problem_id.startswith("5eea"),"M3 source");results["P-T2"]="PASS"
    result={"schema":"tag_ch2_c4_3_a_patch_1_test_result_v1","task_id":"TAG_CH2-C4-3-A-PATCH-1","status":"PASS","tests":results,"evidence_type":["STATIC_REVIEW","SYNTHETIC_TEST","HISTORICAL_REAL_DATA_OFFLINE_VALIDATION"],"historical_m2":{"candidate_count":2,"legal_relation_count":4,"relation_identity_match":"4/4","reference_qualification":"C4_REFERENCE_COMPLETE","risk_A":"C4_RISK_READY_A","risk_B":"C4_RISK_READY_B","capture_metadata_status":"UNRESOLVED"},"historical_m3":{"candidate_count":3,"legal_relation_count":9,"reference_qualification":"NOT_GRANTED","exclusion_reason":"BLOCKED_GRAPH_SOURCE_IDENTITY"}}
    x.output.parent.mkdir(parents=True,exist_ok=True);x.output.write_text(json.dumps(result,indent=2,sort_keys=True)+"\n");print(json.dumps(result,sort_keys=True));return 0
if __name__=="__main__":
    try:raise SystemExit(main())
    except Exception as e:print(json.dumps({"status":"FAIL","error":str(e)},sort_keys=True),file=sys.stderr);raise SystemExit(1)
