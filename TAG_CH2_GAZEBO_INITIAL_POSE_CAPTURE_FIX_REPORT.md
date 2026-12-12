# Gazebo initial-pose capture fix

Status: `IMPLEMENTED_OFFLINE; REAL_ROS_NOT_RUN_BY_CONTRACT`.

Changes:

1. `run_ch2_formal_bookstore.sh` forwards the selected S0/S1 and the measured benchmark-world SHA into E2.
2. `run_e2_experiment.sh` records `start_name` and `scene_sha256` in `episode_request.json` and forwards both to E1.
3. `run_e1_online.sh` accepts the start identity and scene SHA. In a real Bookstore run (and the existing calibration path), after readiness and parameter gates but before the only Explorer Start, it invokes the existing Gazebo pose reader. Preflight exits before this branch and remains `NOT_APPLICABLE_NO_GAZEBO`.
4. The pose reader now records episode ID, start name, Algorithm runtime SHA and scene SHA; it rejects missing/non-unique entities, invalid quaternion/timestamp and start-position or yaw mismatch. Mismatch status is no longer incorrectly named S1.
5. The coverage evaluator now returns raw-map metrics even when pose is absent, while separately reporting raw-map, fixed-ROI, registration and Gazebo-pose statuses. It only reports `FIXED_ROI_METRIC_QUALIFIED` when pose and registration are valid; this is still not absolute world-truth coverage.

The safety property is preserved: a missing, stale/invalid, wrong-entity or start-mismatched readback exits before `START`. This task authorizes no real run, so the new gate has only offline production-entry and synthetic semantic coverage evidence.
