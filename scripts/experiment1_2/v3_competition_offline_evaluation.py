#!/usr/bin/env python3
"""Fair offline V3 competition-sensitivity evaluation.

This runner consumes the frozen Experiment 2 26-Problem evaluator inputs and
the production C++ offline entry point.  It never starts ROS, Gazebo, Nav2,
Explorer, or a planner action, and it writes to a new V3-C directory.
"""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
import math
import subprocess
import tempfile
from collections import Counter, defaultdict
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
MANIFEST = ROOT / "TAG_CH2_EXPERIMENT1_CLOSEOUT_EXPERIMENT2_26P_20261214" / \
    "TAG_CH2_EXPERIMENT2_26P_INPUT_MANIFEST.json"
DEFAULT_OUT = ROOT / "TAG_CH2_V3_COMPETITION_EVALUATION_20261215"
STRATEGIES = (
    "HEURISTIC_DP", "SENSITIVITY_ONLY", "PAPER_LAYERED_OURS_V2",
    "COMPETITION_ONLY_V3", "V3_INCUMBENT_SENS_ONLY",
    "COMPETITION_SENSITIVITY_V3", "V3_RISK_AUGMENTED",
    "FULL_QUERY_REFERENCE",
)
BUDGETS = (0, 1, 2, 3, 6)


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def finite(value) -> bool:
    return isinstance(value, (int, float)) and math.isfinite(value)


def run_one(evaluator: Path, problem: dict, strategy: str, budget: int) -> dict:
    input_path = ROOT / problem["evaluator_input_path"]
    command = [str(evaluator), "--input", str(input_path), "--strategy", strategy,
               "--query-budget", str(budget), "--dp-budget", "32",
               "--phase1-alpha", "0.4", "--seed", "0"]
    completed = subprocess.run(command, check=True, capture_output=True, text=True)
    result = json.loads(completed.stdout)
    if result["query_source"] != "OFFLINE_REFERENCE_REPLAY":
        raise AssertionError("offline query source identity mismatch")
    if result["problem_id"] != problem["problem_id"] or result["strategy_id"] != strategy:
        raise AssertionError("offline problem/strategy identity mismatch")
    if result["queries_used"] > budget or result["additional_dp_budget_units"] > 32:
        raise AssertionError("offline budget exceeded")
    return {
        "problem_id": problem["problem_id"],
        "scene": problem["scene"],
        "episode_id": problem["episode_id"],
        "run_id": problem["run_id"],
        "batch": problem["batch"],
        "candidate_count_M": problem["candidate_count_M"],
        "effective_horizon_K": problem["effective_horizon_K"],
        "strategy_id": strategy,
        "query_budget": budget,
        "input_sha256": problem["evaluator_input_sha256"],
        "result": result,
    }


def flatten_metric(rows: list[dict], strategy: str, budget: int) -> dict:
    selected = [r["result"] for r in rows]
    valid_quality = [r for r in selected if finite(r.get("relative_decision_loss"))]
    seq_valid = [r for r in selected if finite(r.get("sequence_loss"))]

    def mean(field: str, source: list[dict]) -> float | None:
        values = [float(r[field]) for r in source if finite(r.get(field))]
        return sum(values) / len(values) if values else None

    def rate(predicate, source: list[dict]) -> float:
        return sum(bool(predicate(r)) for r in source) / max(1, len(source))

    return {
        "strategy_id": strategy,
        "query_budget": budget,
        "problem_count": len(rows),
        "decision_output_available_count": sum(r.get("selected_first_target") is not None for r in selected),
        "decision_output_available_rate": rate(lambda r: r.get("selected_first_target") is not None, selected),
        "quality_denominator_count": len(valid_quality),
        "decision_quality_verified_count": sum(r.get("first_target_consistent", False) for r in valid_quality),
        "decision_quality_verified_rate": rate(lambda r: r.get("first_target_consistent", False), valid_quality),
        "mean_decision_loss": mean("decision_loss", valid_quality),
        "mean_normalized_decision_loss": mean("relative_decision_loss", valid_quality),
        "approx_optimal_1pct_rate": rate(lambda r: r["relative_decision_loss"] <= 0.01, valid_quality),
        "approx_optimal_5pct_rate": rate(lambda r: r["relative_decision_loss"] <= 0.05, valid_quality),
        "approx_optimal_10pct_rate": rate(lambda r: r["relative_decision_loss"] <= 0.10, valid_quality),
        "decision_degradation_rate": rate(lambda r: r["relative_decision_loss"] > 0.0, valid_quality),
        "sequence_quality_denominator_count": len(seq_valid),
        "mean_sequence_loss": mean("sequence_loss", seq_valid),
        "mean_queries_used": mean("queries_used", selected),
        "mean_successful_admissions": mean("successful_admissions", selected),
        "mean_rejected_admissions": mean("rejected_admissions", selected),
        "mean_dp_budget_units": mean("additional_dp_budget_units", selected),
        "mean_dp_compute_time_ms": mean("dp_compute_time_ms", selected),
        "mean_strategy_wall_time_ms": mean("strategy_total_wall_time_ms", selected),
        "mean_sensitivity_evaluations": mean("sensitivity_evaluation_count", selected),
        "fallback_count": sum(r.get("selection_status") == "FALLBACK_SELECTED" for r in selected),
        "no_valid_decision_count": sum(r.get("selection_status") == "NO_VALID_DECISION" for r in selected),
    }


def write_csv(path: Path, rows: list[dict]) -> None:
    if not rows:
        path.write_text("\n", encoding="utf-8")
        return
    with path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0].keys()))
        writer.writeheader()
        writer.writerows(rows)


def paired_rows(runs: list[dict]) -> list[dict]:
    lookup = {(r["problem_id"], r["strategy_id"], r["query_budget"]): r["result"] for r in runs}
    output = []
    for problem_id in sorted({r["problem_id"] for r in runs}):
        for budget in BUDGETS:
            reference = lookup[(problem_id, "PAPER_LAYERED_OURS_V2", budget)]
            for strategy in ("COMPETITION_ONLY_V3", "V3_INCUMBENT_SENS_ONLY",
                             "COMPETITION_SENSITIVITY_V3", "V3_RISK_AUGMENTED"):
                candidate = lookup[(problem_id, strategy, budget)]
                old_loss = reference.get("relative_decision_loss")
                new_loss = candidate.get("relative_decision_loss")
                comparable = finite(old_loss) and finite(new_loss)
                if not comparable:
                    outcome = "REFERENCE_NOT_AVAILABLE"
                elif new_loss < old_loss - 1e-12:
                    outcome = "BENEFICIAL_LOSS"
                elif new_loss > old_loss + 1e-12:
                    outcome = "HARMFUL_LOSS"
                else:
                    outcome = "TIE_LOSS"
                output.append({
                    "problem_id": problem_id,
                    "query_budget": budget,
                    "strategy_id": strategy,
                    "reference_strategy": "PAPER_LAYERED_OURS_V2",
                    "reference_first": reference.get("selected_first_target"),
                    "candidate_first": candidate.get("selected_first_target"),
                    "first_target_flipped": reference.get("selected_first_target") != candidate.get("selected_first_target"),
                    "reference_output_available": reference.get("selected_first_target") is not None,
                    "candidate_output_available": candidate.get("selected_first_target") is not None,
                    "reference_normalized_loss": old_loss,
                    "candidate_normalized_loss": new_loss,
                    "outcome": outcome,
                })
    return output


def competition_diagnostics(runs: list[dict]) -> dict:
    output = {}
    for strategy in ("COMPETITION_ONLY_V3", "V3_INCUMBENT_SENS_ONLY",
                     "COMPETITION_SENSITIVITY_V3", "V3_RISK_AUGMENTED"):
        subset = [r["result"] for r in runs if r["strategy_id"] == strategy]
        roles = Counter()
        bases = Counter()
        finite_structural = 0
        no_finite_alternative = 0
        query_count = 0
        risk_score_count = 0
        for result in subset:
            for trace in result.get("selection_trace", []):
                role = trace.get("query_role", "NONE")
                if role != "NONE":
                    roles[role] += 1
                bases[trace.get("selection_basis", "NONE")] += 1
                if trace.get("competitor_structural_importance") is not None:
                    finite_structural += 1
                if trace.get("competitor_has_finite_alternative") is False and role == "COMPETITOR_VERIFICATION":
                    no_finite_alternative += 1
            query_count += result.get("queries_used", 0)
            for trace in result.get("selection_trace", []):
                if trace.get("risk_score") is not None and strategy == "V3_RISK_AUGMENTED":
                    risk_score_count += 1
        output[strategy] = {
            "run_count": len(subset),
            "query_count": query_count,
            "role_counts": dict(roles),
            "selection_basis_counts": dict(bases),
            "finite_structural_importance_trace_count": finite_structural,
            "competitor_no_finite_alternative_trace_count": no_finite_alternative,
            "risk_augmented_risk_tie_break_trace_count": risk_score_count,
        }
    return output


def leakage_test(evaluator: Path, problem: dict) -> dict:
    """Change an unqueried reference value and require strategy trace invariance."""
    input_path = ROOT / problem["evaluator_input_path"]
    baseline_cmd = [str(evaluator), "--input", str(input_path), "--strategy",
                    "COMPETITION_SENSITIVITY_V3", "--query-budget", "1",
                    "--dp-budget", "32", "--phase1-alpha", "0.4", "--seed", "0"]
    baseline = json.loads(subprocess.run(baseline_cmd, check=True, capture_output=True, text=True).stdout)
    queried = {(x["source_node_id"], x["target_node_id"]) for x in baseline["query_trace"]}
    lines = input_path.read_text(encoding="utf-8").splitlines()
    target = None
    for line in lines:
        fields = line.split("\t")
        if len(fields) == 4 and fields[0] == "reference" and (int(fields[1]), int(fields[2])) not in queried and fields[3] != "NO_VALID_PATH":
            target = (int(fields[1]), int(fields[2]))
            break
    if target is None:
        return {"status": "REFERENCE_NOT_AVAILABLE", "reason": "no unqueried finite reference"}
    altered_lines = []
    for line in lines:
        fields = line.split("\t")
        if len(fields) == 4 and fields[0] == "reference" and (int(fields[1]), int(fields[2])) == target:
            fields[3] = str(float(fields[3]) + 100.0)
            line = "\t".join(fields)
        altered_lines.append(line)
    with tempfile.TemporaryDirectory() as directory:
        altered = Path(directory) / "altered.input"
        altered.write_text("\n".join(altered_lines) + "\n", encoding="utf-8")
        command = list(baseline_cmd)
        command[command.index("--input") + 1] = str(altered)
        changed = json.loads(subprocess.run(command, check=True, capture_output=True, text=True).stdout)
    same = (baseline["selected_first_target"] == changed["selected_first_target"] and
            baseline["query_trace"] == changed["query_trace"] and
            baseline["selection_trace"] == changed["selection_trace"])
    return {"status": "PASS" if same else "FAIL", "target": target,
            "selected_first_target_unchanged": same,
            "query_trace_unchanged": baseline["query_trace"] == changed["query_trace"],
            "selection_trace_unchanged": baseline["selection_trace"] == changed["selection_trace"]}


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--evaluator", type=Path,
                        default=ROOT / "build/tag_ch2_v3_core/tag_ch2_offline_strategy_evaluator")
    parser.add_argument("--out", type=Path, default=DEFAULT_OUT)
    args = parser.parse_args()
    evaluator = args.evaluator.resolve()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    if len(manifest) != 26:
        raise AssertionError("frozen manifest must contain 26 problems")
    if len({p["problem_id"] for p in manifest}) != 26:
        raise AssertionError("frozen manifest problem IDs must be unique")
    config = {
        "task": "TAG_CH2-V3-A-C-COMPETITION-SENSITIVITY-DEVELOPMENT",
        "stage": "V3-C",
        "status": "OFFLINE_ONLY",
        "algorithm_branch": "feature/tag-ch2-competition-sensitivity-v3",
        "algorithm_head": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
        "evaluator_sha256": sha256(evaluator),
        "manifest_sha256": sha256(MANIFEST),
        "strategies": list(STRATEGIES),
        "query_budgets": list(BUDGETS),
        "dp_budget": 32,
        "phase1_alpha": 0.4,
        "problem_count": 26,
        "planned_run_count": len(manifest) * len(STRATEGIES) * len(BUDGETS),
        "reference_role": "evaluation_only; not strategy-visible",
        "real_ros_starts": 0,
        "real_planner_queries": 0,
        "new_scientific_episodes": 0,
    }
    (out / "TAG_CH2_V3_C_CONFIG.json").write_text(json.dumps(config, indent=2) + "\n", encoding="utf-8")

    runs = []
    with (out / "TAG_CH2_V3_C_RUNS.jsonl").open("w", encoding="utf-8") as stream:
        for problem in manifest:
            for strategy in STRATEGIES:
                for budget in BUDGETS:
                    row = run_one(evaluator, problem, strategy, budget)
                    runs.append(row)
                    stream.write(json.dumps(row, ensure_ascii=False, sort_keys=True) + "\n")
    if len(runs) != config["planned_run_count"]:
        raise AssertionError("V3-C run coverage incomplete")

    metric_rows = []
    for strategy in STRATEGIES:
        for budget in BUDGETS:
            metric_rows.append(flatten_metric(
                [r for r in runs if r["strategy_id"] == strategy and r["query_budget"] == budget],
                strategy, budget))
    write_csv(out / "TAG_CH2_V3_C_METRICS_BY_STRATEGY.csv", metric_rows)
    paired = paired_rows(runs)
    write_csv(out / "TAG_CH2_V3_C_PAIRED_COMPARISON.csv", paired)
    (out / "TAG_CH2_V3_C_COMPETITION_DIAGNOSTICS.json").write_text(
        json.dumps(competition_diagnostics(runs), indent=2, ensure_ascii=False, sort_keys=True) + "\n",
        encoding="utf-8")
    write_csv(out / "TAG_CH2_V3_C_ABLATION_SUMMARY.csv",
              [r for r in metric_rows if r["strategy_id"] in {
                  "PAPER_LAYERED_OURS_V2", "COMPETITION_ONLY_V3",
                  "V3_INCUMBENT_SENS_ONLY", "COMPETITION_SENSITIVITY_V3",
                  "V3_RISK_AUGMENTED"}])
    leakage = leakage_test(evaluator, manifest[0])
    (out / "TAG_CH2_V3_C_LEAKAGE_TEST.json").write_text(
        json.dumps(leakage, indent=2, ensure_ascii=False, sort_keys=True) + "\n", encoding="utf-8")
    summary = {
        "status": "PASS" if leakage.get("status") == "PASS" else "PARTIAL",
        "run_count": len(runs),
        "problem_count": len(manifest),
        "strategy_count": len(STRATEGIES),
        "budget_count": len(BUDGETS),
        "leakage_test": leakage,
        "real_ros_starts": 0,
        "real_planner_queries": 0,
        "new_scientific_episodes": 0,
        "decision_output_available_is_not_quality_verified": True,
        "reference_not_available_policy": "retain denominator as unavailable; do not convert to zero loss",
    }
    (out / "TAG_CH2_V3_C_SUMMARY.json").write_text(
        json.dumps(summary, indent=2, ensure_ascii=False, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps(summary, ensure_ascii=False, sort_keys=True))


if __name__ == "__main__":
    main()
