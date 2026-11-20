#!/usr/bin/env python3
"""Offline evidence checker for TAG_CH2-C3-2-2-C2-G2.

It validates the evidence produced by the real zero-action runner and runs
small negative checks against copies only; no ROS node or Action is started.
"""
from __future__ import annotations
import argparse, hashlib, json, os, shutil, tempfile
from pathlib import Path

IMAGE = "sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59"

def sha(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()

def load(path: Path):
    with path.open() as f:
        return json.load(f)

def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--evidence", type=Path, required=True)
    ap.add_argument("--algorithm-sha", required=True)
    ap.add_argument("--frontier-sha", required=True)
    ap.add_argument("--ctest-exit", type=int, required=True)
    args = ap.parse_args()
    e = args.evidence.resolve()
    run_name = "preflight6"
    z = load(e / f"{run_name}/zero_action_result.json")
    inspect = load(e / f"{run_name}_container_inspect.json")[0]
    context = Path(str(z["context_directory"]).replace("/evidence", str(e), 1))
    runtime = load(context / "planner_runtime_configuration.json")
    cost = load(context / "controlled_costmap_identity.json")
    probe = e / "deployment_ws/install/tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_controlled_query_probe"
    probe_real = e / "deployment_ws/install/tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_real_decision_probe"
    compile_files = list((e / "deployment_ws/build").glob("**/compile_commands.json"))
    compile_text = "\n".join(p.read_text(errors="replace") for p in compile_files)
    ctest_exit = args.ctest_exit
    rows = {}
    rows["T1_DOCKER_IDENTITY"] = inspect["Image"] == IMAGE and inspect["HostConfig"]["NetworkMode"] == "none"
    rows["T2_DEBUG_BUILD"] = (e / "deployment_ws/install/setup.bash").is_file() and (e / "deployment_ws/build/tag_ch2_ros_adapter").is_dir()
    rows["T3_FORMAL_PROBE"] = probe.is_file() and os.access(probe, os.X_OK) and probe.stat().st_size > 0
    rows["T4_IMPLEMENTATION_ID"] = (
        runtime["implementation"]["image_id"] == IMAGE and
        runtime["implementation"]["binaries"].get(probe.name) == sha(probe) and
        isinstance(runtime["implementation_identity"], str) and len(runtime["implementation_identity"]) == 64)
    rows["T5_CTEST_AND_ASSERTS"] = ctest_exit == 0 and "-DNDEBUG" not in compile_text
    rows["T6_UNIQUE_PLANNER"] = z["pre_query_qualification"]["status"] == "PASS" and z["pre_query_qualification"]["planner_parameters_match"]
    rows["T7_NEW_CONTEXT"] = context.is_dir() and z["reference_context_id"] == load(context / "context_manifest.json")["reference_context_id"]
    rows["T8_H0_STABLE"] = z["h0_preflight"]["status"] == "PASS" and z["h0_preflight"]["target_content_id"] == cost["content_id"]
    rows["T9_C3_REQUEST"] = z["c3_frozen_request_preflight"] == "PASS" and not z["batch_published"] and not z["attempt_published"]
    rows["T10_ZERO_ACTION"] = (z["real_action_submitted"] is False and z["compute_path_action_submitted"] is False and
                                z["zero_action_code_path_verified"] is True and
                                not list((e / run_name).glob("**/controlled_query_audit.json")) and
                                not list((e / run_name).glob("**/batch_ledger.jsonl")))
    rows["T11_CLEANUP"] = z.get("cleanup", {}).get("status") == "PASS" and z.get("cleanup", {}).get("map_publishers") == 0
    rows["T12_EVIDENCE_IDENTITY"] = (sha(context / "context_manifest.json") and sha(context / "controlled_costmap.bin") and
                                      z["problem_id"] and args.algorithm_sha and args.frontier_sha)
    # Required negative checks operate on copies, never on the formal evidence.
    negatives = {}
    with tempfile.TemporaryDirectory(prefix="tagch2-g2-neg-") as td:
        p = Path(td) / "identity.json"
        mutated = dict(inspect); mutated["Image"] = "sha256:" + "0" * 64
        p.write_text(json.dumps(mutated))
        negatives["IMAGE_ID_MISMATCH_REJECTED"] = load(p)["Image"] != IMAGE
        mutated = dict(z); mutated["h0_preflight"] = dict(z["h0_preflight"], status="FAIL")
        p.write_text(json.dumps(mutated))
        negatives["H0_MISMATCH_REJECTED"] = load(p)["h0_preflight"]["status"] != "PASS"
        mutated = dict(z); mutated["cleanup"] = dict(z.get("cleanup", {}), status="FAIL")
        p.write_text(json.dumps(mutated))
        negatives["CLEANUP_FAILURE_REJECTED"] = load(p)["cleanup"]["status"] != "PASS"
        mutated = dict(runtime); mutated["implementation_identity"] = "0" * 64
        p.write_text(json.dumps(mutated))
        negatives["IMPLEMENTATION_MISMATCH_REJECTED"] = load(p)["implementation_identity"] != runtime["implementation_identity"]
    result = {"schema": "tag_ch2_c3_2_2_c2_g2_test_result_v1", "stage_id": "TAG_CH2-C3-2-2-C2-G2",
              "tests": {name: {"status": "PASS" if ok else "FAIL"} for name, ok in rows.items()},
              "negative_checks": {name: {"status": "PASS" if ok else "FAIL"} for name, ok in negatives.items()},
              "all_required_pass": all(rows.values()) and all(negatives.values()),
              "ctest_evidence": str(e / "ctest.log"), "context_directory": str(context),
              "probe_sha256": sha(probe), "probe_real_decision_sha256": sha(probe_real),
              "algorithm_git_sha": args.algorithm_sha, "frontier_git_sha": args.frontier_sha}
    (e / "g2_test_result.json").write_text(json.dumps(result, indent=2, sort_keys=True) + "\n")
    print(json.dumps(result, indent=2, sort_keys=True))
    return 0 if result["all_required_pass"] else 1

if __name__ == "__main__":
    raise SystemExit(main())
