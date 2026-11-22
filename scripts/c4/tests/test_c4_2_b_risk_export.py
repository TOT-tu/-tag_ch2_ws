#!/usr/bin/env python3
"""B-T1..B-T8 acceptance tests for the C4-2-B offline exporter."""
from __future__ import annotations
import argparse, csv, hashlib, json, math, os, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT / "scripts/c4")]
import c4_2_export_risk_features as export

def require(v, m):
    if not v: raise AssertionError(m)

def worker_case(worker, root, name, start, goal, width, occ, cost):
    req = root / (name + ".txt"); ob = root / (name + ".occ"); cb = root / (name + ".cost")
    ob.write_bytes(bytes(255 if x == -1 else x for x in occ)); cb.write_bytes(bytes(cost))
    req.write_text("TAG_CH2_RISK_WORKER_V1\nOCC 5 5 1 0 0 0\nCOST 5 5 1 0 0 0\n"
                   f"RISK {width:.17g} 65 0.40000000000000002 0.20000000000000001 0.40000000000000002\n"
                   f"EDGE_COUNT 1\nEDGE 1 2 {start[0]:.17g} {start[1]:.17g} {goal[0]:.17g} {goal[1]:.17g}\n")
    cp = subprocess.run([str(worker), str(req), str(ob), str(cb)], text=True, capture_output=True)
    require(cp.returncode == 0, cp.stderr); f = cp.stdout.splitlines()[1].split()
    return {"status": f[3], "cells": f[13], "occ": f[7], "unk": f[8], "coverage": f[10],
            "cost": f[11], "risk": f[12], "reason": f[14], "raw": cp.stdout}

def cli(args, output, worker, extra=()):
    command = [sys.executable, str(ROOT / "scripts/c4/c4_2_export_risk_features.py"),
        "--problem", str(args.problem), "--context", str(args.context), "--dataset", str(args.dataset),
        "--qualification", str(args.qualification), "--output", str(output), "--algorithm-repo", str(ROOT),
        "--worker", str(worker), "--problem-id", args.problem_id, "--reference-context-id", args.reference_context_id,
        "--reference-matrix-id", args.reference_matrix_id, "--batch-id", args.batch_id,
        "--risk-implementation-sha", args.risk_implementation_sha, "--full-evidence-root", str(args.full_evidence_root),
        "--probe", str(args.probe), "--build-command", args.build_command, *extra]
    return subprocess.run(command, text=True, capture_output=True)

def read_csv(path):
    with path.open(newline="", encoding="utf-8") as f: return list(csv.DictReader(f))

def main():
    p=argparse.ArgumentParser()
    for n in ("problem","context","dataset","qualification","worker","full-evidence-root","probe"): p.add_argument("--"+n,type=Path,required=True)
    for n in ("problem-id","reference-context-id","reference-matrix-id","batch-id","risk-implementation-sha","build-command"): p.add_argument("--"+n,required=True)
    a=p.parse_args(); matrix={}
    with tempfile.TemporaryDirectory(prefix="tag_ch2_c4_2_b_test_") as td:
        t=Path(td)
        base={"corridor_half_width_m":.5,"occupied_threshold":65,"risk_weight_occupied":.4,
              "risk_weight_unknown":.2,"risk_weight_navigation_cost":.4}
        payload, ident=export.risk_configuration(base)
        require(export.risk_configuration(dict(reversed(list(base.items()))))[1]==ident,"order changed id")
        for k in ("corridor_half_width_m","risk_weight_occupied"):
            changed=dict(base); changed[k]+=0.01
            if k.startswith("risk_weight"): changed["risk_weight_navigation_cost"]-=0.01
            require(export.risk_configuration(changed)[1]!=ident,"change not reflected")
        for bad in ({**base,"corridor_half_width_m":0.0},{**base,"risk_weight_occupied":-1.0},
                    {**base,"risk_weight_unknown":math.inf},{**base,"occupied_threshold":101}):
            try: export.risk_configuration(bad); raise AssertionError("invalid config accepted")
            except ValueError: pass
        zero={**base,"risk_weight_occupied":0.0,"risk_weight_navigation_cost":0.8}
        require(export.risk_configuration({**zero,"risk_weight_occupied":-0.0})[1] ==
                export.risk_configuration(zero)[1], "signed zero mismatch")
        matrix["B-T1"]="PASS"

        occ=[0]*25; cost=[0]*25
        for i,v in zip((11,12,13),(80,-1,20)): occ[i]=v
        for i,v in zip((11,12,13),(0,127,254)): cost[i]=v
        valid=worker_case(a.worker,t,"valid",(1.5,2.5),(3.5,2.5),.1,occ,cost)
        require(valid["status"]=="VALID" and abs(float(valid["occ"])-1/3)<1e-12 and
                abs(float(valid["unk"])-1/3)<1e-12 and abs(float(valid["cost"])-.5)<1e-12 and
                abs(float(valid["risk"])-.4)<1e-12,"worker numerical mismatch")
        novalid=worker_case(a.worker,t,"novalid",(1.5,2.5),(3.5,2.5),.1,occ,[255]*25)
        require(novalid["status"]=="NO_VALID_COST" and novalid["risk"]=="-" and novalid["cost"]=="-", "255 rule failed")
        matrix["B-T2"]="PASS"

        out1=t/"export1"; cp=cli(a,out1,a.worker); require(cp.returncode==0,cp.stderr)
        rows_a,rows_b=read_csv(out1/"risk_features_A.csv"),read_csv(out1/"risk_features_B.csv")
        require(len(rows_a)==len(rows_b)==4,"M2 row count")
        require([(r["source_node_id"],r["target_node_id"]) for r in rows_a]==[("0","1"),("0","2"),("1","2"),("2","1")],"order")
        require({r["risk_configuration_id"] for r in rows_a+rows_b}=={ident},"config binding")
        require({r["costmap_content_id"] for r in rows_a}!={r["costmap_content_id"] for r in rows_b},"A/B cost binding")
        matrix["B-T3"]="PASS"
        summary=json.loads((out1/"risk_export_validation_summary.json").read_text())
        for policy in ("risk_A","risk_B"):
            d={(x["source_node_id"],x["target_node_id"]):x for x in summary["relation_diagnostics"][policy]}
            keys=("corridor_cell_indices_sha256","valid_cost_sample_count","occupied_ratio","unknown_ratio",
                  "cost_sample_coverage","cost_exposure","risk_score","feature_status")
            require(tuple(d[(1,2)][k] for k in keys)==tuple(d[(2,1)][k] for k in keys),"directional features differ")
        matrix["B-T4"]="PASS"

        truncated=worker_case(a.worker,t,"truncated",(.5,2.5),(3.5,2.5),.6,occ,cost)
        empty=worker_case(a.worker,t,"empty",(1.1,1.1),(1.1,1.1),.01,occ,cost)
        require(truncated["status"]=="TRUNCATED" and empty["status"]=="EMPTY_CORRIDOR" and
                novalid["status"]=="NO_VALID_COST","invalid states")
        wrong=cli(a,t/"wrong",a.worker,("--problem-id","0"*64)); require(wrong.returncode!=0 and not (t/"wrong").exists(),"wrong id published")
        matrix["B-T5"]="PASS"
        manifest=json.loads((out1/"risk_export_manifest.json").read_text())
        require(manifest["risk_A"]["policy"]=="ORIGINAL_FROZEN_INPUT" and manifest["risk_B"]["policy"]=="CONTROLLED_INPUT_VARIANT", "policy labels")
        require(all(x["uses_requested_endpoints"] and not x["uses_reference_cost"] and not x["uses_planned_path"] for x in summary["request_contract"].values()),"forbidden worker input")
        matrix["B-T6"]="PASS"

        out2=t/"export2"; require(cli(a,out2,a.worker).returncode==0,"second export failed")
        for n in ("risk_features_A.csv","risk_features_B.csv"):
            require((out1/n).read_bytes()==(out2/n).read_bytes(),"nondeterministic CSV")
        old={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in out1.iterdir() if p.is_file()}
        require(cli(a,out1,a.worker).returncode!=0,"overwrite accepted")
        require(old=={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in out1.iterdir() if p.is_file()},"target changed")
        require(cli(a,a.problem/"forbidden",a.worker).returncode!=0,"source output accepted")
        fake=t/"fail_worker"; fake.write_text("#!/bin/sh\nexit 9\n"); fake.chmod(0o755)
        failed=t/"failed_publication"; require(cli(a,failed,fake).returncode!=0 and not failed.exists(),"failed stage published")
        matrix["B-T7"]="PASS"

        sources=export.verify_core(ROOT,a.risk_implementation_sha)
        require(len(sources)==len(export.CORE_FILES),"core identity incomplete")
        require(manifest["worker_executable_sha256"]==hashlib.sha256(a.worker.read_bytes()).hexdigest(),"worker sha")
        matrix["B-T8"]="PASS"
        result={"schema":"tag_ch2_c4_2_b_test_result_v1","task_id":"TAG_CH2-C4-2-B",
                "status":"PASS","tests":matrix,"risk_configuration_id":ident,
                "official_export_fixture":str(out1),"evidence_type":"SYNTHETIC_TEST_AND_HISTORICAL_REAL_DATA_OFFLINE_EXPORT"}
        print(json.dumps(result,sort_keys=True))
    return 0
if __name__=="__main__": raise SystemExit(main())
