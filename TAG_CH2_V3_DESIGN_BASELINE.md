# TAG_CH2-V3-A-C-COMPETITION-SENSITIVITY-DEVELOPMENT

## Design baseline before implementation

日期：2026-12-15（Asia/Shanghai）
状态：`IN_PROGRESS（开发中，尚未交付）`

### Git identity

- Algorithm baseline: V2 delivered commit `15a370dbe28f139d9707dd60c5f2651041986b7d`.
- New branch: `feature/tag-ch2-competition-sensitivity-v3`.
- The local V2 object and the last previously verified V2 remote SHA are identical. A fresh remote read/push is currently blocked by GitHub credential/network errors and remains a stage-delivery gate.
- `main` is not modified.

### Existing strategy identities and boundaries

- `LEGACY_TWO_STAGE_OURS_V1`: existing two-stage prefix policy; its offline identity and historical outputs must remain unchanged.
- `PAPER_LAYERED_OURS_V2`: V2 risk/sensitivity layered policy; its production entry and 312-record offline evidence must remain unchanged.
- Planned new identity: `COMPETITION_SENSITIVITY_V3`, with explicit ablations `COMPETITION_ONLY_V3`, `V3_INCUMBENT_SENS_ONLY`, and diagnostic `V3_RISK_AUGMENTED`. None may overwrite V1/V2 outputs.

### Current production data path

- `compute_first_target_competition()` in `src/tag_ch2_path_refinement/src/tag_ch2_competition.cpp` computes every finite first-target cost with the existing reverse DP and deterministic tie handling. `FirstTargetCompetition` currently exposes costs, selected first target, tied first targets, one reconstructed selected sequence, and exact-K availability.
- `compute_fixed_first_cost_forward()` provides an independent fixed-first forward reference suitable for small-problem cross-checks.
- `compute_edge_sensitivity()` and `compute_edge_envelopes()` provide the existing single-edge non-negative perturbation sensitivity and `SensitivityState` classification.
- `select_next_query()` in `tag_ch2_query_selection.cpp` is the formal selector invoked by `run_decision_cycle()`. Legacy and V2 policy dispatch already occurs at this entry. V2 currently ranks its own candidate domain and may use risk; V3 must be a separate policy and must not read risk for its base selection.
- `run_decision_cycle()` owns freeze identity, query budget, DP budget, attempted/admitted edge state, query submission, admission, matrix updates, currency checks, refreeze handling, and final output. V3 must use this path rather than an offline-only implementation.
- The offline evaluator currently dispatches `OfflineStrategy` through `run_decision_cycle()` with `FixedReferenceDecisionOracle`; it must be extended without exposing `reference_costs` to strategy-facing input.

### V3 implementation plan

1. **V3-A:** extend competition output with explicit incumbent/competitor first targets, finite costs/gap, both reconstructed sequences, tied/no-competitor state, freeze/matrix/candidate/profile provenance, and directed shared/incumbent-only/competitor-only relation classification. Reuse one reverse-DP result and add small exact/enumeration cross-checks.
2. **V3-B:** add `COMPETITION_SENSITIVITY_V3` policy. Build incumbent sensitivity and competitor-verification pools from the current competition result; use sensitivity for the incumbent pool, structural importance for the competitor pool, deterministic alternating scheduling, and full re-evaluation after every admitted query. Do not compute or consume environmental risk in the base policy.
3. **V3-C:** add independent offline strategy identities, fixed budgets `{0,1,2,3,6}`, complete frozen 26-Problem evaluation, per-query traces, fair paired metrics, leakage negative test, and the required ablations. Keep all previous V1/V2 directories and records immutable.

### Planned files and tests

- Likely production interfaces: `tag_ch2_competition.hpp/.cpp`, `tag_ch2_query_selection.hpp/.cpp`, `tag_ch2_decision_cycle.hpp/.cpp`, and `tag_ch2_offline_evaluator.hpp/.cpp`.
- V3-A tests: `test_tag_ch2_competition_structure` plus existing competition tests for M/K edge cases, directed relation classification, exact-K feasibility, tie/no-competitor behavior, revision provenance, and no reference-matrix access.
- V3-B tests: `test_tag_ch2_competition_query_policy`, extensions to query-selection and decision-cycle tests for role scheduling, risk invariance, budget/deadline/DP exhaustion, post-query re-competition, no duplicate submissions, and legacy/V2 parity.
- V3-C tests/scripts: formal offline entry-point check, leakage negative test, complete-output schema/coverage checks, paired metrics and ablation audit, Python syntax checks, 17-test CTest regression, 800-record historical regression, and V2 312-record equivalence check.
- Delivery documents/evidence: `TAG_CH2_V3_A_REPORT.md`, `TAG_CH2_V3_B_REPORT.md`, `TAG_CH2_V3_C_REPORT.md`, `TAG_CH2_V3_TEST_MATRIX.md`, configuration and summary CSV/JSON files, query traces, flip analyses, competition diagnostics, ablation results, and `TAG_CH2_V3_FINAL_REPORT.md` in an independent dated directory.

### Safety gates preserved

- No real ROS, Gazebo, Nav2, Explorer, Planner Action, NavigateToPose, or new scientific Episode is authorized.
- No Explorer source, Currency safety gate, path-result source authentication, historical reference cost, V1/V2 strategy, or historical experiment evaluation rule may be modified.
- `ONLINE_ESTIMATE` cannot become `B3_CURRENT`; untrusted failures cannot become explicit unreachable; strict certification cannot use non-strict V3 estimates.
- All V3 strategy-visible inputs must exclude complete reference costs and reference-derived flip labels. Reference data is evaluation-only.
- Every phase requires actual tests, scoped staged changes, a recovery commit, ordinary push, and remote SHA verification. If remote credentials remain unavailable, the affected phase remains `INCOMPLETE/BLOCKED` and the next phase must not be claimed as delivered.
