# TAG_CH2-EXPERIMENT1-2 REAL DATA OFFLINE EVALUATION

**Status:** `EXPERIMENT1_2_REAL_DATA_EVALUATION_COMPLETE_PENDING_GPT_REVIEW`

This report uses the frozen historical M3/M6 evidence and the eight fixed batch Problems. No ROS, Gazebo, Explorer, NavigateToPose, ComputePathToPose, C1, C2, or C3 query was issued in this task.

## Data and semantics

- Unified dataset: 10 Problems / 240 directed relations (`M^2`).
- Expected statuses checked: 220 `SUCCESS`, 20 `NO_VALID_PATH`, 0 `TIMEOUT`, 0 `UNKNOWN`.
- `NO_VALID_PATH` consumes one offline query budget unit, returns no finite cost, and leaves the Working Matrix unchanged. No large finite sentinel is used.
- Historical and new evidence remain non-L3; source map association remains `NOT_VERIFIED`.

## Evaluation boundary

The production C++ offline evaluator is reused for all seven methods and exposes the reference matrix only through `FixedReferenceDecisionOracle`. Full Reference is an evaluation upper bound, not a budget-fair online method. `decision_output_available` is kept separate from `decision_quality_verified`; this run does not establish thesis-level superiority.

Risk features were computed with the existing C++ risk worker from `ORIGINAL_FROZEN_INPUT` C1 occupancy/raw costmap. The controlled C2 input variant was not run because the delivered C2 map contents are not available as readable offline artifacts; it is not silently treated as equivalent.

## Results

Two-stage Ours does **not** show a consistent advantage over Heuristic on this fixed real-data replay. At Bq=0 both are 0.60 agreement; at Bq=1 Ours is 0.70 versus Heuristic 0.60; at Bq=2 Ours is 0.60 versus 0.60; at Bq=3 Ours is 0.30 versus 0.60; and at Bq=6 Ours is 0.60 versus 0.60. This is descriptive evidence from 10 Problems / 5 Episodes, not a thesis-level superiority claim.

See the machine-readable CSV/JSON files and `figures/`. Reported averages are Problem-level summaries, not independent Episode samples; Random seeds are repeated runs of Random, not additional environments.

## Acceptance evidence

- `RUNTIME_DEPENDENCY_GIT_COVERAGE`: `PASS` for this offline task; no runtime dependency was started.
- `ACCEPTANCE_EVIDENCE_INTEGRITY`: `PASS` for the unified records and hashes generated here; formal L3/reference-matrix qualification remains false.
- Current evidence supports offline replay and descriptive analysis only. It does not support a claim that Two-stage Ours is superior or that all historical decisions remain optimal on an updated map.
- Source and binary identities are recorded in `TAG_CH2_EXPERIMENT1_2_SOURCE_IDENTITY.json`; the recorded repository HEAD is the pre-delivery base, while the committed diff is identified by the final Git SHA.
