# TAG_CH2-E2 STOP EVENT IDENTITY AND BOUNDED CURRENCY OBSERVABILITY P0

Status: COMPLETE (P0 implementation and all forced deterministic evidence are
complete; this does not authorize a real Bookstore run).

Implemented: independent Runner `run_id` in Explorer stop events; strict
Analyzer/Monitor `--run-id` validation; `NOT_AVAILABLE` fail-closed behavior;
Original-mode `NOT_APPLICABLE` session; strict stop reason categorization;
bounded Currency diagnostic constants and serialized bounds; historical C4
fixture path resolution.

No real ROS, Gazebo, Explorer Start, NavigateToPose, or ComputePathToPose was
run in this task. The real Bookstore pilot remains forbidden by the contract.

Evidence: `scripts/e1/test_analyze_e1_runtime.py`; isolated Jazzy Debug CTest
result: Explorer 11/11 and adapter 26/26 with the historical fixture mounted.
The producer-to-Analyzer-to-Monitor chain evidence is retained at
`/tmp/tag_ch2_p0_chain_evidence` (outside the repository). E1 identity Python
result: 17 passed. The broader host E1 collection remains environment-limited
by missing ROS Python APIs and is not claimed as a task regression pass.

Currency A/B was executed with the production deterministic ROS chain: A
serialized bounded diagnostics and B disabled only that serialization through
`currency_observability_enabled=false`. Decision status, recovery result,
matrix fields, navigation dispatch, and cleanup were semantically equal.
Evidence is retained at `/tmp/tag_ch2_p0_ab_a2` and `/tmp/tag_ch2_p0_ab_b2`.

RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS. Formal source, tests, scripts, reports,
and small evidence indexes are committed; Docker/ROS and the historical
fixture are external dependencies recorded in the cross-repository report.
ACCEPTANCE_EVIDENCE_INTEGRITY: PASS.
