#!/usr/bin/env python3
import json
from pathlib import Path

def reject_constant(value):
    raise ValueError(f"non-finite JSON constant: {value}")

path = Path("tag_ch2_refreeze_trace.json")
with path.open("r", encoding="utf-8") as stream:
    document = json.load(stream, parse_constant=reject_constant)

trace = document["refreeze_trace"]
assert len(trace) == 2
success, failure = trace
assert success["decision_id"] == 77
assert success["old_freeze_id"] == 1
assert success["new_freeze_id"] == 2
assert success["trigger_stage"] == "POST_QUERY_CURRENCY_CHECK"
assert success["old_session_id"] == success["new_session_id"] == "session-a"
assert success["old_batch_id"] == 11 and success["new_batch_id"] == 12
assert success["submitted_q_before"] == success["submitted_q_after"] == 1
assert success["dp_count_before"] == success["dp_count_after"] == 3
assert success["phase1_used_before"] == success["phase1_used_after"] == 1
assert success["requested_at_steady_ns"] == 100
assert success["completed_at_steady_ns"] == 200
assert success["result"] == "ACQUIRED"
assert success["activation_result"] == "ACTIVATED"
assert failure["new_freeze_id"] is None
assert failure["new_session_id"] is None
assert failure["new_batch_id"] is None
assert failure["result"] == "DEADLINE_EXPIRED"
assert failure["activation_result"] is None
print("PASS production refreeze_trace JSON structure and null semantics")

with Path("tag_ch2_c2_audit.json").open("r", encoding="utf-8") as stream:
    c2 = json.load(stream, parse_constant=reject_constant)
decision = c2["decision"]
assert decision["final_matrix_revision"] == 0
assert decision["last_cost_update_freeze_id"] == 1
assert decision["last_cost_update_matrix_revision"] == 1
assert [item["freeze_id"] for item in decision["query_trace"]] == [1, 2]
assert decision["query_trace"][0]["source"] == decision["query_trace"][1]["source"] == 0
assert decision["query_trace"][0]["target"] == decision["query_trace"][1]["target"] == 1
assert [item["freeze_id"] for item in decision["cost_update_trace"]] == [1, 2]
assert [item["freeze_id"] for item in c2["action_diagnostics"]] == [1, 2]
print("PASS cross-freeze query/cost/action identity JSON and strict parsing")
