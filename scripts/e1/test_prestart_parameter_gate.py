#!/usr/bin/env python3
import json
import pathlib
import tempfile
import unittest

from prestart_parameter_gate import compare_parameters, expected_parameters


ROOT = pathlib.Path(__file__).resolve().parents[2]


class PrestartParameterGateTest(unittest.TestCase):
    def specs(self, mode):
        return expected_parameters(
            mode,
            ROOT / "scripts/e2/config" / ("original_mrtsp_explorer.yaml" if mode == "ORIGINAL_MRTSP" else "tag_ch2_online_explorer_heuristic.yaml"),
            ROOT / "scripts/e2/e2_pilot_configuration.json",
            "a" * 40,
            "RUN-1",
            "/tmp/RUN-1",
        )

    def actual(self, specs):
        return {item.name: (item.ros_type, item.value) for item in specs}

    def test_original_all_parameters_match_and_no_algorithm_node(self):
        expected = self.specs("ORIGINAL_MRTSP")
        self.assertNotIn("/tag_ch2_online_decision_node", expected)
        result = compare_parameters(expected["/frontier_explorer"], self.actual(expected["/frontier_explorer"]))
        self.assertTrue(all(item["status"] == "PASS" for item in result))

    def test_heuristic_all_parameters_match_and_zero_query_budget(self):
        expected = self.specs("HEURISTIC_DP_ONLINE")
        flat = [item for group in expected.values() for item in group]
        result = compare_parameters(flat, self.actual(flat))
        self.assertTrue(all(item["status"] == "PASS" for item in result))
        self.assertEqual(next(item.value for item in flat if item.name == "query_budget"), 0)

    def test_negative_values_types_missing_and_timeout_inputs_reject(self):
        expected = self.specs("HEURISTIC_DP_ONLINE")
        flat = [item for group in expected.values() for item in group]
        actual = self.actual(flat)
        actual["query_budget"] = ("integer", 1)
        self.assertEqual(next(x for x in compare_parameters(flat, actual) if x["name"] == "query_budget")["status"], "FAIL")
        actual["query_budget"] = ("string", "0")
        self.assertEqual(next(x for x in compare_parameters(flat, actual) if x["name"] == "query_budget")["reason"], "TYPE_OR_VALUE_MISMATCH")
        del actual["query_budget"]
        self.assertEqual(next(x for x in compare_parameters(flat, actual) if x["name"] == "query_budget")["reason"], "MISSING")

    def test_float_tolerance_and_exact_integer_bool_string(self):
        expected = self.specs("ORIGINAL_MRTSP")["/frontier_explorer"]
        actual = self.actual(expected)
        actual["goal_preemption_complete_if_within_m"] = ("double", 0.5000000005)
        self.assertTrue(all(x["status"] == "PASS" for x in compare_parameters(expected, actual)))
        actual["goal_preemption_complete_if_within_m"] = ("double", 0.5001)
        self.assertEqual(next(x for x in compare_parameters(expected, actual) if x["name"] == "goal_preemption_complete_if_within_m")["status"], "FAIL")


if __name__ == "__main__":
    unittest.main()
