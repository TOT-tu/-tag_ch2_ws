# TAG_CH2-D0-EVAL-OFFLINE-STRATEGY-EVALUATOR

## 1. Status and boundary

`COMPLETE`

Final classification:

- `OFFLINE_STRATEGY_EVALUATOR_IMPLEMENTED`
- `HISTORICAL_M2_TECHNICAL_EVALUATION_COMPLETED`

This D0-EVAL task is separate from the frozen D0 technical contract. It changed no existing production algorithm semantics and started no ROS, Gazebo, Nav2, Explorer, or C1 Exporter process. It submitted no `ComputePathToPose` or `NavigateToPose` action and created no formal pilot, L3 qualification, or risk export.

The historical result is `HISTORICAL_REAL_INPUT_TECHNICAL_EVAL`. `CAPTURE_METADATA_STATUS=UNRESOLVED`, `DATASET_ADMISSION=NOT_GRANTED`, and `FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED` remain unchanged.

## 2. Implementation

The new shared C++ module `tag_ch2_offline_evaluator.hpp/.cpp` provides:

- an edge-addressed `FixedReferenceDecisionOracle` that reveals only the requested reference edge;
- a common immutable fixed problem, working-matrix update, query trace, and reference metric interface;
- `HEURISTIC_DP`, `RANDOM`, `RISK_ONLY`, `SENSITIVITY_ONLY`, `ONE_STAGE_ADAPTIVE`, `TWO_STAGE_OURS`, and `FULL_QUERY_REFERENCE`;
- fixed-first reference costs, tied optimal first-target set, first-target consistency, decision loss, relative loss, and reference sequence cost.

The CLI `tag_ch2_offline_strategy_evaluator` receives a verified tab-separated input. `d_eval_prepare_input.py` uses the formal C1 loader and existing C3/C4 evidence verification before separating strategy fields from evaluator-only reference fields. `d_eval_run.py` executes and reparses the experiment matrix. It refuses output overwrite and checks source hashes before and after evaluation.

Existing production behavior was reused rather than reimplemented:

- `run_decision_cycle()` and `select_next_query()` for One-stage and Two-stage;
- `DpBudgetExecutor::solve_first_target()` and `evaluate_edge_sensitivity()`;
- `record_query_submitted()` and `apply_admitted_cost()`;
- `compute_first_target_competition()` and `compute_fixed_first_cost_forward()`.

`ONE_STAGE_ADAPTIVE` sets `phase1_alpha=0.0`; its trace contains no phase-1 query. `TWO_STAGE_OURS` calls the production decision cycle unchanged, and the non-trivial synthetic case exercised both phases. Internally the replay Oracle uses the production admission contract, while all public outputs use `query_source=OFFLINE_REFERENCE_REPLAY` and `admission_status=OFFLINE_REFERENCE_REPLAY_ACCEPTED`; no offline lookup is labelled as real B3/Nav2 evidence.

## 3. Budget and information isolation

All finite-budget strategies use only unqueried edges on the current optimal sequence. Random normalizes that set before seeded sampling. Every authorized edge lookup consumes one query; duplicate and illegal edges are rejected. Only the requested edge is copied from the reference matrix to `C_work`.

The first baseline DP is recorded separately. `additional_dp_budget_units` uses the existing `DpBudgetExecutor` unit: each uncached working-matrix optimization or edge-sensitivity evaluation consumes one unit; cache hits do not. Sensitivity selection reserves a unit for post-update optimization. The evaluator never exceeded `B_q` or `B_dp`, including synthetic `B_dp={0,1,2}` cases.

The hidden-reference counterexample changed an unqueried reference edge while holding all strategy-visible inputs fixed; all zero-budget competing strategies retained the same decision and performed no query. Full-query reference is computed separately and is not included in the finite-budget ranking.

## 4. DE test matrix

| Test | Actual command/evidence | Result |
|---|---|---|
| DE-T1 | Jazzy Debug `test_tag_ch2_offline_evaluator`; independent permutation enumeration, unique/tied optimum and finite-horizon cases | PASS |
| DE-T2 | Same CTest; edge lookup, duplicate/illegal rejection, hidden-reference counterexample and query/DP budgets | PASS |
| DE-T3 | Same CTest plus affected core CTests; seven strategies, phase behavior and production Two-stage parity | PASS |
| DE-T4 | `d_eval_prepare_input.py` and `d_eval_run.py` in the fixed Jazzy image; 142 historical runs | PASS |
| DE-T5 | `test_d_eval.py`, repeated seeded runs, source hash fences, output reparse and no-overwrite rejection | PASS |

Fixed build environment:

- image: `autonomous-exploration-benchmark:jazzy-harmonic`;
- image ID: `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`;
- `CMAKE_BUILD_TYPE=Debug`, `BUILD_TESTING=ON`, compile database checked with `NDEBUG_NOT_DEFINED`;
- affected CTests: competition, online-decision, query-selection, decision-cycle, offline-evaluator: 5/5 PASS.

The first container command stopped before building because `set -u` was incompatible with the ROS setup script. The retry removed only that shell option. A later input-verification attempt stopped at Git `safe.directory`; the final retry registered the read-only mount and passed. All failure and retry logs remain in the external evidence directory.

## 5. Historical M=2 technical result

Identities:

- Problem: `2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`
- Reference Context: `0920e0f836a0fe42e225b65ffbe6a8a1984b2bf114b56241d0043fb5b6f84b9c`
- Reference Matrix: `cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae`
- `M=2`, `K=2`, legal directed edges exactly `{0→1,0→2,1→2,2→1}`.

The heuristic and full-reference optimal first target are both 1. Full-reference fixed-first costs are:

- `J_ref(1)=4.068376317231619`
- `J_ref(2)=6.366610980479785`

Selected representative A-policy results (B produced the same query sequences):

| Strategy | Bq | Query order | First | Decision loss | Queries | Additional DP units | Stop |
|---|---:|---|---:|---:|---:|---:|---|
| RISK_ONLY | 1 | 1→2 | 2 | 2.298234663248166 | 1 | 1 | budget exhausted |
| RISK_ONLY | 4 | 1→2,2→1,0→1,0→2 | 1 | 0 | 4 | 4 | budget exhausted |
| SENSITIVITY_ONLY | 1 | 0→1 | 2 | 2.298234663248166 | 1 | 3 | budget exhausted |
| SENSITIVITY_ONLY | 4 | 0→1,0→2,1→2 | 1 | 0 | 3 | 8 | no candidate |
| ONE_STAGE_ADAPTIVE | 1 | 1→2 | 2 | 2.298234663248166 | 1 | 3 | budget exhausted |
| ONE_STAGE_ADAPTIVE | 4 | 1→2,2→1,0→1,0→2 | 1 | 0 | 4 | 10 | budget exhausted |
| TWO_STAGE_OURS | 1 | 0→1 | 2 | 2.298234663248166 | 1 | 1 | budget exhausted |
| TWO_STAGE_OURS | 4 | 0→1,2→1,0→2,1→2 | 1 | 0 | 4 | 8 | budget exhausted |

Random used seeds 0–19 for every `B_q∈{0,1,2,3,4}`. At `B_q=2`, its mean decision loss was `0.6894703989744497`; this is repeated strategy execution on one fixed problem, not 20 independent real cases. A/B risk scores differ numerically but preserve the relevant rankings in this M=2 problem, so their query processes were identical. No strategy advantage or risk validity conclusion is inferred.

## 6. Evidence and open issues

Git evidence is in `TAG_CH2_D0_EVAL_OFFLINE_STRATEGY_EVALUATOR_ARTIFACTS/`; the final historical evaluation, prepared inputs, and binary remain at `/home/robot/TAG_CH2_D0_EVAL_OFFLINE_20261125_R2`. The current direct-production-parity CTest log is at `/home/robot/TAG_CH2_D0_EVAL_OFFLINE_20261125_R3_TEST`. The earlier directory without `_R2` preserves the two bounded environment-failure attempts and is not an acceptance source.

`TAG_CH2_OPEN_ISSUES.md` now records the D0-EVAL boundary and the requested PA/B/CP states. It also records the evidence erratum: `exporter_failure_diagnosis.json` mixed a new engineering summary into `r12_original`; therefore the historical R12 explanation is only `SUPPORTED_FAILURE_MECHANISM`, not a fully determined root cause. Original evidence was not rewritten.

No new deterministic core-mathematics issue was found. OI-08 remains open because one historical M=2 problem cannot establish risk validity, statistical advantage, or exploration-time improvement.

## 7. Git dependency coverage

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

The formal entries are the C++ module/CLI, CMake registration, Python verifier/runner/evidence collector, C++ and Python tests, compact artifacts, report, result JSON, and issue ledger. All are included in the authorized Git scope. Historical map/reference/risk sources, the Jazzy Docker image, full logs, and the Debug binary remain external; their paths and content identities are recorded. No repository-external self-written script is required for reproduction.

Recommended next stage: `EXPLORER-READINESS-RECOVERY`. This task did not enter D1, D2, E1, E2, C4-3-C2-B, or new pilot capture.
