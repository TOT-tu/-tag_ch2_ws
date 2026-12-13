# TAG_CH2 Experiment 1 Bookstore/Corridor Batch C1 Capture

Status: `INCOMPLETE_PENDING_MISSING_FIRST_CORRIDOR_AND_STRICT_REFERENCE_REVIEW`.

The batch used the common Explorer candidate-batch capture path. Selection was independent of Planner, risk, sensitivity and Ours results. `source_map_association_status` remains `NOT_VERIFIED`; no C2/C3 thesis admission was granted.

## Episode ledger

| Slot | Scene | Run | Explorer Start | C1 records | Selected | Outcome |
|---|---|---:|---:|---:|---:|---|
| EP01 | corridor | 87002 | False | 0 | 0 | INFRASTRUCTURE_FAILED_BEFORE_EXPLORER_START |
| EP02 | bookstore | 87003 | True | 3 | 2 | CAPTURE_ENGINEERING_PASS_NO_ELIGIBLE_PRE_FIX_RELOAD |
| EP03 | corridor | 87004 | True | 3 | 2 | CAPTURE_ENGINEERING_PASS_NO_ELIGIBLE_PRE_FIX_RELOAD |
| EP04 | bookstore | 87005 | True | 3 | 2 | CAPTURE_ENGINEERING_PASS_NO_ELIGIBLE_PRE_FIX_RELOAD |
| EP05 | corridor | 87006 | True | 3 | 2 | CAPTURE_ENGINEERING_PASS_PROBLEM_DATA_PASS |

## Evidence interpretation

EP01 consumed two bounded infrastructure attempts: the first stopped before any process because the Python module path was absent; the second started Gazebo but the host benchmark overlay hid the image's `bme_ros2_navigation` installation. No Explorer Start was delivered and no third attempt was authorized.

EP02--EP04 completed engineering Stop/Cleanup and exported strict C1 raw problems. Their first online finalization used the old nested-container path mapping and reported zero adapted records; the delivery revalidation reloads the same immutable raw evidence after the path fix. EP05 used the fixed production path and produced strict records directly.

The ledger does not claim method quality or map similarity. Same-scene map comparison is `MAP_SIMILARITY_NOT_COMPARABLE` without explicit frame/map alignment. Candidate records are C1 data only; C2/C3 remain separate and not formally admitted.

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS` — the production Python entrypoints, batch configuration, delivery generator and tests are repository files; the Jazzy image, benchmark workspace, build products and raw ROS evidence are external dependencies recorded by identity.
`SKILL_SOURCE_PATH`: `/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`; `SKILL_ACTIVE_PATH`: `/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md`; SHA-256: `1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`; content match: PASS; policy markers: PASS; runtime activation: UNVERIFIED.
`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL` — the required first Corridor episode did not deliver an Explorer Start, so this is an incomplete checkpoint and not a complete Batch-C1 acceptance.

Test evidence: 40 Python tests PASS; `python3 scripts/c3/run_c4_1_c1_real_capture.py --self-test` PASS; `bash scripts/verification/verify_stage.sh --stage c1_fixed_problem` PASS; controlled Jazzy Debug build PASS; C1 production tests `test_tag_ch2_batch_sampling` and `test_tag_ch2_fixed_problem_io` PASS in-container.

External raw evidence root: `/home/robot/TAG_CH2_EXPERIMENT1_BOOKSTORE_CORRIDOR_BATCH_C1_CAPTURE_EVIDENCE_20261213`.
