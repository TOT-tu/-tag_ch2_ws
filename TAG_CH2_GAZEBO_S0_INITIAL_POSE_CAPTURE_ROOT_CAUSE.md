# Gazebo S0 initial-pose capture root cause

Status: `HISTORICAL_GAZEBO_INITIAL_POSE_NOT_RECOVERABLE`.

Audit of 98201, 98203 and 98302 found no standard `episode/gazebo_initial_entity_pose.json` and no independent timestamped Gazebo Transport pose record containing entity identity, world pose and episode binding. Spawn manifests, frozen S0 values, maps and robot odometry are not actual Gazebo pose measurements and were not substituted.

The production cause was in `scripts/e1/run_e1_online.sh`: the existing `read_gazebo_entity_pose.py` call was guarded exclusively by `CALIBRATION_ONLY` and used a literal `--start S1`. The normal Bookstore path therefore reached the sole Explorer Start without an actual pose readback. The outer wrapper already selected S0 for the pilot, but that value was not propagated through E2 to E1.

Historical Collector TF samples establish map/TF evidence but do not establish the Gazebo entity's initial world pose. Consequently fixed-ROI coverage for all three historical episodes stays diagnostic/unqualified.

No historical raw evidence was modified and no synthetic pose artifact was generated.
