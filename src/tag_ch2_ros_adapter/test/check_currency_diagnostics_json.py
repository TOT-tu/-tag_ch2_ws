#!/usr/bin/env python3
"""Parse JSON emitted by the production currency serializer and validate E1/E2."""

import json
from pathlib import Path


def load(name):
    with Path(name).open(encoding="utf-8") as stream:
        return json.load(stream)


def check_common(document):
    records = document["currency_diagnostics"]
    assert isinstance(records, list) and records
    assert isinstance(document["currency_diagnostics_truncated"], bool)
    assert isinstance(document["dropped_currency_observation_count"], int)
    for record in records:
        assert isinstance(record["observation_sequence"], int)
        assert isinstance(record["event"], str)
        assert isinstance(record["steady_offset_from_freeze_ns"], int)
        assert isinstance(record["full_currency_observed"], bool)
        assert isinstance(record["decision_hard_invalid"], bool)
        if record["full_currency_observed"]:
            assert isinstance(record["full_currency_status"], str)
            for key in (
                "occupancy_changed", "raw_cost_changed", "candidate_changed",
                "epoch_changed", "geometry_incompatible", "endpoints_changed",
                "explorer_params_changed", "local_params_changed",
                "planner_config_changed", "fence_changed", "source_missing",
            ):
                assert isinstance(record[key], bool)
            for key in (
                "before_epoch", "after_epoch", "before_occupancy_receive",
                "after_occupancy_receive", "before_occupancy_content",
                "after_occupancy_content", "before_cost_receive",
                "after_cost_receive", "before_cost_content",
                "after_cost_content", "before_candidate_receive",
                "after_candidate_receive",
            ):
                assert isinstance(record[key], int)
            assert isinstance(record["reasons"], list)
            assert all(isinstance(reason, str) for reason in record["reasons"])
        else:
            assert record["full_currency_status"] is None


current = load("tag_ch2_e1_current.json")
check_common(current)
current_record = current["currency_diagnostics"][0]
assert current_record["full_currency_observed"] is True
assert current_record["full_currency_status"] == "CURRENT"
assert current_record["decision_hard_invalid"] is False
assert current_record["observation_sequence"] == 1

raw_cost = load("tag_ch2_e1_raw_cost.json")
check_common(raw_cost)
changed = raw_cost["currency_diagnostics"][-1]
assert changed["raw_cost_changed"] is True
assert changed["decision_hard_invalid"] is True
assert changed["full_currency_status"] in ("STALE", "INDETERMINATE")
assert isinstance(changed["before_cost_content"], int)
assert isinstance(changed["after_cost_content"], int)
assert any("raw" in reason.lower() or "cost" in reason.lower()
           for reason in changed["reasons"])

identity = load("tag_ch2_e2_identity_mismatch.json")
check_common(identity)
mismatch = identity["currency_diagnostics"][0]
assert mismatch["event"] == "CURRENCY_IDENTITY_MISMATCH"
assert mismatch["full_currency_observed"] is False
assert mismatch["full_currency_status"] is None
assert mismatch["decision_hard_invalid"] is True
assert "before_epoch" not in mismatch
assert "after_epoch" not in mismatch
assert "reasons" not in mismatch

print("currency diagnostics JSON parse checks passed: E1-A, E1-B, E2")
