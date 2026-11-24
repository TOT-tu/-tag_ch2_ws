#!/usr/bin/env python3
"""C4-3-A case registration, evidence binding and single-case assembly."""
from __future__ import annotations
import argparse, csv, hashlib, json, math, os, re, shutil, tempfile
from pathlib import Path
import sys
ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "scripts/c2"), str(ROOT / "scripts/c3"), str(ROOT / "scripts/c4"), str(ROOT / "scripts/verification")]
from c1_problem_reader import c1, plain, read_c1_problem
from c4_2_validate_risk_export import strict_json, FIELDS
from c4_2_risk_source_preflight import inventory
from reference_context import validate_context
from validate_c3_formal_candidate import validate as validate_candidate
from validate_c3_l3_qualification import validate_structure

HEX64 = re.compile(r"[0-9a-f]{64}\Z")
HEX40 = re.compile(r"[0-9a-f]{40}\Z")
REGISTRY_FIELDS = ["case_id","environment_id","episode_id","capture_sequence","problem_id","reference_context_id","reference_matrix_id","candidate_count","legal_relation_count","planning_horizon","reference_qualification","risk_A_status","risk_B_status","dataset_eligibility","exclusion_reason"]
ELIGIBILITY = {"C4_CASE_ASSEMBLY_READY","C4_DIAGNOSTIC_ONLY","C4_CASE_METADATA_PENDING"}

def require(value, message):
    if not value: raise ValueError(message)
def digest(path): return hashlib.sha256(Path(path).read_bytes()).hexdigest()
def sha_payload(value): return c1.sha(c1.encoded(c1.canonical(value)))
def save(path, value):
    path = Path(path); path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, indent=2, sort_keys=True, ensure_ascii=False, allow_nan=False)+"\n", encoding="utf-8")
def safe_file(path):
    p=Path(path); require(p.is_file() and not p.is_symlink(), "MISSING_OR_UNSAFE:"+str(p)); return p.resolve()
def file_binding(path): return {"path":str(Path(path).resolve()),"sha256":digest(path)}
def inside(path, root):
    try: Path(path).resolve().relative_to(Path(root).resolve()); return True
    except ValueError: return False

def case_identity(environment_id, episode_id, capture_sequence, problem_id):
    require(isinstance(environment_id,str) and environment_id, "ENVIRONMENT_ID_INVALID")
    require(isinstance(episode_id,str) and episode_id, "EPISODE_ID_INVALID")
    require(type(capture_sequence) is int and capture_sequence >= 0, "CAPTURE_SEQUENCE_INVALID")
    require(isinstance(problem_id,str) and HEX64.fullmatch(problem_id), "PROBLEM_ID_INVALID")
    return sha_payload({"schema":"tag_ch2_c4_case_v1","environment_id":environment_id,
      "episode_id":episode_id,"capture_sequence":capture_sequence,"problem_id":problem_id})

def read_csv_rows(path):
    with safe_file(path).open(newline="",encoding="utf-8") as stream:
        rows=list(csv.DictReader(stream))
    return rows

def verify_evidence(evidence_path, algorithm_repo=ROOT):
    ev = strict_json(evidence_path)
    for key in ("problem","context","dataset","qualification","risk_export","risk_validation"):
        require(key in ev and isinstance(ev[key],dict), "EVIDENCE_ENTRY_MISSING:"+key)
        require(Path(ev[key].get("path", "")).is_dir(), "EVIDENCE_DIRECTORY_MISSING:"+key)
    pdir=Path(ev["problem"]["path"]); problem=read_c1_problem(pdir)
    require(problem.problem_id==ev["problem"]["problem_id"],"PROBLEM_ID_BINDING_INVALID")
    pmanifest=strict_json(pdir/"problem_manifest.json")
    require({name:digest(pdir/name) for name in pmanifest["file_sha256"]}==pmanifest["file_sha256"],"PROBLEM_MANIFEST_HASH_INVALID")
    context=Path(ev["context"]["path"]); cmanifest=strict_json(context/"context_manifest.json")
    require(validate_context(context, pdir, controlled=True).get("status")=="PASS", "CONTEXT_VALIDATION_FAILED")
    require(cmanifest.get("reference_context_id")==ev["context"]["reference_context_id"],"CONTEXT_ID_INVALID")
    dataset=Path(ev["dataset"]["path"]); dmanifest=strict_json(dataset/"reference_manifest.json")
    require(validate_candidate(dataset).get("status")=="PASS","C3_DATASET_INVALID")
    require(dmanifest.get("reference_matrix_id")==ev["dataset"]["reference_matrix_id"],"MATRIX_ID_INVALID")
    qdir=Path(ev["qualification"]["path"])
    q,e,r=validate_structure(qdir,dataset)
    require(q.get("qualification_status")=="REFERENCE_DATA_VALID","L3_STATUS_INVALID")
    for name,expected in ev["qualification"]["files"].items(): require(digest(qdir/name)==expected,"L3_FILE_SHA_INVALID:"+name)
    require(ev["qualification"]["qualification_sha256"]==digest(qdir/"l3_qualification.json"),"L3_Q_SHA_INVALID")
    require(q["problem_id"]==problem.problem_id and q["reference_context_id"]==ev["context"]["reference_context_id"] and q["reference_matrix_id"]==dmanifest["reference_matrix_id"],"L3_IDENTITY_INVALID")
    export=Path(ev["risk_export"]["path"]); validation=Path(ev["risk_validation"]["path"])
    for name,expected in ev["risk_export"]["files"].items(): require(digest(export/name)==expected,"RISK_EXPORT_SHA_INVALID:"+name)
    for name,expected in ev["risk_validation"]["files"].items(): require(digest(validation/name)==expected,"RISK_VALIDATION_SHA_INVALID:"+name)
    vr=strict_json(validation/"risk_validation_report.json"); rq=strict_json(validation/"risk_qualification.json")
    require(vr.get("status")=="PASS" and rq.get("status")=="PASS","RISK_VALIDATION_STATUS_INVALID")
    require(vr["problem_id"]==problem.problem_id and vr["reference_context_id"]==ev["context"]["reference_context_id"] and vr["reference_matrix_id"]==dmanifest["reference_matrix_id"],"RISK_IDENTITY_INVALID")
    require(rq["risk_A_qualification"]=="C4_RISK_READY_A" and rq["risk_B_qualification"]=="C4_RISK_READY_B" and rq["risk_input_qualification_only"] is True,"RISK_QUALIFICATION_INVALID")
    require(rq["l3_recheck_level"]=="STRUCTURE_VERIFIED" and rq["full_evidence_status"]=="FULL_EVIDENCE_RECHECK_NOT_PERFORMED","RISK_L3_BOUNDARY_INVALID")
    for name,expected in ev["risk_csv"].items(): require(digest(export/name)==expected,"RISK_CSV_SHA_INVALID:"+name)
    em=strict_json(export/"risk_export_manifest.json")
    require(em.get("export_validation_status")=="PASS" and em.get("problem_id")==problem.problem_id and em.get("reference_context_id")==ev["context"]["reference_context_id"] and em.get("reference_matrix_id")==dmanifest["reference_matrix_id"],"RISK_MANIFEST_IDENTITY_INVALID")
    require(em.get("risk_A",{}).get("status_counts",{}).get("VALID")==4 and em.get("risk_B",{}).get("status_counts",{}).get("VALID")==4,"RISK_MANIFEST_STATUS_INVALID")
    candidates=plain(problem.loaded["candidates"]["candidates"]); relations=plain(problem.loaded["relations"])
    require(len(candidates)==problem.manifest["candidate_count"] and len(relations)==len(candidates)**2,"C1_M2_COVERAGE_INVALID")
    for label,name in (("A","risk_features_A.csv"),("B","risk_features_B.csv")):
        rows=read_csv_rows(export/name); require(len(rows)==len(relations),"RISK_ROW_COUNT_INVALID:"+label)
        require([(int(r["source_node_id"]),int(r["target_node_id"])) for r in rows]==[(int(r["source_node_id"]),int(r["target_node_id"])) for r in sorted(relations,key=lambda x:(int(x["source_node_id"]),int(x["target_node_id"])))],"RISK_EDGE_ORDER_INVALID:"+label)
    return {"problem":problem,"problem_dir":pdir,"context":context,"dataset":dataset,"qualification":qdir,
      "export":export,"validation":validation,"manifest":plain(problem.manifest),"candidates":candidates,"relations":relations,
      "context_id":ev["context"]["reference_context_id"],"matrix_id":dmanifest["reference_matrix_id"],"risk_qualification":rq,
      "risk_validation":vr,"evidence":ev}

def verify_m3(path):
    problem=read_c1_problem(path)
    require(problem.problem_id=="5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126","M3_PROBLEM_ID_INVALID")
    require(len(problem.loaded["candidates"]["candidates"])==3 and len(problem.loaded["relations"])==9,"M3_COVERAGE_INVALID")
    return problem

def candidate_gains(source):
    return [{"candidate_id":int(x["candidate_id"]),"information_gain":int(x["frontier_size"])} for x in sorted(source["candidates"],key=lambda x:int(x["candidate_id"]))]
def heuristic_rows(source):
    rows=[]
    for r in sorted(source["relations"],key=lambda x:(int(x["source_node_id"]),int(x["target_node_id"]))):
        rows.append({"source_node_id":int(r["source_node_id"]),"target_node_id":int(r["target_node_id"]),"relation_identity":sha_payload(r),"heuristic_cost":format(float(r["heuristic_cost"]),".17g")})
    return rows
def write_csv(path, fields, rows):
    with Path(path).open("w",newline="",encoding="utf-8") as stream:
        w=csv.DictWriter(stream,fieldnames=fields,lineterminator="\n"); w.writeheader(); w.writerows(rows)
def binding(source, registration, policy, pending=False):
    case_id = None if pending else case_identity(registration["environment_id"],registration["episode_id"],registration["capture_sequence"],source["problem"].problem_id)
    config_id=source["risk_validation"]["risk_configuration_id"]
    return {"schema":"tag_ch2_c4_case_binding_v1","case_id":case_id,"assembly_status":"C4_CASE_METADATA_PENDING" if pending else "C4_CASE_ASSEMBLY_READY",
      "capture_metadata_status":"UNRESOLVED" if pending else "VERIFIED","problem_id":source["problem"].problem_id,
      "environment_id":registration.get("environment_id"),"episode_id":registration.get("episode_id"),"capture_sequence":registration.get("capture_sequence"),
      "reference_context_id":source["context_id"],"reference_matrix_id":source["matrix_id"],"candidate_count":len(source["candidates"]),
      "legal_relation_count":len(source["relations"]),"planning_horizon":int(source["manifest"]["effective_horizon"]),
      "reference_qualification":"C4_REFERENCE_COMPLETE","reference_qualification_basis":"ACCEPTED_HISTORICAL_L3",
      "current_l3_recheck_level":"STRUCTURE_VERIFIED","current_full_evidence_status":"FULL_EVIDENCE_RECHECK_NOT_PERFORMED",
      "risk_input_policy":policy,"risk_configuration_id":config_id,"risk_A_status":source["risk_qualification"]["risk_A_qualification"],
      "risk_B_status":source["risk_qualification"]["risk_B_qualification"],"dataset_admission_status":"NOT_GRANTED_PENDING_C4_4"}
def experiment(source, bind, policy):
    risk_name="risk_features_A.csv" if policy=="ORIGINAL_FROZEN_INPUT" else "risk_features_B.csv"
    risk_file=source["export"]/risk_name
    riskq=source["risk_qualification"]
    risk_report=source["risk_validation"]
    rows=read_csv_rows(risk_file)
    return {"schema_version":1,"case_id":bind["case_id"],"problem_id":source["problem"].problem_id,"reference_context_id":source["context_id"],"reference_matrix_id":source["matrix_id"],"risk_input_policy":policy,"candidate_count":len(source["candidates"]),"planning_horizon":int(source["manifest"]["effective_horizon"]),"candidate_information_gains":candidate_gains(source),"heuristic_matrix_binding":{"access_role":"STRATEGY_INPUT","source_file":"C1/directed_relations.csv","file_sha256":digest(source["problem_dir"] / "directed_relations.csv"),"row_count":len(source["relations"]),"edges":heuristic_rows(source)},"reference_matrix_binding":{"access_role":"EVALUATOR_ONLY","reference_manifest":file_binding(source["dataset"] / "reference_manifest.json"),"edge_reference_costs":file_binding(source["dataset"] / "edge_reference_costs.csv"),"reference_matrix":file_binding(source["dataset"] / "reference_matrix.csv"),"reference_status_matrix":file_binding(source["dataset"] / "reference_status_matrix.csv"),"reference_matrix_id":source["matrix_id"]},"risk_features_binding":{"access_role":"EVALUATOR_ONLY","risk_input_policy":policy,"file":file_binding(risk_file),"risk_configuration_id":risk_report["risk_configuration_id"],"risk_implementation_sha":"8e2535f1c2fc801287c520ae7b0e113a696a432f","risk_qualification_sha256":digest(source["validation"] / "risk_qualification.json"),"row_count":len(rows)},"risk_configuration_id":risk_report["risk_configuration_id"],"reference_qualification":"C4_REFERENCE_COMPLETE","risk_input_qualification":"C4_RISK_READY_A" if policy=="ORIGINAL_FROZEN_INPUT" else "C4_RISK_READY_B","assembly_status":bind["assembly_status"],"dataset_admission_status":"NOT_GRANTED_PENDING_C4_4"}

def assemble_registered_case(source, registration, output, risk_a="C4_RISK_READY_A", risk_b="C4_RISK_READY_B", reference_complete=True):
    """Production assembly path used by tests; CLI never accepts qualification overrides."""
    require(reference_complete, "REFERENCE_INCOMPLETE")
    case_id=case_identity(registration["environment_id"],registration["episode_id"],registration["capture_sequence"],source["problem"].problem_id)
    require(not Path(output).exists(), "OUTPUT_ALREADY_EXISTS")
    root=Path(output); root.mkdir(parents=True); case_dir=root/"cases"/case_id; case_dir.mkdir(parents=True)
    a_ready=risk_a=="C4_RISK_READY_A"; b_ready=risk_b=="C4_RISK_READY_B"
    eligibility="C4_CASE_ASSEMBLY_READY" if (a_ready or b_ready) else "C4_DIAGNOSTIC_ONLY"
    exclusion="" if eligibility=="C4_CASE_ASSEMBLY_READY" else "NO_QUALIFIED_RISK_POLICY"
    row={"case_id":case_id,"environment_id":registration["environment_id"],"episode_id":registration["episode_id"],"capture_sequence":registration["capture_sequence"],"problem_id":source["problem"].problem_id,"reference_context_id":source["context_id"],"reference_matrix_id":source["matrix_id"],"candidate_count":len(source["candidates"]),"legal_relation_count":len(source["relations"]),"planning_horizon":int(source["manifest"]["effective_horizon"]),"reference_qualification":"C4_REFERENCE_COMPLETE","risk_A_status":risk_a,"risk_B_status":risk_b,"dataset_eligibility":eligibility,"exclusion_reason":exclusion}
    write_csv(root/"case_registry.csv",REGISTRY_FIELDS,[row]); save(root/"pending_registrations.json",[])
    bind=binding(source,registration,"ORIGINAL_FROZEN_INPUT",False); bind["case_id"]=case_id; save(case_dir/"case_binding.json",bind)
    write_csv(case_dir/"heuristic_edges.csv",["source_node_id","target_node_id","relation_identity","heuristic_cost"],heuristic_rows(source))
    if a_ready:
        b=binding(source,registration,"ORIGINAL_FROZEN_INPUT",False); b["case_id"]=case_id; save(case_dir/"A"/"case_binding.json",b); save(case_dir/"A"/"experiment_input.json",experiment(source,b,"ORIGINAL_FROZEN_INPUT"))
    if b_ready:
        b=binding(source,registration,"CONTROLLED_INPUT_VARIANT",False); b["case_id"]=case_id; save(case_dir/"B"/"case_binding.json",b); save(case_dir/"B"/"experiment_input.json",experiment(source,b,"CONTROLLED_INPUT_VARIANT"))
    return root
def write_outputs(source, registration, output, m3_problem=None, pending=True):
    output=Path(output); require(not output.exists(),"OUTPUT_ALREADY_EXISTS")
    root=output.resolve(); root.mkdir(parents=True)
    metadata={"schema":"tag_ch2_c4_3_a_pending_v1","problem_id":source["problem"].problem_id,"candidate_count":2,"legal_relation_count":4,"planning_horizon":2,"capture_metadata_status":"UNRESOLVED","dataset_eligibility":"C4_CASE_METADATA_PENDING","reason":"CAPTURE_METADATA_UNRESOLVED","source":str(source["problem_dir"] / "../capture_summary.json")}
    pending=[metadata]
    if m3_problem is not None:
        pending.append({"schema":"tag_ch2_c4_3_a_pending_v1","problem_id":m3_problem.problem_id,"candidate_count":3,"legal_relation_count":9,"planning_horizon":int(m3_problem.manifest["effective_horizon"]),"capture_metadata_status":"UNRESOLVED","reference_qualification":"NOT_GRANTED","dataset_eligibility":"C4_DIAGNOSTIC_ONLY","reason":"BLOCKED_GRAPH_SOURCE_IDENTITY","source":str(m3_problem.directory)})
    save(root/"pending_registrations.json",pending)
    write_csv(root/"case_registry.csv",REGISTRY_FIELDS,[])
    save(root/"assembly_report.json",{"schema":"tag_ch2_c4_3_a_assembly_report_v1","status":"PASS","assembly_status":"C4_CASE_METADATA_PENDING","dataset_admission_status":"NOT_GRANTED_PENDING_C4_4","registry_case_count":0,"pending_registration_count":len(pending),"assembly_ready_case_count":0,"source_evidence_type":["STATIC_REVIEW","HISTORICAL_REAL_DATA_OFFLINE_VALIDATION"],"metadata_note":"M2 capture metadata unresolved; no formal case_id generated","m3_note":"M3 reference qualification not granted; no experiment input generated"})
    case_dir=root/"cases"/("pending_"+source["problem"].problem_id); case_dir.mkdir(parents=True)
    bind=binding(source,registration,"ORIGINAL_FROZEN_INPUT",True); save(case_dir/"case_binding.json",bind)
    write_csv(case_dir/"heuristic_edges.csv",["source_node_id","target_node_id","relation_identity","heuristic_cost"],heuristic_rows(source))
    for policy,folder in (("ORIGINAL_FROZEN_INPUT","A"),("CONTROLLED_INPUT_VARIANT","B")):
        b=binding(source,registration,policy,True); save(case_dir/folder/"experiment_input.json",experiment(source,b,policy))
    return root

def main():
    p=argparse.ArgumentParser(); p.add_argument("--accepted-evidence",type=Path,required=True); p.add_argument("--output",type=Path,required=True); p.add_argument("--algorithm-repo",type=Path,default=ROOT)
    p.add_argument("--m3-problem",type=Path)
    a=p.parse_args(); source=verify_evidence(a.accepted_evidence,a.algorithm_repo); registration={"capture_metadata_provenance":"unresolved historical capture metadata; technical assembly only"}
    require(not any(inside(a.output, source[key]) for key in ("problem_dir","context","dataset","qualification","export","validation")),"OUTPUT_INSIDE_PROTECTED_SOURCE")
    m3=verify_m3(a.m3_problem) if a.m3_problem else None
    write_outputs(source,registration,a.output,m3,True)
    print(json.dumps({"status":"PASS","assembly_status":"C4_CASE_METADATA_PENDING","output":str(a.output.resolve()),"problem_id":source["problem"].problem_id,"m3_status":"C4_DIAGNOSTIC_ONLY" if m3 else None},sort_keys=True)); return 0
if __name__=="__main__":
    try: raise SystemExit(main())
    except Exception as e: print(json.dumps({"status":"FAIL","error":str(e)},sort_keys=True)); raise SystemExit(1)
