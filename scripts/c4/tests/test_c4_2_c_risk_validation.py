#!/usr/bin/env python3
"""C-T1..C-T7 acceptance tests for the independent C4-2-C validator."""
from __future__ import annotations
import argparse,csv,hashlib,json,shutil,subprocess,sys,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[3]; sys.path.insert(0,str(ROOT/"scripts/c4"))
import c4_2_validate_risk_export as validator
def require(v,m):
    if not v: raise AssertionError(m)
def sha(p): return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def command(a,export,output):
    return [sys.executable,str(ROOT/"scripts/c4/c4_2_validate_risk_export.py"),"--export",str(export),
      "--problem",str(a.problem),"--context",str(a.context),"--dataset",str(a.dataset),
      "--qualification",str(a.qualification),"--output",str(output),"--algorithm-repo",str(ROOT),
      "--worker",str(a.worker),"--reference-audit",str(a.reference_audit),"--problem-id",a.problem_id,
      "--reference-context-id",a.reference_context_id,"--reference-matrix-id",a.reference_matrix_id,
      "--batch-id",a.batch_id,"--full-evidence-root",str(a.full_evidence_root),"--probe",str(a.probe)]
def mutate_csv(directory,field,value,update_sha=True,policy="A"):
    path=directory/f"risk_features_{policy}.csv"
    with path.open(newline="",encoding="utf-8") as s: rows=list(csv.DictReader(s))
    rows[0][field]=value
    with path.open("w",newline="",encoding="utf-8") as s:
        w=csv.DictWriter(s,fieldnames=validator.FIELDS,lineterminator="\n"); w.writeheader(); w.writerows(rows)
    if update_sha:
        m=json.loads((directory/"risk_export_manifest.json").read_text()); m[f"risk_{policy}"]["feature_file_sha256"]=sha(path)
        (directory/"risk_export_manifest.json").write_text(json.dumps(m,indent=2,sort_keys=True)+"\n")
def main():
    p=argparse.ArgumentParser()
    for n in ("export","problem","context","dataset","qualification","worker","reference-audit","full-evidence-root","probe"):p.add_argument("--"+n,type=Path,required=True)
    for n in ("problem-id","reference-context-id","reference-matrix-id","batch-id"):p.add_argument("--"+n,required=True)
    a=p.parse_args(); matrix={}; before={x.name:sha(x) for x in a.export.iterdir() if x.is_file()}
    with tempfile.TemporaryDirectory(prefix="tag_ch2_c4_2_c_test_") as td:
      t=Path(td); official=t/"official_validation"
      cp=subprocess.run(command(a,a.export,official),text=True,capture_output=True)
      require(cp.returncode==0,cp.stderr); v=json.loads((official/"risk_validation_report.json").read_text())
      q=json.loads((official/"risk_qualification.json").read_text()); audit=json.loads((official/"risk_reference_audit.json").read_text())
      require(v["problem_id"]==a.problem_id and v["reference_context_id"]==a.reference_context_id and
              v["reference_matrix_id"]==a.reference_matrix_id and v["results"]["risk_A"]["row_count"]==4 and
              v["results"]["risk_B"]["row_count"]==4,"C-T1 identity")
      matrix["C-T1"]="PASS"
      maximum=v["maximum_errors"]
      require(all(0<=maximum[k]<=validator.TOL for k in ("occupied","unknown","coverage","risk")),"C-T2 errors")
      matrix["C-T2"]="PASS"
      for policy in ("risk_A","risk_B"):
        require(len(audit["results"][policy])==4 and all(x["fast_reference_set_match"] for x in audit["results"][policy]),"C-T3 audit")
      matrix["C-T3"]="PASS"

      cases=[("risk_score","0.9",False),("risk_score","0.9",True),("occupied_cell_count","1",True),
             ("cost_sample_coverage","0.5",True),("costmap_content_id","f"*64,True),
             ("relation_identity","e"*64,True)]
      for i,(field,value,update) in enumerate(cases):
        case=t/f"tamper_{i}"; shutil.copytree(a.export,case); mutate_csv(case,field,value,update)
        target=t/f"tamper_out_{i}"; result=subprocess.run(command(a,case,target),text=True,capture_output=True)
        require(result.returncode!=0 and not target.exists(),"tamper accepted:"+field)
      case=t/"tamper_b_source"; shutil.copytree(a.export,case)
      mutate_csv(case,"costmap_content_id","a"*64,True,"B")
      target=t/"tamper_b_source_out"; result=subprocess.run(command(a,case,target),text=True,capture_output=True)
      require(result.returncode!=0 and not target.exists(),"B source tamper accepted")
      case=t/"tamper_config"; shutil.copytree(a.export,case)
      m=json.loads((case/"risk_export_manifest.json").read_text()); m["risk_configuration_id"]="d"*64
      (case/"risk_export_manifest.json").write_text(json.dumps(m,indent=2,sort_keys=True)+"\n")
      target=t/"tamper_config_out"; result=subprocess.run(command(a,case,target),text=True,capture_output=True)
      require(result.returncode!=0 and not target.exists(),"manifest config tamper accepted")
      matrix["C-T4"]="PASS"

      qp=validator.qualify_policy
      require(qp(True,True,True,True,True,["VALID"],"A")=="C4_RISK_READY_A" and
              qp(True,True,True,True,True,["VALID"],"B")=="C4_RISK_READY_B","both ready")
      require(qp(True,True,True,True,True,["VALID"],"A")=="C4_RISK_READY_A" and
              qp(True,True,True,True,True,["NO_VALID_COST"],"B")=="C4_DIAGNOSTIC_ONLY","A-only")
      require(qp(True,True,True,True,True,["TRUNCATED"],"A")=="C4_DIAGNOSTIC_ONLY" and
              qp(True,True,True,True,True,["VALID"],"B")=="C4_RISK_READY_B","B-only")
      require(qp(False,True,True,True,True,["VALID"],"A")=="SOURCE_VALIDATION_FAILED" and
              qp(True,True,True,False,True,["VALID"],"B")=="NUMERIC_VALIDATION_FAILED","failure classes")
      matrix["C-T5"]="PASS"
      require(v["l3_recheck_level"]=="STRUCTURE_VERIFIED" and
              v["full_evidence_status"]=="FULL_EVIDENCE_RECHECK_NOT_PERFORMED" and
              q["reference_qualification_changed"] is False and q["c4_dataset_granted"] is False and
              q["risk_input_qualification_only"] is True,"C-T6 level protection")
      matrix["C-T6"]="PASS"
      repeated=subprocess.run(command(a,a.export,official),text=True,capture_output=True)
      require(repeated.returncode!=0,"overwrite accepted")
      after={x.name:sha(x) for x in a.export.iterdir() if x.is_file()}
      require(before==after,"source export changed")
      matrix["C-T7"]="PASS"
      print(json.dumps({"schema":"tag_ch2_c4_2_c_test_result_v1","task_id":"TAG_CH2-C4-2-C",
        "status":"PASS","tests":matrix,"maximum_errors":maximum,"risk_A_qualification":q["risk_A_qualification"],
        "risk_B_qualification":q["risk_B_qualification"],"evidence_type":"SYNTHETIC_TEST_AND_HISTORICAL_REAL_DATA_OFFLINE_VALIDATION"},sort_keys=True))
    return 0
if __name__=="__main__":raise SystemExit(main())
