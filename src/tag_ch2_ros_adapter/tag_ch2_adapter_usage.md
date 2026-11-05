# B2.1 dual-map adapter

This ament package depends on the ROS-independent `tag_ch2_core` through its
installed CMake target `tag_ch2::tag_ch2_core`. Compile both packages with the
same Jazzy toolchain. Do not link host Humble binaries into a Jazzy container.

```bash
source /opt/ros/jazzy/setup.bash
colcon build --packages-up-to tag_ch2_ros_adapter --cmake-args -DBUILD_TESTING=ON
source install/setup.bash
ros2 run tag_ch2_ros_adapter tag_ch2_snapshot_probe --ros-args \
  -p use_sim_time:=true -p duration_s:=30.0 -p output_directory:=live_evidence
```

The probe subscribes to `/map` and `/global_costmap/costmap_raw` using reliable,
transient-local QoS. It publishes no control or navigation goals. Every relation
is labelled `Synthetic relation on live ROS map`; these are not frontier
candidates or a calibrated risk validation experiment. Evidence includes map
metadata, receive/content versions, snapshot epochs, risk/missing states, and
exact old-snapshot preservation checks after new messages arrive.

## Contracts

- `adapt_occupancy_map` and `adapt_raw_costmap` validate full ROS messages and
  deep-copy into actual `const` grid objects. Unit quaternion norm error and
  yaw-only x/y components must be within `1e-9`; no normalization or tilt repair
  is performed. The z origin is finite, retained, and compared as metadata; the
  core model is the XY projection of a plane parallel to XY.
- Stamps must be non-negative and nanoseconds normalized. Zero load/update
  metadata is allowed. Freshness always uses header stamps, not update_time.
- Receives increment for each attempted message with valid observation time,
  including rejected map messages. Rejection throws and invalidates that
  stream's current record; it does not mutate historical snapshots.
- Content versions use exact geometry/frame/z and element-by-element data
  equality. No hash-only equality is used. Header/load/update timestamps do not
  change content versions. Equal grids are shared without a mutable alias.
- The store serializes ingest/capture with a mutex. A snapshot and each record
  are constructed as `shared_ptr<const ...>` with const fields. Core accessors
  expose no mutable data. Snapshot IDs and stream counters increase monotonically.
- Backward observed ROS time or a clock-jump notification advances the epoch
  and clears both current streams. A new pair is required. Content counters
  remain stable if data is identical across epochs; epoch distinguishes resets.
  The probe attaches a negative ROS clock-jump callback without reading the
  clock from inside its jump lock. It never resets the simulator.
- Old snapshots remain readable for historical reproducibility. Before using a
  retained snapshot as a current online batch, call `is_current_epoch`; do not
  mix records from independently acquired snapshots. Message headers alone
  cannot identify the publisher epoch of arbitrarily delayed messages.
- Different frames return `FRAME_MISMATCH`. No TF resampling or CostmapUpdate
  reconstruction is provided. Different map resolution/origin/yaw within one
  frame are supported by the existing core's spatial mapping.

## Freshness configuration

Library limits can be disabled with `nullopt` and otherwise must be non-negative.
The probe exposes `max_occupancy_age_s=5`, `max_cost_age_s=5`,
`max_timestamp_delta_s=2`, `future_tolerance_s=0.25`. These conservative diagnostic
defaults account for B1's observed 0.3s/0.667s publication periods, retained
messages and delivery jitter; they are not mathematical risk parameters.
Equality at a limit is accepted. Missing/stale/future/skewed pairs do not produce
normal snapshots. A valid snapshot can still produce a missing risk state;
never convert missing risk to zero.

The core package uses plain CMake rather than ament. Its export is verified by
`find_package(tag_ch2_path_refinement CONFIG)` and the actual link command; an
ament-index-only `ros2 pkg prefix tag_ch2_path_refinement` is not required.

## B2.2.2 passive real-frontier probe

The probe is optional because it must compile the audited explorer's original
`debug_analyzer.cpp`; no frontier extraction implementation is copied into this repository.

```bash
colcon build --packages-select tag_ch2_path_refinement tag_ch2_ros_adapter \
  --cmake-args \
  -DTAG_CH2_BUILD_REAL_FRONTIER_PROBE=ON \
  -DTAG_CH2_FRONTIER_EXPLORATION_SOURCE_DIR=/opt/benchmark_ws/exploration_packages/frontier_exploration_ros2

source install/setup.bash
ros2 launch tag_ch2_ros_adapter tag_ch2_real_frontier_probe.launch.py \
  explorer_params_file:=/opt/benchmark_ws/install/frontier_exploration_ros2/share/frontier_exploration_ros2/config/params.yaml \
  observation_count:=3 \
  output_directory:=/tmp/tag_ch2_b2_2_2_evidence
```

The executable only subscribes to the explorer's OccupancyGrid inputs, reads TF,
calls the original `analyze_frontier_debug_snapshot()`, and writes CSV/JSON. It creates
no publisher, service client, action client, or navigation goal. Debug candidates are
always passed to the B2.2.1 contract as `SuppressionFilterStatus::NOT_VERIFIED`; the
formal pool must therefore return `SUPPRESSION_NOT_VERIFIED`. Per-candidate unified
cost values in the CSV are labelled observer-only diagnostics and are not a formal top-M pool.
