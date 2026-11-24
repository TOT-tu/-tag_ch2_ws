# TAG_CH2-C4-3-C2-A EXPORTER RECOVERY AND SINGLE VERIFY

Status: **INCOMPLETE**

## Diagnosis

R12's nine `C1_EXPORTER_EXITED` results were caused by the Exporter measuring its 90-second deadline from node construction, before Explorer Start. Its normal exit code 2 was then classified by the external runner as `C1_EXPORTER_EXITED`, and the episode could be mislabeled `NO_ELIGIBLE_CAPTURE`. The original evidence is preserved; see `exporter_failure_diagnosis.json` and log excerpts in the artifacts directory.

## Fix

`tag_ch2_fixed_problem_exporter` now exposes a bounded `~/start_capture` Trigger service. The effective capture window starts only after subscriptions are ready and immediately before Explorer Start. The summary records `capture_started` and a terminal reason (`CAPTURE_DEADLINE_REACHED`, `EXPORT_LIMIT_REACHED`, or `EXPORTER_INTERNAL_ERROR`). The runner reads this summary when the child exits, distinguishing a normal deadline from an unexpected exit. The strict validator call is now the production `scripts/verification/validate_c1_problem.py` CLI.

Target-M matching is separate from actual configuration matching; engineering validation accepts any strict finite M while formal selection rules remain unchanged. An independent disk-based freeze validator was added.

## ER tests and deployment

- ER-T1: PASS — production exit classification and explicit-window regression.
- ER-T2: PASS — aborted episodes stop later slots; empty captures remain represented.
- ER-T3: PASS — freeze hashes and selection are recomputed from disk.
- ER-T4: PASS — fixed Jazzy Debug deployment built `tag_ch2_ros_adapter`; historical strict C1 validator invocation returned PASS on the accepted Problem.
- PA-T1—PA-T5 regression: PASS.

## Single real engineering episode

Run directory: `/home/robot/TAG_CH2_C4_3_C2_A_EXPORTER_RECOVERY_SINGLE_VERIFY_20261125_R2`.

- Environment starts: 1; engineering episodes: 1; formal pilot episodes: 0.
- Explorer Start: 1 confirmed; Stop: PASS; owned process cleanup: recorded; container removed: verified.
- Exporter window: explicitly started; terminal reason: `CAPTURE_DEADLINE_REACHED`; no premature exit.
- Received maps: 305; received candidate batches: 0; NavigateToPose dispatch/acceptance: 0/0.
- Exported Problems: 0; strict C1-valid Problems: 0.
- C1 Exporter Action submissions: 0; C3 reference queries: 0.

Exporter recovery is **REAL_ROS_VERIFIED**. The complete single-episode closed loop is **SINGLE_CAPTURE_VERIFICATION_BLOCKED** because this episode produced no candidate batch, navigation goal, or Problem. No second environment was started.

Dataset admission: `NOT_GRANTED`. Source-map association: `NOT_VERIFIED`.

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS` — the production exporter, runner, validator, tests, deployment build metadata, and evidence summaries used by this task are in Git; Docker, ROS, maps and full logs remain external dependencies/evidence. PA-OPEN-1 is resolved for readiness recovery; PA-OPEN-2 and PA-OPEN-3 remain open for a valid Problem/selection; PA-OPEN-4 is resolved as an R12 diagnosis and corrected classification. B-OPEN-1/B-OPEN-2/B-OPEN-3, CP-OPEN-2 and SR-OPEN-3 remain open pending a real candidate and Problem.

Recommended next stage: `D0-EVAL-OFFLINE-STRATEGY-EVALUATOR`. This task does not authorize new formal pilot slots, reference queries, risk export, or C4-3-C2-B.

Artifacts classify original logs as `ORIGINAL_LOG`, structured evidence as `STRUCTURED_TEST_RESULT`, and summaries as `REPORT_SUMMARY`. Full logs and any future Problem directories remain outside Git.
