# Lightweight Currency Controlled Validation Test Evidence

## Test matrix

| Test | Status | Evidence |
|---|---|---|
| T5 Candidate identity change | PASS | Production `same_frozen_source_identity()` and controlled Decision test reject changed candidate batch identity |
| T6 Planner qualification | NOT_RUN | Current Jazzy ROS Adapter `admit_cost()` fixture unavailable in this host; no false PASS claimed |
| T7 Working Matrix/Final DP provenance | PASS | Strict stale case has no selected target; test-only Lightweight records `FINAL_DP_RESULT` and Working revision explicitly |
| Strict/Lightweight/No Raw Gate comparison | PASS | Same candidate pool, Planner response, identity and query budget; output/quality separated |

## Executed commands

```text
cmake --build build/tag_ch2_a4 --target test_tag_ch2_lightweight_currency_controlled -j2
build/tag_ch2_a4/test_tag_ch2_lightweight_currency_controlled
STRICT decision_output_available=false decision_quality_verified=false
LIGHTWEIGHT decision_output_available=true decision_quality_verified=false
NO_RAW_GATE decision_quality_verified=false REFERENCE_NOT_AVAILABLE
PASS T5_IDENTITY_AND_T7_MATRIX_PROVENANCE
PASS CONTROLLED_OUTPUT_RATE_CONTRAST_WITHOUT_PRODUCTION_CHANGE

ctest --test-dir build/tag_ch2_a4 -R 'test_tag_ch2_(lightweight_currency_controlled|query_selection|online_decision|decision_cycle)$' --output-on-failure
100% tests passed, 4 tests passed
```

Additional current-core tests `query_selection`, `online_decision`, `decision_cycle` passed. T6 remains `NOT_RUN_CURRENT_ROS_BUILD_BLOCKED`: configuring the current ROS Adapter stopped at missing `nav2_msgs` on the Humble host. Using an old ROS Adapter binary would not prove the current source.

## Interpretation

The controlled Lightweight result demonstrates only a test-strategy liveness contrast. It does not authorize production admission, does not certify Planner quality, and does not establish a reference-optimal first target.
