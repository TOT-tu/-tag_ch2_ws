# Pose and metrics test evidence

Task: `TAG_CH2-CH2-98302-METRICS-GAZEBO-POSE-AND-BASELINE-FREEZE`.

| requirement | production entrypoint | actual test/observation | status |
|---|---|---|---|
| 98302 raw metrics | episode interval/boundary/closure files | independent extraction above; six-snapshot Collector PASS | PASS |
| boundary/time/distance consistency | `episode_interval_metrics.json` | all associations PASS; monotonic 3-event order; totals agree | PASS |
| S0 forwarding | wrapper → E2 → E1 | `test_P3_start_name_is_forwarded_by_production_e2_entry` | PASS |
| real pose gate | E1 before `control_request START` | source path plus `evaluate_gazebo_pose` valid/wrong-start/missing-entity cases | PASS (synthetic) |
| wrong/invalid/expired pose safety | `read_gazebo_entity_pose.py` | invalid identity/pose/timestamp raises; E1 exits before Start on nonzero reader | PASS (synthetic/static chain) |
| no-Gazebo preflight | E2/E1 `--preflight` | existing controlled preflight tests; E1 exits before Gazebo branch | PASS |
| historical ROI | coverage evaluator | 98302 raw maps compute, missing pose returns structured NOT_VERIFIED | PASS (offline) |
| actual Gazebo validation | real Bookstore | forbidden by current contract; zero starts | NOT_VERIFIED |

Commands executed:

```text
bash -n scripts/e1/run_e1_online.sh scripts/e2/run_e2_experiment.sh scripts/e2/run_ch2_formal_bookstore.sh
python3 -m unittest scripts.e2.test_coverage_evaluator_fix_and_three_baseline scripts.e2.test_simple_map_coverage_and_runner -v
```

The targeted suite was rerun after the fix. Full ROS/Jazzy build and real ROS evidence are not claimed here. Large raw evidence remains outside Git at the historical roots documented in the reports.

## Q1–Q12 audit answers

1. **98302 metrics?** PASS: independently extracted from raw interval, boundary, closure and log evidence.
2. **Same definition for 98201/98203?** PASS: the same simulation-time and odometry-boundary association files were used.
3. **Historical Gazebo pose recoverable?** FAIL: no legally bound timestamped entity pose was found.
4. **Root cause?** PASS: normal path skipped the reader and the only reader call hard-coded S1.
5. **Future S0/S1 capture fixed?** PASS offline: wrapper→E2→E1 forwarding and pre-Start reader are implemented.
6. **Invalid pose blocks Start?** PASS synthetic/static chain: non-PASS reader status exits before the only Start request.
7. **Does preflight need Gazebo?** PASS: no; it exits through `NOT_APPLICABLE_NO_GAZEBO` semantics before the pose branch.
8. **Historical ROI qualified?** FAIL/NOT_VERIFIED: maps are usable, but missing pose prevents coordinate qualification.
9. **Future ROI semantic?** PASS offline: raw-map, fixed-ROI, registration and formal qualification are separate statuses.
10. **Three runtime modes frozen?** PASS: contract V1 records common settings and exact differences.
11. **Formal 60 episodes started?** NOT_RUN by explicit contract; the protocol is frozen only.
12. **Next step?** PARTIAL readiness: obtain a separately authorized real S0 episode with the new gate, then independently review it before formal sampling.

The complete repository discovery run was `178` tests with `177` passing and one `NOT_VERIFIED` ROS transport test because the host Python environment lacks `nav2_msgs`; the targeted affected suite was `35/35 PASS`.

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS` — all project-owned changed production entrypoints, reader/evaluator code, tests and reports are in this staged set; historical raw ROS evidence and external Jazzy/Nav2/benchmark dependencies remain outside Git with paths and identities recorded. `ACCEPTANCE_EVIDENCE_INTEGRITY: PASS` for the offline requirements implemented here; real ROS pose verification remains `NOT_VERIFIED` by explicit zero-start authorization.
