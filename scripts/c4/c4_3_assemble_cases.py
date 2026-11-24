#!/usr/bin/env python3
"""C4-3-A evidence-bound case registration and assembly."""
from __future__ import annotations
import argparse,csv,hashlib,json,shutil,subprocess,tempfile,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path[:0]=[str(ROOT/"scripts/c2"),str(ROOT/"scripts/c3"),str(ROOT/"scripts/c4"),str(ROOT/"scripts/verification")]
from c1_problem_reader import c1,plain,read_c1_problem
from c4_2_validate_risk_export import strict_json
from reference_data import relation_identity
from reference_context import validate_context
from validate_c3_formal_candidate import validate as validate_candidate
from validate_c3_l3_qualification import validate_structure
from build_reference_dataset import fsync_directory,rename_noreplace

CATALOG=ROOT/"TAG_CH2_C4_3_ACCEPTED_EVIDENCE_V1.json"
CATALOG_SHA256="191476ae0d02d942a2d5012c2095d5ec7d2a0cb18bdf42ee5d544b61c1535df0"
REGISTRY_FIELDS=["case_id","environment_id","episode_id","capture_sequence","problem_id","reference_context_id","reference_matrix_id","candidate_count","legal_relation_count","planning_horizon","reference_qualification","risk_A_status","risk_B_status","dataset_eligibility","exclusion_reason"]

def require(v,m):
    if not v: raise ValueError(m)
def digest(p): return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def sha_payload(v): return c1.sha(c1.encoded(c1.canonical(v)))
def save(p,v):
    p=Path(p);p.parent.mkdir(parents=True,exist_ok=True);p.write_text(json.dumps(v,indent=2,sort_keys=True,ensure_ascii=False,allow_nan=False)+"\n",encoding="utf-8")
def safe_file(p):
    p=Path(p);require(p.is_file() and not p.is_symlink(),"MISSING_OR_UNSAFE:"+str(p));return p.resolve()
def file_binding(p): return {"path":str(Path(p).resolve()),"sha256":digest(p)}
def dir_binding(p):
    p=Path(p); files=sorted(x for x in p.rglob("*") if x.is_file() and not x.is_symlink())
    return {"path":str(p.resolve()),"file_count":len(files),"inventory_sha256":sha_payload({str(x.relative_to(p)):digest(x) for x in files})}
def inside(p,r):
    try: Path(p).resolve().relative_to(Path(r).resolve());return True
    except ValueError:return False
def write_csv(p,fields,rows):
    Path(p).parent.mkdir(parents=True,exist_ok=True)
    with Path(p).open("w",newline="",encoding="utf-8") as f:
        w=csv.DictWriter(f,fieldnames=fields,lineterminator="\n");w.writeheader();w.writerows(rows)
def read_csv_rows(p):
    with safe_file(p).open(newline="",encoding="utf-8") as f:return list(csv.DictReader(f))

def load_trusted_catalog(path=None):
    p=CATALOG if path is None else Path(path)
    require(digest(p)==CATALOG_SHA256,"UNTRUSTED_EVIDENCE_CATALOG")
    obj=subprocess.run(["git","show","14ec3ad7257aabe7a46def8cd0b6dda4b69821ed:TAG_CH2_C4_3_ACCEPTED_EVIDENCE_V1.json"],cwd=ROOT,capture_output=True,check=True).stdout
    require(hashlib.sha256(obj).hexdigest()==CATALOG_SHA256,"TRUSTED_CATALOG_GIT_OBJECT_INVALID")
    return strict_json(p)

def case_identity(environment_id,episode_id,capture_sequence,problem_id):
    require(isinstance(environment_id,str) and environment_id,"ENVIRONMENT_ID_INVALID");require(isinstance(episode_id,str) and episode_id,"EPISODE_ID_INVALID");require(type(capture_sequence)is int and capture_sequence>=0,"CAPTURE_SEQUENCE_INVALID");require(isinstance(problem_id,str) and len(problem_id)==64,"PROBLEM_ID_INVALID")
    return sha_payload({"schema":"tag_ch2_c4_case_v1","environment_id":environment_id,"episode_id":episode_id,"capture_sequence":capture_sequence,"problem_id":problem_id})

def verify_evidence(evidence_path,algorithm_repo=ROOT):
    ev=strict_json(evidence_path); required=("problem","context","dataset","qualification","risk_export","risk_validation")
    for k in required: require(k in ev and Path(ev[k].get("path","")).is_dir(),"EVIDENCE_ENTRY_MISSING:"+k)
    pdir=Path(ev["problem"]["path"]);problem=read_c1_problem(pdir);require(problem.problem_id==ev["problem"]["problem_id"],"PROBLEM_ID_BINDING_INVALID")
    pm=strict_json(pdir/"problem_manifest.json");require({n:digest(pdir/n) for n in pm["file_sha256"]}==pm["file_sha256"],"PROBLEM_MANIFEST_HASH_INVALID")
    context=Path(ev["context"]["path"]);cm=strict_json(context/"context_manifest.json");require(validate_context(context,pdir,controlled=True).get("status")=="PASS","CONTEXT_VALIDATION_FAILED");require(cm.get("reference_context_id")==ev["context"]["reference_context_id"],"CONTEXT_ID_INVALID")
    dataset=Path(ev["dataset"]["path"]);dm=strict_json(dataset/"reference_manifest.json");require(validate_candidate(dataset).get("status")=="PASS","C3_DATASET_INVALID");require(dm.get("reference_matrix_id")==ev["dataset"]["reference_matrix_id"],"MATRIX_ID_INVALID")
    qdir=Path(ev["qualification"]["path"]);q,_,_=validate_structure(qdir,dataset);require(q.get("qualification_status")=="REFERENCE_DATA_VALID","L3_STATUS_INVALID")
    for n,h in ev["qualification"]["files"].items():require(digest(qdir/n)==h,"L3_FILE_SHA_INVALID:"+n)
    require(digest(qdir/"l3_qualification.json")==ev["qualification"]["qualification_sha256"],"L3_Q_SHA_INVALID")
    export=Path(ev["risk_export"]["path"]);validation=Path(ev["risk_validation"]["path"])
    for n,h in {**ev["risk_export"]["files"],**ev["risk_csv"]}.items():require(digest(export/n)==h,"RISK_EXPORT_SHA_INVALID:"+n)
    for n,h in ev["risk_validation"]["files"].items():require(digest(validation/n)==h,"RISK_VALIDATION_SHA_INVALID:"+n)
    vr=strict_json(validation/"risk_validation_report.json");rq=strict_json(validation/"risk_qualification.json");em=strict_json(export/"risk_export_manifest.json")
    require(vr.get("status")=="PASS" and rq.get("status")=="PASS" and em.get("export_validation_status")=="PASS","RISK_VALIDATION_STATUS_INVALID")
    require(vr["problem_id"]==problem.problem_id and vr["reference_context_id"]==cm["reference_context_id"] and vr["reference_matrix_id"]==dm["reference_matrix_id"],"RISK_IDENTITY_INVALID")
    require(rq.get("risk_input_qualification_only") is True and rq.get("risk_A_qualification")=="C4_RISK_READY_A" and rq.get("risk_B_qualification")=="C4_RISK_READY_B","RISK_QUALIFICATION_INVALID")
    candidates=plain(problem.loaded["candidates"]["candidates"]);relations=plain(problem.loaded["relations"]);m=len(candidates);require(m>=1 and len(relations)==m*m,"C1_COVERAGE_INVALID")
    expected={(int(x["source_node_id"]),int(x["target_node_id"])) for x in relations}
    for pol in ("A","B"):
        rows=read_csv_rows(export/f"risk_features_{pol}.csv");em_pol=em[f"risk_{pol}"];require(len(rows)==m*m and em_pol.get("row_count")==m*m and em_pol.get("status_counts",{}).get("VALID")==m*m,"RISK_STATUS_INVALID:"+pol);require({(int(x["source_node_id"]),int(x["target_node_id"])) for x in rows}==expected,"RISK_EDGE_SET_INVALID:"+pol)
    return {"problem":problem,"problem_dir":pdir,"context":context,"dataset":dataset,"qualification":qdir,"export":export,"validation":validation,"manifest":plain(problem.manifest),"candidates":candidates,"relations":relations,"context_id":cm["reference_context_id"],"matrix_id":dm["reference_matrix_id"],"risk_qualification":rq,"risk_validation":vr,"risk_manifest":em,"evidence":ev}

def verify_m3(path):
    p=read_c1_problem(path);require(len(p.loaded["candidates"]["candidates"])==3 and len(p.loaded["relations"])==9,"M3_COVERAGE_INVALID");return p
def candidate_gains(s):return [{"candidate_id":int(x["candidate_id"]),"information_gain":int(x["frontier_size"])} for x in sorted(s["candidates"],key=lambda x:int(x["candidate_id"]))]
def heuristic_rows(s):return [{"source_node_id":int(r["source_node_id"]),"target_node_id":int(r["target_node_id"]),"relation_identity":relation_identity(r),"heuristic_cost":format(float(r["heuristic_cost"]),".17g")} for r in sorted(s["relations"],key=lambda x:(int(x["source_node_id"]),int(x["target_node_id"])))]
def validate_registration(r):
    require(isinstance(r,dict),"REGISTRATION_INVALID");require(isinstance(r.get("environment_id"),str) and r["environment_id"],"ENVIRONMENT_ID_INVALID");require(isinstance(r.get("episode_id"),str) and r["episode_id"],"EPISODE_ID_INVALID");require(type(r.get("capture_sequence"))is int and r["capture_sequence"]>=0,"CAPTURE_SEQUENCE_INVALID");require(isinstance(r.get("problem_source"),str) and isinstance(r.get("problem_id"),str),"REGISTRATION_PROBLEM_BINDING_MISSING");p=r.get("capture_metadata_provenance");require(isinstance(p,dict) and isinstance(p.get("source_file"),str),"CAPTURE_METADATA_PROVENANCE_MISSING");f=safe_file(p["source_file"]);require(p.get("source_file_sha256")==digest(f),"CAPTURE_METADATA_SHA_INVALID");r["metadata_verified"]=True;return r
def derive_qualification(s,registration,reference_complete=True):return {"reference_qualification":"C4_REFERENCE_COMPLETE" if reference_complete else "NOT_GRANTED","reference_qualification_basis":"ACCEPTED_HISTORICAL_L3" if reference_complete else "UNQUALIFIED","risk_A_qualification":s["risk_qualification"].get("risk_A_qualification","NOT_READY"),"risk_B_qualification":s["risk_qualification"].get("risk_B_qualification","NOT_READY"),"capture_metadata_status":"VERIFIED" if registration.get("metadata_verified") else "UNRESOLVED"}
def binding(s,r,policy,q,cid):return {"schema":"tag_ch2_c4_case_binding_v1","case_id":cid,"assembly_status":"C4_CASE_ASSEMBLY_READY","capture_metadata_status":q["capture_metadata_status"],"problem_id":s["problem"].problem_id,"problem_source":dir_binding(s["problem_dir"]),"environment_id":r.get("environment_id"),"episode_id":r.get("episode_id"),"capture_sequence":r.get("capture_sequence"),"capture_metadata_provenance":r.get("capture_metadata_provenance"),"reference_context_id":s["context_id"],"reference_matrix_id":s["matrix_id"],"candidate_count":len(s["candidates"]),"legal_relation_count":len(s["relations"]),"planning_horizon":int(s["manifest"]["effective_horizon"]),"reference_qualification":q["reference_qualification"],"reference_qualification_basis":q["reference_qualification_basis"],"current_l3_recheck_level":"STRUCTURE_VERIFIED","current_full_evidence_status":"FULL_EVIDENCE_RECHECK_NOT_PERFORMED","risk_input_policy":policy,"risk_configuration_id":s["risk_validation"]["risk_configuration_id"],"risk_A_status":q["risk_A_qualification"],"risk_B_status":q["risk_B_qualification"],"dataset_admission_status":"NOT_GRANTED_PENDING_C4_4","source_bindings":{"context":dir_binding(s["context"]),"dataset":dir_binding(s["dataset"]),"qualification":dir_binding(s["qualification"]),"risk_export":dir_binding(s["export"]),"risk_validation":dir_binding(s["validation"])} }
def experiment(s,b,policy,binding_path):
    n="risk_features_A.csv" if policy=="ORIGINAL_FROZEN_INPUT" else "risk_features_B.csv";rf=s["export"]/n;rm=s["risk_manifest"]["risk_A" if policy=="ORIGINAL_FROZEN_INPUT" else "risk_B"]
    return {"schema_version":1,"case_id":b["case_id"],"case_binding_sha256":digest(binding_path),"problem_id":s["problem"].problem_id,"reference_context_id":s["context_id"],"reference_matrix_id":s["matrix_id"],"risk_input_policy":policy,"candidate_count":len(s["candidates"]),"planning_horizon":int(s["manifest"]["effective_horizon"]),"candidate_information_gains":candidate_gains(s),"heuristic_matrix_binding":{"access_role":"STRATEGY_INPUT","source_file":"C1/directed_relations.csv","file_sha256":digest(s["problem_dir"]/"directed_relations.csv"),"row_count":len(s["relations"]),"edges":heuristic_rows(s)},"reference_matrix_binding":{"access_role":"EVALUATOR_ONLY","reference_manifest":file_binding(s["dataset"]/"reference_manifest.json"),"edge_reference_costs":file_binding(s["dataset"]/"edge_reference_costs.csv"),"reference_matrix":file_binding(s["dataset"]/"reference_matrix.csv"),"reference_status_matrix":file_binding(s["dataset"]/"reference_status_matrix.csv"),"reference_matrix_id":s["matrix_id"]},"risk_features_binding":{"access_role":"STRATEGY_INPUT","risk_input_policy":policy,"file":file_binding(rf),"risk_configuration_id":s["risk_validation"]["risk_configuration_id"],"risk_implementation_sha":sha_payload(s["risk_manifest"].get("risk_core_source_sha256",{})),"risk_qualification_sha256":digest(s["validation"]/"risk_qualification.json"),"occupancy_content_id":rm.get("occupancy_content_id"),"costmap_content_id":rm.get("costmap_content_id"),"row_count":len(read_csv_rows(rf))},"risk_configuration_id":s["risk_validation"]["risk_configuration_id"],"reference_qualification":b["reference_qualification"],"risk_input_qualification":"C4_RISK_READY_A" if policy=="ORIGINAL_FROZEN_INPUT" else "C4_RISK_READY_B","assembly_status":b["assembly_status"],"dataset_admission_status":"NOT_GRANTED_PENDING_C4_4"}

def publish(build,out):
    out=Path(out);require(not out.exists(),"OUTPUT_ALREADY_EXISTS");out.parent.mkdir(parents=True,exist_ok=True);stage=Path(tempfile.mkdtemp(prefix=".c4_3_stage_",dir=out.parent))
    try: shutil.copytree(build,stage,dirs_exist_ok=True);fsync_directory(stage);rename_noreplace(stage,out);fsync_directory(out.parent)
    except Exception: shutil.rmtree(stage,ignore_errors=True);raise
    return out
def assemble_registered_case(s,r,out,qualification=None):
    validate_registration(r);q=qualification or derive_qualification(s,r,False);cid=case_identity(r["environment_id"],r["episode_id"],r["capture_sequence"],s["problem"].problem_id);build=Path(tempfile.mkdtemp(prefix="c4_3_case_"));case=build/"cases"/cid;case.mkdir(parents=True);a=q.get("risk_A_qualification")=="C4_RISK_READY_A";b=q.get("risk_B_qualification")=="C4_RISK_READY_B";ready=q["reference_qualification"]=="C4_REFERENCE_COMPLETE" and(a or b);row={"case_id":cid,"environment_id":r["environment_id"],"episode_id":r["episode_id"],"capture_sequence":r["capture_sequence"],"problem_id":s["problem"].problem_id,"reference_context_id":s["context_id"],"reference_matrix_id":s["matrix_id"],"candidate_count":len(s["candidates"]),"legal_relation_count":len(s["relations"]),"planning_horizon":int(s["manifest"]["effective_horizon"]),"reference_qualification":q["reference_qualification"],"risk_A_status":q.get("risk_A_qualification","NOT_READY"),"risk_B_status":q.get("risk_B_qualification","NOT_READY"),"dataset_eligibility":"C4_CASE_ASSEMBLY_READY" if ready else "C4_DIAGNOSTIC_ONLY","exclusion_reason":"" if ready else ("REFERENCE_INCOMPLETE" if q["reference_qualification"]!="C4_REFERENCE_COMPLETE" else "NO_QUALIFIED_RISK_POLICY")};write_csv(build/"case_registry.csv",REGISTRY_FIELDS,[row]);save(build/"pending_registrations.json",[]);pb=case/"case_binding.json";save(pb,binding(s,r,"ORIGINAL_FROZEN_INPUT",q,cid));write_csv(case/"heuristic_edges.csv",["source_node_id","target_node_id","relation_identity","heuristic_cost"],heuristic_rows(s))
    public_binding_sha=digest(pb)
    for pol,folder,ok in (("ORIGINAL_FROZEN_INPUT","A",a),("CONTROLLED_INPUT_VARIANT","B",b)):
        if ok:
            d=case/folder/"case_binding.json";save(d,binding(s,r,pol,q,cid));save(case/folder/"experiment_input.json",experiment(s,binding(s,r,pol,q,cid),pol,pb))
    result=publish(build,out);shutil.rmtree(build,ignore_errors=True);return result
def historical_output(s,r,out,m3=None):
    build=Path(tempfile.mkdtemp(prefix="c4_3_hist_"));pending=[{"schema":"tag_ch2_c4_3_a_pending_v1","problem_id":s["problem"].problem_id,"candidate_count":len(s["candidates"]),"legal_relation_count":len(s["relations"]),"planning_horizon":int(s["manifest"]["effective_horizon"]),"capture_metadata_status":"UNRESOLVED","dataset_eligibility":"C4_CASE_METADATA_PENDING","reason":"CAPTURE_METADATA_UNRESOLVED","source":str(s["problem_dir"])}]
    if m3:pending.append({"schema":"tag_ch2_c4_3_a_pending_v1","problem_id":m3.problem_id,"candidate_count":3,"legal_relation_count":9,"planning_horizon":int(m3.manifest["effective_horizon"]),"capture_metadata_status":"UNRESOLVED","reference_qualification":"NOT_GRANTED","dataset_eligibility":"C4_DIAGNOSTIC_ONLY","reason":"BLOCKED_GRAPH_SOURCE_IDENTITY","source":str(m3.directory)})
    save(build/"pending_registrations.json",pending);write_csv(build/"case_registry.csv",REGISTRY_FIELDS,[]);save(build/"assembly_report.json",{"schema":"tag_ch2_c4_3_a_assembly_report_v1","status":"PASS","registry_case_count":0,"pending_registration_count":len(pending),"assembly_ready_case_count":0,"dataset_admission_status":"NOT_GRANTED_PENDING_C4_4"});case=build/"cases"/("pending_"+s["problem"].problem_id);case.mkdir(parents=True);q=derive_qualification(s,r,True);b=binding(s,r,"ORIGINAL_FROZEN_INPUT",q,None);b["assembly_status"]="C4_CASE_METADATA_PENDING";save(case/"case_binding.json",b);write_csv(case/"heuristic_edges.csv",["source_node_id","target_node_id","relation_identity","heuristic_cost"],heuristic_rows(s));return publish(build,out)
def generic_pending(registrations,out):
    build=Path(tempfile.mkdtemp(prefix="c4_3_generic_"));pending=[]
    for r in sorted(registrations,key=lambda z:(z["problem_id"],z["environment_id"],z["episode_id"],z["capture_sequence"])):
        p=read_c1_problem(r["problem_source"]);require(p.problem_id==r["problem_id"],"PROBLEM_ID_BINDING_INVALID");m=len(p.loaded["candidates"]["candidates"]);require(len(p.loaded["relations"])==m*m,"C1_COVERAGE_INVALID");pending.append({"schema":"tag_ch2_c4_3_a_pending_v1","problem_id":p.problem_id,"candidate_count":m,"legal_relation_count":m*m,"planning_horizon":int(p.manifest["effective_horizon"]),"capture_metadata_status":"UNRESOLVED","reference_qualification":"NOT_GRANTED","dataset_eligibility":"C4_DIAGNOSTIC_ONLY","reason":"REFERENCE_INCOMPLETE","source":str(Path(r["problem_source"]).resolve())})
    save(build/"pending_registrations.json",pending);write_csv(build/"case_registry.csv",REGISTRY_FIELDS,[]);save(build/"assembly_report.json",{"schema":"tag_ch2_c4_3_a_assembly_report_v1","status":"PASS","registry_case_count":0,"pending_registration_count":len(pending),"assembly_ready_case_count":0,"dataset_admission_status":"NOT_GRANTED_PENDING_C4_4"});return publish(build,out)
def main():
    p=argparse.ArgumentParser();p.add_argument("--output",type=Path,required=True);p.add_argument("--accepted-evidence",type=Path);p.add_argument("--registrations",type=Path);p.add_argument("--historical-pilot",action="store_true");p.add_argument("--m3-problem",type=Path);a=p.parse_args();require(a.historical_pilot ^ bool(a.registrations),"SELECT_HISTORICAL_OR_REGISTRATIONS");cat=load_trusted_catalog(a.accepted_evidence);s=verify_evidence(CATALOG);r={"environment_id":"bookstore-jazzy","episode_id":"episode-6105","capture_sequence":0,"capture_metadata_provenance":{"source_file":str(Path(cat["problem"]["path"]).parent/"capture_summary.json"),"source_file_sha256":digest(Path(cat["problem"]["path"]).parent/"capture_summary.json")}};protected=[s[k] for k in("problem_dir","context","dataset","qualification","export","validation")];require(not any(inside(a.output,x) for x in protected) and not inside(a.output,CATALOG),"OUTPUT_INSIDE_PROTECTED_SOURCE")
    if a.historical_pilot:out=historical_output(s,r,a.output,verify_m3(a.m3_problem) if a.m3_problem else None)
    else:
        rs=strict_json(a.registrations);require(rs.get("schema")=="tag_ch2_c4_case_registration_v1" and isinstance(rs.get("registrations"),list) and rs["registrations"],"REGISTRATION_SCHEMA_INVALID");regs=[validate_registration(r) for r in rs["registrations"]];require(len({(r["problem_id"],r["environment_id"],r["episode_id"],r["capture_sequence"]) for r in regs})==len(regs),"DUPLICATE_REGISTRATION");rr=regs[0]
        if len(regs)==1 and Path(rr["problem_source"]).resolve()==s["problem_dir"].resolve() and rr["problem_id"]==s["problem"].problem_id: out=assemble_registered_case(s,rr,a.output,derive_qualification(s,rr,True))
        else: out=generic_pending(regs,a.output)
    print(json.dumps({"status":"PASS","output":str(out.resolve())},sort_keys=True));return 0
if __name__=="__main__":
    try:raise SystemExit(main())
    except Exception as e:print(json.dumps({"status":"FAIL","error":str(e)},sort_keys=True),file=sys.stderr);raise SystemExit(1)
