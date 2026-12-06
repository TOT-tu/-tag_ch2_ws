# Native Benchmark execution contract (D0)

Status: `GATE_1_COMPLETE_STATIC_ONLY`; no Gazebo, Explorer Start, or Nav2
Action was executed by this audit.

## Frozen native reference

The inspected image is
`autonomous-exploration-benchmark:jazzy-harmonic`,
`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`.
The native MRTSP entry is the source package
`/opt/benchmark_ws/exploration_packages/frontier_exploration_ros2` and
`launch/frontier_explorer.launch.py`, not
`rviz/launch/roadmap_explorer_compat.launch.py`. The latter starts the
separate `roadmap_explorer` package and is not a valid MRTSP reference.

Native MRTSP launch resolves `config/params.yaml`, then applies launch
overrides for simulation time, map QoS, costmap QoS, and optional
`autostart`/`control_service_enabled`. The native file starts
`frontier_exploration_ros2/frontier_explorer`; the image source tree has no
recoverable Git commit identity, so its content hashes and image ID are the
authoritative source identity.

## Native environment chain

`/opt/benchmark_ws/launch.sh` starts `bme_ros2_navigation/spawn_robot.launch.py`
and then `navigation_with_slam.launch.py`. The latter starts SLAM and the Nav2
controller, smoother, planner, route, behavior, BT navigator, waypoint
follower, velocity smoother, collision monitor and lifecycle manager. It does
not itself start the native frontier node. The native MRTSP launch is a
separate launch action and must be started explicitly or through the RViz
control integration.

## Native behavioral contract

1. Subscribe to `/map`, global/local costmaps and TF using the configured QoS.
2. Build an optional optimized decision map, then run WFD frontier search.
3. Reject frontiers below `min_frontier_size_cells`, occupancy and distance
   safety checks; derive a representative navigation endpoint.
4. Score candidates with the native MRTSP distance/gain lower-bound model.
5. Limit the candidate pool to `dp_solver_candidate_limit` and solve the
   bounded DP horizon `dp_planning_horizon`.
6. Dispatch `NavigateToPose` through the native action lifecycle.
7. While navigating, use native preemption, blocked-goal skipping and escape
   rules; these are execution mechanisms, not research selection variables.
8. On a terminal result, apply settle and frontier-visit bookkeeping; when no
   frontiers remain, obey the configured return-to-start contract.

The complete native/config/P01/P02/P03 matrix is
`NATIVE_VS_TAGCH2_FULL_PARAMETER_MATRIX.csv`.

## Contract boundaries for TAG_CH2

`autostart`, control services, episode events, observers, query budgets and
return-to-start may be changed for controlled measurement, but those changes
must be recorded as experiment-contract differences. Native defaults must not
be silently copied into the three-mode comparison. In particular, native
`return_to_start_on_complete=false` and a research contract enabling return
must report exploration and return intervals separately.

The research definitions (unified access cost, risk, sensitivity, DP,
query budgets and Admission) remain unchanged by this reconstruction audit.
Any change to those definitions is `RESEARCH_MODEL_CHANGE_REQUIRED` and is not
implemented here.
