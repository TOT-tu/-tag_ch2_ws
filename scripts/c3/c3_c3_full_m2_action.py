#!/usr/bin/env python3
"""Prepare, or explicitly execute, one fresh complete C3 M² real batch."""
from __future__ import annotations

import argparse
import json
import sys
import time
import uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "scripts/c2"), str(ROOT / "scripts/c3")]

from c3_g3_single_real_action import (IMAGE_ID, git_state,
    proof_source_identity_preflight, require, save, sha)


def parser() -> argparse.ArgumentParser:
    result = argparse.ArgumentParser(description=__doc__)
    result.add_argument("--problem", type=Path, required=True)
    result.add_argument("--output", type=Path, required=True)
    result.add_argument("--probe", type=Path, required=True)
    result.add_argument("--expected-probe-sha", required=True)
    result.add_argument("--algorithm-repo", type=Path, required=True)
    result.add_argument("--algorithm-sha", required=True)
    result.add_argument("--frontier-repo", type=Path, required=True)
    result.add_argument("--frontier-sha", required=True)
    result.add_argument("--deployment-image-id", required=True)
    result.add_argument("--execute-full-m2", action="store_true")
    return result


def main(argv: list[str] | None = None) -> int:
    args = parser().parse_args(argv)
    mode = "EXECUTE_FULL_M2" if args.execute_full_m2 else "PREPARE_ONLY"
    require(args.deployment_image_id == IMAGE_ID, "DEPLOYMENT_IMAGE_ID_MISMATCH")
    require(args.probe.is_file() and not args.probe.is_symlink(), "PROBE_MISSING_OR_UNSAFE")
    require(sha(args.probe) == args.expected_probe_sha, "PROBE_SHA_MISMATCH")
    source = {
        "algorithm": git_state(args.algorithm_repo.resolve(), args.algorithm_sha,
                               require_clean=args.execute_full_m2),
        "frontier": git_state(args.frontier_repo.resolve(), args.frontier_sha,
                              require_clean=args.execute_full_m2),
    }
    source["proof_source_identity"] = proof_source_identity_preflight(args.algorithm_sha)
    args.output.mkdir(parents=True, exist_ok=False)
    save(args.output / "source_identity.json", source)

    import rclpy
    import batch_attempt_contract as contract
    from c1_problem_reader import read_c1_problem
    from c3_batch_coordinator import C3BatchCoordinator
    from c3_controlled_request_adapter import (adapt_controlled_request,
        build_frozen_controlled_request, validate_c3_bound_request)
    from c3_full_m2_diagnostic import build_full_m2_diagnostic
    from c3_real_controlled_runner import C3RealControlledQueryRunner
    from fixed_map_source import restore_occupancy
    from planner_environment import ControlledPlannerEnvironment
    from reference_context import content_payload, identity, validate_context

    problem = read_c1_problem(args.problem)
    require(problem.problem_id ==
            "2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478",
            "FORMAL_PROBLEM_ID_MISMATCH")
    restore_occupancy(problem)
    rclpy.init()
    environment = coordinator = None
    pending_error = None
    result = {"schema": "tag_ch2_c3_2_2_c3_run_v1", "mode": mode,
              "status": "INCOMPLETE", "problem_id": problem.problem_id,
              "batch_created": False, "coordinator_run_called": False,
              "real_action_submitted": False, "l3_granted": False}
    try:
        environment = ControlledPlannerEnvironment(problem, args.output / "environment", args.probe)
        before, graph = environment.start()
        context, context_report = environment.establish(before, graph, controlled=True)
        validate_context(context, problem.directory, controlled=True)
        runtime, qualification = environment._controlled_pre_query_qualification(context)
        observed = environment.implementation()
        require(observed == runtime["implementation"] and
                identity(observed) == runtime["implementation_identity"],
                "PLANNER_IMPLEMENTATION_MISMATCH")
        first_meta, first_raw = environment.get_costmap()
        environment.spin(0.4)
        second_meta, second_raw = environment.get_costmap()
        expected_cost = contract.strict_json(context / "controlled_costmap_identity.json")
        require(first_raw == second_raw and
                identity(content_payload(first_meta, first_raw)) ==
                identity(content_payload(second_meta, second_raw)) == expected_cost["content_id"],
                "H0_PREFLIGHT_MISMATCH")

        plan = contract.create_batch_plan(problem.directory, context, str(uuid.uuid4()))
        contract.validate_batch_plan(plan, problem.directory, context)
        expected_edges = [(0, 1), (0, 2), (1, 2), (2, 1)]
        edges = [(item["source_node_id"], item["target_node_id"])
                 for item in plan["ordered_relations"]]
        require(plan["node_count"] == 3 and plan["legal_relation_count"] == 4 and
                edges == expected_edges, "FORMAL_M2_PLAN_INVALID")
        requests = []
        for relation in plan["ordered_relations"]:
            base = build_frozen_controlled_request(
                plan, relation["relation_index"], problem.directory, context)
            request = adapt_controlled_request(
                plan, base, relation["relation_index"], problem.directory, context)
            validate_c3_bound_request(plan, request, problem.directory, context)
            requests.append({"relation_index": relation["relation_index"],
                             "source_node_id": relation["source_node_id"],
                             "target_node_id": relation["target_node_id"],
                             "query_id": request["query_id"],
                             "attempt_id": request["attempt_id"]})
        require([item["query_id"] for item in requests] == [1, 2, 3, 4],
                "FORMAL_QUERY_ID_SEQUENCE_INVALID")
        runner = C3RealControlledQueryRunner(
            environment=environment, executable=args.probe,
            deployment_image_id=args.deployment_image_id, outer_timeout=90.0)
        require(type(runner) is C3RealControlledQueryRunner, "REAL_RUNNER_TYPE_INVALID")
        save(args.output / "non_executed_preview.json", {
            "classification": "NON_EXECUTED_PREFLIGHT", "plan": plan, "requests": requests})
        result.update({"reference_context_id": plan["reference_context_id"],
                       "context_directory": str(context), "context_validation": context_report,
                       "pre_query_qualification": qualification,
                       "planner_implementation_identity": runtime["implementation_identity"],
                       "planner_configuration_identity": runtime["configuration_identity"],
                       "probe_sha256": sha(args.probe), "h0_preflight": "PASS",
                       "planned_relations": requests, "runner_type": type(runner).__name__,
                       "runner_outer_timeout": runner.outer_timeout})
        if mode == "PREPARE_ONLY":
            result.update({"status": "PASS", "real_action_submitted": False})
        else:
            coordinator = C3BatchCoordinator.create_new(
                problem.directory, context, args.output / "batches", runner)
            result.update({"batch_created": True,
                           "batch_directory": str(coordinator.batch_dir)})
            started = time.monotonic()
            batch_result = coordinator.run(max_relations=None)
            query_wall_time_s = time.monotonic() - started
            diagnostic = build_full_m2_diagnostic(
                coordinator.batch_dir, args.algorithm_sha, query_wall_time_s, require_real=True)
            require(batch_result["committed_attempt_count"] == 4 and
                    batch_result["completed"] and not batch_result["recovery_required"] and
                    diagnostic["action_submission_count"] == 4 and
                    diagnostic["not_queried_count"] == 0,
                    "FULL_M2_BATCH_RESULT_INVALID")
            save(args.output / "c3_full_m2_query_diagnostic.json", diagnostic)
            result.update({"status": "PASS", "coordinator_run_called": True,
                           "real_action_submitted": True, "real_ros_verified": True,
                           "batch_result": batch_result, "query_wall_time_s": query_wall_time_s,
                           "diagnostic": diagnostic})
    except Exception as error:
        pending_error = error
        result.update({"status": "FAIL", "error": f"{type(error).__name__}: {error}"})
        if coordinator is not None:
            try:
                partial = build_full_m2_diagnostic(
                    coordinator.batch_dir, args.algorithm_sha, None, require_real=False)
                save(args.output / "c3_full_m2_query_diagnostic.json", partial)
                result["diagnostic"] = partial
            except Exception as summary_error:
                result["diagnostic_error"] = f"{type(summary_error).__name__}: {summary_error}"
    finally:
        if environment is not None:
            try:
                environment.close()
                result["cleanup"] = environment.cleanup_report
            except Exception as cleanup_error:
                result.update({"status": "FAIL",
                               "cleanup_error": f"{type(cleanup_error).__name__}: {cleanup_error}"})
                if pending_error is None:
                    pending_error = cleanup_error
        problem.assert_source_unchanged()
        save(args.output / "run_result.json", result)
        if rclpy.ok():
            rclpy.shutdown()
    print(json.dumps(result, indent=2, sort_keys=True))
    if pending_error is not None:
        raise pending_error
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
