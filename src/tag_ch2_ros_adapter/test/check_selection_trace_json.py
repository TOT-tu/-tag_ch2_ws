#!/usr/bin/env python3
"""Strictly parse production selection_trace JSON and reject non-standard numbers."""
import json
from pathlib import Path


def reject_constant(value):
    raise ValueError(f"non-standard JSON numeric constant: {value}")


with Path("tag_ch2_selection_trace.json").open(encoding="utf-8") as stream:
    document = json.load(stream, parse_constant=reject_constant)

record = document["selection_trace"][0]
assert record["critical_delta"] is None
assert record["sensitivity_score"] is None
assert record["risk_score"] == 0.25
candidate = record["phase2_candidates"][0]
assert candidate["critical_delta"] is None
assert candidate["priority_score"] is None
assert candidate["priority_tier"] is None
assert candidate["risk_score"] == 0.5
print("selection trace strict JSON parse passed")
