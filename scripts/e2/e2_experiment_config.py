#!/usr/bin/env python3
"""Single source of truth for E2 pilot algorithm configurations."""
from __future__ import annotations
import json
from pathlib import Path

PILOT_COMMON = {"max_candidates": 12, "planning_horizon": 4, "dp_budget": 32, "phase1_alpha": 0.4, "use_sim_time": True}
SCENES = ("bookstore", "corridor")
ALGORITHMS = {
    "ORIGINAL_MRTSP": {**PILOT_COMMON, "mode": "original_mrtsp", "query_budget": None},
    "HEURISTIC_DP_ONLINE": {**PILOT_COMMON, "mode": "tag_ch2_refinement", "query_budget": 0},
    "TWO_STAGE_OURS_ONLINE": {**PILOT_COMMON, "mode": "tag_ch2_refinement", "query_budget": 3},
}

def validate_config(config: dict) -> dict:
    if config.get("schema") != "tag_ch2_e2_pilot_configuration_v1": raise ValueError("E2_CONFIGURATION_SCHEMA_INVALID")
    if set(config.get("algorithms", {})) != set(ALGORITHMS): raise ValueError("E2_ALGORITHM_SET_INVALID")
    if tuple(config.get("scenes", SCENES)) != SCENES: raise ValueError("E2_SCENE_SET_INVALID")
    for algorithm_id, expected in ALGORITHMS.items():
        actual = config["algorithms"][algorithm_id]
        for key in ("mode", "max_candidates", "planning_horizon", "dp_budget", "phase1_alpha"):
            if actual.get(key) != expected[key]: raise ValueError(f"E2_PARAMETER_MISMATCH:{algorithm_id}:{key}")
        if algorithm_id == "HEURISTIC_DP_ONLINE" and actual.get("query_budget") != 0: raise ValueError("HEURISTIC_QUERY_BUDGET_NOT_ZERO")
    return config

def write_default(path: Path) -> None:
    payload = {"schema": "tag_ch2_e2_pilot_configuration_v1", "configuration_status": "PILOT_CONFIGURATION", "algorithms": ALGORITHMS, "scenes": list(SCENES),
               "coverage_target_percent": 90.0, "exploration_time_limit_s": None, "wall_time_safety_limit_s": None,
               "resource_limits": {"decision_requests": None, "planner_submissions": None, "navigate_submissions": None}}
    path.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n", encoding="utf-8")
