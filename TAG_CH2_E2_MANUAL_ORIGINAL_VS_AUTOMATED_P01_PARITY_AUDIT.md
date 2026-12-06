# TAG_CH2-E2 Manual Original vs Automated P01 parity audit

Status: `PARTIAL_COMPLETE_EVIDENCE_LIMITED` (offline only; this audit started
no ROS process).

## Scope and identities

Frozen image: `autonomous-exploration-benchmark:jazzy-harmonic`, ID
`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`.
The P01 runtime fingerprint records ROS Jazzy, `rmw_fastrtps_cpp`, algorithm
revision `d27b60254f8a8f9c621d53537e07da785064ab68`, and Explorer source
revision `5c62a42d695e2d299880198d0218644b0c80c78e`.

The image RViz compatibility launch is
`/opt/benchmark_ws/rviz/launch/roadmap_explorer_compat.launch.py` (SHA-256
`b86d85b0e09f2cac2de9468073406ddc27ec375a34820038e325710ef37c96de`). It
launches `roadmap_explorer/roadmap_exploration_server`, a lifecycle manager,
and RViz; it does not launch the E2 `frontier_explorer` binary. Thus “manual
Original” is not the same executable as automated P01.

The image `frontier_exploration_ros2/config.yaml` is SHA-256
`1ae30c03ee908fb2310b6899e95830bc6e38b1657585e32cc5db0d7a9ba8cbea`.
P01 uses tracked `scripts/e2/config/original_mrtsp_explorer.yaml` (SHA-256
`1e8eab9f8b97eaebbeb4c8e946a863ad2536efec018f25f31e579d2a9bdc4a3e`) with
`autostart=false`, then starts through `/control_exploration`.

## Parameter parity

The complete requested comparison is in
`manual_vs_automated_runtime_parameter_diff.csv`. Important differences are:
the benchmark frontier config enables preemption and escape and disables
settle; P01 disables preemption/escape and enables settle. Benchmark frontier
distance/tolerance and occupancy parameters are absent from E2 and are marked
`NOT_COMPARABLE`, not silently equal. Benchmark horizon is 8 while the E2
episode contract records 4. Candidate limit 12, map, costmap and action names
agree.

## Why P01 preemption is false

Git history shows the false value was introduced when the three-mode pilot YAML
was first created in commit `8dec579` and retained by pilot contract commits.
The contract freezes common infrastructure/fairness parameters across Original,
heuristic and TAG modes. This was a fairness/control choice, not a
demonstrated navigation fix. The image config has `true`, but its RViz launch
uses a different `roadmap_explorer` implementation. Restoring preemption would
change the runtime definition and must be a new controlled factor, not a silent
P01 repair.

## Navigation chain and runtime state

The image chain is `spawn_robot.launch.py` followed by
`navigation_with_slam.launch.py`; the latter starts SLAM, Nav2 controller,
smoother, planner, route, behavior, BT navigator, waypoint follower, velocity
smoother, collision monitor and lifecycle manager. Image `navigation.yaml`
(SHA-256 `f1d5edf638534b9705b72746e1e8c9ef06092c614d3852a1fa5ee719a3c12237`)
uses MPPI `FollowPath`, SimpleGoalChecker (xy 0.15/yaw 0.12),
SimpleProgressChecker (radius 0.2, allowance 20 s), NavFn GridBased,
SimpleSmoother, OPEN_LOOP velocity smoothing and FootprintApproach collision
monitoring. P01 logs show the same chain but repeated
`glx: failed to create dri3 screen` / `nvidia-drm` errors. These are runtime
state failures, not parameter equality.

The manual RViz path additionally uses `roadmap_explorer` with its own frontier
roadmap/costmap parameters and override file (SHA-256
`97a08810096d45254b9b136c01adbccb211bda3911cc9a777aeba12b8e1e766b`). Manual
Original and P01 are therefore not directly comparable as one baseline. They
share the benchmark world/Nav2 launch in retained P01, but not the Explorer
implementation or all exploration parameters.

## CPU/GPU/clock and observer evidence

P01 benchmark logs record GPU DRI3/NVIDIA initialization failures. The observer
recorded 90,729 callbacks, zero drops, p50 latency 0.007476 ms, p95 0.263004
ms, max 16.736789 ms; its `real_rtf_overhead` is `NOT_VERIFIED`. No retained
GPU utilization, Gazebo real-time-factor series, or trustworthy CPU saturation
trace exists. The 300 s wall-clock stall cannot therefore be attributed to a
measured simulation slowdown; a real-time-factor contribution remains
`UNKNOWN`.

## Decisions and safety boundary

- Keep three-mode common dispatch, settle and admission semantics frozen for
  direct comparison unless a new contract explicitly changes them.
- Treat benchmark-only preemption/escape/frontier thresholds as a separate
  implementation baseline; do not restore them silently.
- If preemption is evaluated, first add safety-state-machine tests for cancel,
  replacement UUID isolation, budget accounting and bounded cleanup.
- Keep `dp_planning_horizon=4` for the frozen P01 contract; changing to image
  horizon 8 changes the planner factor and is not a parity repair by itself.

This audit does not prove preemption caused Dispatch 4 and does not prove the
two runs scientifically equivalent. It raises Explorer implementation and
parameter mismatch to the highest root-cause priority while preserving
`ROOT_CAUSE_NOT_VERIFIED` for the long navigation.
