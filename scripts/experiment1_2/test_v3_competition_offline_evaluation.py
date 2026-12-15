#!/usr/bin/env python3
"""Acceptance checks for the generated V3-C offline evidence directory."""
from __future__ import annotations

import csv
import json
import unittest
from collections import Counter
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "TAG_CH2_V3_COMPETITION_EVALUATION_20261215"
STRATEGIES = {
    "HEURISTIC_DP", "SENSITIVITY_ONLY", "PAPER_LAYERED_OURS_V2",
    "COMPETITION_ONLY_V3", "V3_INCUMBENT_SENS_ONLY",
    "COMPETITION_SENSITIVITY_V3", "V3_RISK_AUGMENTED", "FULL_QUERY_REFERENCE",
}
BUDGETS = {0, 1, 2, 3, 6}


class V3CompetitionOfflineEvidenceTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.config = json.loads((OUT / "TAG_CH2_V3_C_CONFIG.json").read_text())
        cls.summary = json.loads((OUT / "TAG_CH2_V3_C_SUMMARY.json").read_text())
        cls.runs = [json.loads(line) for line in
                    (OUT / "TAG_CH2_V3_C_RUNS.jsonl").read_text().splitlines()]
        with (OUT / "TAG_CH2_V3_C_METRICS_BY_STRATEGY.csv").open(encoding="utf-8") as stream:
            cls.metrics = list(csv.DictReader(stream))

    def test_coverage_and_identities(self):
        self.assertEqual(self.config["planned_run_count"], 1040)
        self.assertEqual(len(self.runs), 1040)
        self.assertEqual({r["strategy_id"] for r in self.runs}, STRATEGIES)
        self.assertEqual({int(r["query_budget"]) for r in self.runs}, BUDGETS)
        self.assertEqual(len({r["problem_id"] for r in self.runs}), 26)
        self.assertTrue(all(r["result"]["query_source"] == "OFFLINE_REFERENCE_REPLAY" for r in self.runs))

    def test_budgets_and_trace_counts(self):
        for row in self.runs:
            result = row["result"]
            self.assertLessEqual(result["queries_used"], int(row["query_budget"]))
            self.assertLessEqual(result["additional_dp_budget_units"], 32)
            self.assertEqual(result["queries_used"], len(result["query_trace"]))
            self.assertEqual(
                result["unique_queried_relations"],
                len({(q["source_node_id"], q["target_node_id"]) for q in result["query_trace"]}),
            )

    def test_v3_trace_roles_and_base_risk_boundary(self):
        v3 = [r["result"] for r in self.runs if r["strategy_id"] == "COMPETITION_SENSITIVITY_V3"]
        self.assertTrue(any(
            t.get("query_role") == "INCUMBENT_SENSITIVITY"
            for r in v3 for t in r["selection_trace"]))
        self.assertTrue(any(
            t.get("query_role") == "COMPETITOR_VERIFICATION"
            for r in v3 for t in r["selection_trace"]))
        base_risk_values = [
            t.get("risk_score") for r in self.runs
            if r["strategy_id"] in {"COMPETITION_ONLY_V3", "V3_INCUMBENT_SENS_ONLY", "COMPETITION_SENSITIVITY_V3"}
            for t in r["result"]["selection_trace"]
        ]
        self.assertTrue(all(value is None for value in base_risk_values))
        augmented_risk_values = [
            t.get("risk_score") for r in self.runs if r["strategy_id"] == "V3_RISK_AUGMENTED"
            for t in r["result"]["selection_trace"] if t.get("risk_score") is not None
        ]
        self.assertTrue(augmented_risk_values)

    def test_leakage_and_no_real_runtime(self):
        self.assertEqual(self.summary["status"], "PASS")
        self.assertEqual(self.summary["leakage_test"]["status"], "PASS")
        self.assertEqual(self.config["real_ros_starts"], 0)
        self.assertEqual(self.config["real_planner_queries"], 0)
        self.assertEqual(self.config["new_scientific_episodes"], 0)

    def test_metric_grid(self):
        self.assertEqual(len(self.metrics), len(STRATEGIES) * len(BUDGETS))
        self.assertEqual(
            Counter((r["strategy_id"], int(r["query_budget"])) for r in self.metrics),
            Counter({(strategy, budget): 1 for strategy in STRATEGIES for budget in BUDGETS}),
        )


if __name__ == "__main__":
    unittest.main()
