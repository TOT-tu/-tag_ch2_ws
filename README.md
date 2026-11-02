# TAG Chapter 2 path-cost refinement workspace

This workspace contains the validated C++ implementation and ROS 2 adaptation
layer for Chapter 2 of a master's thesis on selective path-cost refinement.
It does not contain the benchmark simulator, Nav2, SLAM Toolbox, or the
independent frontier-explorer source tree.

## Packages

### `tag_ch2_path_refinement`

A ROS-independent C++17 core containing:

- continuous capsule geometry and rotated-grid coordinate conversion;
- brute-force and accelerated discrete corridor generation;
- occupancy, unknown-space, and navigation-cost corridor features;
- rule-based path-cost distortion risk fusion;
- the existing path-cost model, competition logic, and selective refinement;
- unit and integration tests for A1 through A4.

### `tag_ch2_ros_adapter`

A ROS 2 Jazzy adapter containing:

- validated conversion from `nav_msgs/msg/OccupancyGrid` and raw
  `nav2_msgs/msg/Costmap` messages;
- immutable, versioned dual-map snapshots with frame and freshness checks;
- a read-only live-map diagnostic probe;
- adapter and snapshot unit tests completed in B2.1.

The adapter consumes the core through its exported CMake package. ROS message
types do not enter the ROS-independent core library.

## Verified build and test workflows

The core can be built without a ROS environment:

```bash
cmake -S src/tag_ch2_path_refinement \
  -B build/tag_ch2_core \
  -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=ON
cmake --build build/tag_ch2_core --parallel
ctest --test-dir build/tag_ch2_core --output-on-failure
```

The ROS adapter was validated in the ROS 2 Jazzy benchmark container using a
separate colcon workspace and an installed core package. A typical Jazzy build
is:

```bash
source /opt/ros/jazzy/setup.bash
colcon build --packages-up-to tag_ch2_ros_adapter \
  --cmake-args -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
colcon test --packages-select tag_ch2_path_refinement tag_ch2_ros_adapter
colcon test-result --verbose
```

The repository deliberately ignores local `build/`, `install/`, and `log/`
trees. Sanitizer and runtime evidence is summarized in the stage reports and
curated structured artifacts.

## Current stage

Completed and validated work includes A1 through A4 and B2.1. B2.2, B3,
planner-action requests, online frontier-goal takeover, and formal exploration
experiments are not claimed as completed here.

## Relationship to the explorer

The independent explorer development copy is maintained separately at
`/home/robot/frontier_exploration_ros2`. This workspace does not vendor that
project and does not modify the original benchmark checkout or Docker image.
Future integration must use an explicit ROS 2 overlay and preserve snapshot,
endpoint, frame, and map-version semantics.

## License status

Both ROS package manifests currently declare `Apache-2.0`. A repository-level
license file has not been added because ownership and authorization for the
workspace as a whole still require explicit confirmation. Existing third-party
attribution must be preserved; no source in this repository should be treated
as newly relicensed solely because of the manifest declarations.
