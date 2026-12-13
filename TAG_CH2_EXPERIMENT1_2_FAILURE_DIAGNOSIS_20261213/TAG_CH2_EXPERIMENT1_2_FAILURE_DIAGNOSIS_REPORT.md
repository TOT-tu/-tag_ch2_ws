# TAG_CH2-EXPERIMENT1-RISK-CLOSEOUT-AND-EXPERIMENT2-FAILURE-DIAGNOSIS-V1

**Status:** `EXPERIMENT1_2_FAILURE_DIAGNOSIS_COMPLETE_PENDING_GPT_REVIEW`

## 1. Boundary and evidence identity

This is an offline diagnosis of the frozen 10-Problem / 240-relation evidence. No Gazebo, Explorer, Start, NavigateToPose, ComputePathToPose, new C1/C2/C3 query, or formal exploration was executed. The Algorithm identity used for this diagnosis is `fbec88ec044a58b17d03c99e8bec0217a1116c8b`; Explorer is read-only at `11bf6c2a542d05c924d1902e1e72588f9932ece2`. The project-book SHA shown in its historical text is not substituted for the现场 Git identity.

Frozen source/input hashes are in `TAG_CH2_EXPERIMENT1_2_SOURCE_HASHES.json`, including the external C1 `directed_relations.csv` files used for the length audit. Previous evidence remains unchanged and is read from `TAG_CH2_EXPERIMENT1_2_REAL_DATA_EVALUATION_20261213/`.

## 2. Experiment 1 risk closeout

- All reference relations: `240`; SUCCESS `220`, NO_VALID_PATH `20`, TIMEOUT/UNKNOWN `0`.
- Risk feature rows: VALID `222`, TRUNCATED `18`.
- Joint analysis samples: VALID+SUCCESS `207`, VALID+NO_VALID_PATH `15`.
- Complete reference NO_VALID_PATH is `{'bookstore': 14, 'corridor': 6}`; the risk-valid subset is `{'bookstore': 9, 'corridor': 6}`. These denominators are not mixed.
- C1 `heuristic_cost` equals the requested-endpoint Euclidean length for `240/240` relations. C3 `reference_cost` is larger than the independent path polyline length on finite references, consistent with endpoint/cost-model correction; it is not silently relabeled as path length.
- TRUNCATED is produced by the production corridor guard `CONTINUOUS_CORRIDOR_OUTSIDE_OCCUPANCY_MAP`; it is a boundary/coverage rejection, not a zero-risk value and not an “insufficient valid cost sample” status. The 18 rows and affected Problems are enumerated in `TAG_CH2_EXPERIMENT1_RISK_TRUNCATION_DIAGNOSIS.csv`.
- Risk comparisons are descriptive Spearman results only. Relations are observations, Problems are decision units, and only 5 Episodes are independent. No significance claim or risk-weight tuning was performed.

## 3. Experiment 2 overall context

- Bq=0: Heuristic 0.60, Ours 0.60
- Bq=1: Heuristic 0.60, Ours 0.70
- Bq=2: Heuristic 0.60, Ours 0.60
- Bq=3: Heuristic 0.60, Ours 0.30
- Bq=6: Heuristic 0.60, Ours 0.60

The Bq=3 decrease of Ours is therefore a Problem-level phenomenon, not evidence of a production implementation failure by itself. The five required cases are reconstructed using production DP calls before and after each saved query. `decision_output_available` remains distinct from quality verification.

The all-Problem Bq=3 comparison is in `TAG_CH2_EXPERIMENT2_ALL_PROBLEM_COMPARISON.csv`. The other five Problems did not show the four focused regression/improvement patterns: they are summarized here to avoid inferring a global rule from the five selected cases.

- `5b0099ccfddc4278ebda0e75c9c7619f5e6c863cfc8698aed5488324dff9eee1` (bookstore, M=3): `BOTH_DISAGREE`, Heuristic=1, Ours=1, agreement False/False
- `954080848dfea73aae1edd38b592535bed06ad1cee8f4c0d9be93f0de014982c` (bookstore, M=6): `BOTH_DISAGREE`, Heuristic=1, Ours=1, agreement False/False
- `85c36f4d497fa9473d9e1f52248cbe2d8683cf1ad8c1ac0e7496317b1ec313d5` (bookstore, M=2): `BOTH_DISAGREE`, Heuristic=1, Ours=1, agreement False/False
- `3a62573af95d95af2799bd0520e5e1749a5425502de2aa41e81b2c850765beed` (corridor, M=2): `BOTH_AGREE`, Heuristic=1, Ours=1, agreement True/True
- `884ab96416df3e9bd2fb15ef6bbaff390602a545ee7b52d60c6910d539d3559b` (bookstore, M=5): `BOTH_AGREE`, Heuristic=1, Ours=1, agreement True/True

## 4. Five complete Bq=3 cases

### 93fff76b345fcfe933f1ecfad9fdb6fc3138f30be3ec94d212cf3bc2a4704d71

- Scene / M: `bookstore` / `4`
- Initial low-cost first target / sequence: `1` / `1>2>3>4`
- Reference optimal first targets / cost: `[1]` / `18.876069216510313`
- Ours final first target / sequence: `4` / `4>3>2>1`
- State reconstruction: `VERIFIED`; query rows are in `TAG_CH2_EXPERIMENT2_BQ3_QUERY_STEP_DIAGNOSIS.csv`.
- Query path: `PHASE1 0->1 ; PHASE1 1->2 ; PHASE2 2->3`
### 68234a02d7beea9999157434de5eff71880f4a5a034eb7d1a8bd596323d51e6d

- Scene / M: `corridor` / `6`
- Initial low-cost first target / sequence: `1` / `1>6>4>3>2>5`
- Reference optimal first targets / cost: `[1]` / `22.030748538301737`
- Ours final first target / sequence: `5` / `5>2>3>4>6>1`
- State reconstruction: `VERIFIED`; query rows are in `TAG_CH2_EXPERIMENT2_BQ3_QUERY_STEP_DIAGNOSIS.csv`.
- Query path: `PHASE1 0->1 ; PHASE1 1->6 ; PHASE2 2->3`
### 481e85077e5ab86c1febc09500d059aa52d674db61aeab9f468effdfaa2255c9

- Scene / M: `corridor` / `6`
- Initial low-cost first target / sequence: `1` / `1>6>4>3>2>5`
- Reference optimal first targets / cost: `[1]` / `21.472899464517912`
- Ours final first target / sequence: `5` / `5>2>3>4>6>1`
- State reconstruction: `VERIFIED`; query rows are in `TAG_CH2_EXPERIMENT2_BQ3_QUERY_STEP_DIAGNOSIS.csv`.
- Query path: `PHASE1 0->1 ; PHASE1 1->6 ; PHASE2 2->3`
### 60f86ab6ccded832a84dfc1c51487e7aa9086bb93a2a59f6011d9012fc809897

- Scene / M: `corridor` / `7`
- Initial low-cost first target / sequence: `1` / `1>7>4>3>2>5>6`
- Reference optimal first targets / cost: `[1]` / `31.28863055999658`
- Ours final first target / sequence: `5` / `5>6>2>3>4>7>1`
- State reconstruction: `VERIFIED`; query rows are in `TAG_CH2_EXPERIMENT2_BQ3_QUERY_STEP_DIAGNOSIS.csv`.
- Query path: `PHASE1 0->1 ; PHASE1 1->7 ; PHASE2 7->3`
### 87894a7e3e51ba0d738509ea2b52bf96a06c0bb820d106b5d9a1d21be8b41579

- Scene / M: `bookstore` / `5`
- Initial low-cost first target / sequence: `1` / `1>2>5>4>3`
- Reference optimal first targets / cost: `[3]` / `19.731414482114104`
- Ours final first target / sequence: `3` / `3>4>5>2>1`
- State reconstruction: `VERIFIED`; query rows are in `TAG_CH2_EXPERIMENT2_BQ3_QUERY_STEP_DIAGNOSIS.csv`.
- Query path: `PHASE1 0->1 ; PHASE1 1->2 ; PHASE2 1->5`


## 5. Mechanism diagnosis

- Confirmed software implementation error: **none found in this offline replay**. Query count, phase labels, matrix revision, returned costs, DP replay and final first target agree with the saved production evaluator results for the five cases. This conclusion is limited to the frozen offline path; it is not a ROS runtime claim.
- `PARTIAL_REFINEMENT_DECISION_REGRESSION` is supported for the final cases: `93fff76b345fcfe933f1ecfad9fdb6fc3138f30be3ec94d212cf3bc2a4704d71, 68234a02d7beea9999157434de5eff71880f4a5a034eb7d1a8bd596323d51e6d, 481e85077e5ab86c1febc09500d059aa52d674db61aeab9f468effdfaa2255c9, 60f86ab6ccded832a84dfc1c51487e7aa9086bb93a2a59f6011d9012fc809897`. In each, the low-cost first target is in the reference optimum set, while the actual partial Ours Working Matrix selects a different first target. This identifies simultaneous partial-refinement regression, not proof that Phase1 alone is the sole cause.
- Phase1 introduced a wrong first target in: `68234a02d7beea9999157434de5eff71880f4a5a034eb7d1a8bd596323d51e6d, 481e85077e5ab86c1febc09500d059aa52d674db61aeab9f468effdfaa2255c9`. Phase1-only and actual final states are both explicitly recorded.
- Phase2 corrected the Phase1 error in: `none`; preserved it in: `68234a02d7beea9999157434de5eff71880f4a5a034eb7d1a8bd596323d51e6d, 481e85077e5ab86c1febc09500d059aa52d674db61aeab9f468effdfaa2255c9`; and introduced a new error after a correct Phase1 state in: `93fff76b345fcfe933f1ecfad9fdb6fc3138f30be3ec94d212cf3bc2a4704d71, 60f86ab6ccded832a84dfc1c51487e7aa9086bb93a2a59f6011d9012fc809897`. These classifications come from reconstructed states, not the final selection-basis string.
- Risk missingness affects D1: its Ours run records `risk_mode_downgraded=true`, `MISSING_RISK_FALLBACK`, and `SENSITIVITY_ONLY`. The other focused cases retain risk-valid `RISK_SENSITIVITY` where the saved run records it. TRUNCATED rows are not assigned artificial risk.
- One-stage and two-stage do not query identical relations in the focused cases. The comparison CSV records edges, order, phase, statuses, matrix updates, final target, loss and DP calls. Therefore a better One-stage outcome cannot by itself prove Phase1 is theoretically invalid.
- Sensitivity values include `STRICT_FLIP` scores equal to the current implementation's inverse critical perturbation and `NO_FINITE_CRITICAL` states. No re-normalization, epsilon change, weight tuning or ranking change was performed. Numerical checks around finite deltas are in `TAG_CH2_EXPERIMENT2_SENSITIVITY_NUMERICAL_DIAGNOSIS.csv`; ties and no-competitor states were not observed in the saved trace set and are marked as not observed, not manufactured.

## 6. Failure classification

See `TAG_CH2_EXPERIMENT1_2_FAILURE_CLASSIFICATION.json` and `TAG_CH2_EXPERIMENT1_2_FAILURE_DIAGNOSIS_RESULT.json`. The evidence supports a mechanism limitation involving partial matrix refinement and incomplete competitive-edge coverage, with a separate risk-missingness downgrade in D1. The current data do not support changing the core algorithm, nor do they support claiming universal superiority.

## 7. S1 full-process collection requirements

The next S1 task should capture staged Problems from early, middle and late exploration, with each Problem bound to Scene, Episode, capture sequence, candidate batch, candidate poses, occupancy/raw costmap identities, map epoch, K, source SHA and evidence SHA. The collector should freeze the map and candidate batch at the decision boundary before exporting C1; it should record whether the state is early/middle/late using explicit frontier/decision counters and map epoch, avoid duplicate candidate batches by identity, and preserve all attempted exports including ineligible ones. It should not use a final map to represent an earlier decision. C1 export and later C2/C3 workload must be bounded before collection; M distribution should be observed rather than fabricated, with M=4--7 retained as the natural sensitivity focus and smaller M retained as a separate descriptive stratum. The 90-second S0 contract, current C1 selector, and existing Problem identities are not changed by this diagnosis.

## 8. Delivery self-audit

The requirement-to-entrypoint/test/assertion mapping is in `TAG_CH2_EXPERIMENT1_2_FAILURE_DIAGNOSIS_TEST_MATRIX.json`; all T1--T7 entries are PASS for the offline scope.

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS` for the offline diagnosis runner, its tests and the checked-in frozen evidence; ROS/Gazebo/Planner are external and were not invoked.

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS` for the offline claims listed above; `REAL_ROS_VERIFIED: NOT_VERIFIED`; formal L3 qualification remains false.

The diagnosis is descriptive and pending GPT independent review. It does not authorize S1 capture, production algorithm modification, or a new reference-query batch.
