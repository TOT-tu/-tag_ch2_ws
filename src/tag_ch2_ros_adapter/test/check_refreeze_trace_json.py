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

# PCC-1 T1/T3: this file is produced by a real run_decision_cycle invocation,
# then serialized with the production trace writers.  Validate structural types
# and the acceptance -> expiry revocation -> final-matrix transition.
with Path("tag_ch2_pcc1_audit.json").open("r", encoding="utf-8") as stream:
    pcc = json.load(stream, parse_constant=reject_constant)
decision = pcc["decision"]
assert isinstance(decision["final_matrix_revision"], int)
assert decision["final_matrix_revision"] == 2
assert len(decision["cost_update_trace"]) == 1
assert len(decision["revocation_trace"]) == 1
update = decision["cost_update_trace"][0]
revoke = decision["revocation_trace"][0]
assert all(isinstance(update[key], int) for key in ("freeze_id", "source", "target", "matrix_revision"))
assert all(isinstance(update[key], (int, float)) for key in ("cost_before", "cost_after"))
assert update["matrix_revision"] == 1
assert revoke["freeze_id"] == update["freeze_id"]
assert (revoke["source"], revoke["target"]) == (update["source"], update["target"])
assert revoke["old_cost"] == update["cost_after"]
assert revoke["new_cost"] == update["cost_before"]
assert revoke["matrix_revision"] == decision["final_matrix_revision"] == 2
assert isinstance(revoke["reason"], str) and revoke["reason"]
query = decision["query_trace"][0]
assert query["freeze_id"] == update["freeze_id"]
assert all(isinstance(query[key], int) for key in (
    "submitted_at_offset_ns", "completed_at_offset_ns", "used_at_offset_ns"))
assert query["submitted_at_offset_ns"] <= query["completed_at_offset_ns"] <= query["used_at_offset_ns"]
print("PASS PCC-1 T1/T3 production acceptance, revocation, revision, and lifecycle JSON")

# PCC-1 T2: incomplete lifecycle states use genuine JSON null rather than
# synthesized timestamps.  The complete row preserves the contractual order.
with Path("tag_ch2_pcc1_lifecycle.json").open("r", encoding="utf-8") as stream:
    lifecycle = json.load(stream, parse_constant=reject_constant)["query_trace"]
assert len(lifecycle) == 4
complete, unsubmitted, submitted_only, completed_not_used = lifecycle
assert complete["submitted"] is True
assert complete["submitted_at_offset_ns"] <= complete["completed_at_offset_ns"] <= complete["used_at_offset_ns"]
assert unsubmitted["submitted"] is False
assert unsubmitted["submitted_at_offset_ns"] is None
assert unsubmitted["completed_at_offset_ns"] is None
assert unsubmitted["used_at_offset_ns"] is None
assert submitted_only["submitted"] is True
assert isinstance(submitted_only["submitted_at_offset_ns"], int)
assert submitted_only["completed_at_offset_ns"] is None
assert submitted_only["used_at_offset_ns"] is None
assert isinstance(completed_not_used["submitted_at_offset_ns"], int)
assert isinstance(completed_not_used["completed_at_offset_ns"], int)
assert completed_not_used["used_at_offset_ns"] is None
assert completed_not_used["submitted_at_offset_ns"] <= completed_not_used["completed_at_offset_ns"]
print("PASS PCC-1 T2 production query lifecycle null and ordering semantics")
