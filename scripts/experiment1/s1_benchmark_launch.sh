#!/usr/bin/env bash
set -euo pipefail

# S1-only benchmark launcher.  It reuses the verified benchmark world and
# navigation stack, while making the spawn pose an explicit, hashed input.
# S0 continues to use the unchanged benchmark launch.sh.

BENCHMARK_ROOT="${TAG_CH2_BENCHMARK_ROOT:-/opt/benchmark_ws}"
if [[ $# -ne 5 ]]; then
  echo "Usage: $0 <bookstore|corridor> <x> <y> <z> <yaw>" >&2
  exit 2
fi
WORLD="$1"
SPAWN_X="$2"
SPAWN_Y="$3"
SPAWN_Z="$4"
SPAWN_YAW="$5"
if [[ "$WORLD" != "bookstore" && "$WORLD" != "corridor" ]]; then
  echo "Unknown S1 world: $WORLD" >&2
  exit 2
fi
WORLD_FILE="${BENCHMARK_ROOT}/simulation/worlds/${WORLD}/${WORLD}.world"
[[ -f "$WORLD_FILE" ]] || { echo "S1 world missing: $WORLD_FILE" >&2; exit 2; }

set +u
source /opt/ros/jazzy/setup.bash
source "${BENCHMARK_ROOT}/install/setup.bash"
set -u

declare -a NAV2_PATTERNS=(
  "nav2_lifecycle_manager/lifecycle_manager"
  "nav2_controller/controller_server"
  "nav2_planner/planner_server"
  "nav2_bt_navigator/bt_navigator"
  "nav2_waypoint_follower/waypoint_follower"
  "nav2_behaviors/behavior_server"
  "nav2_map_server/map_server"
  "nav2_amcl/amcl"
  "nav2_velocity_smoother/velocity_smoother"
  "nav2_collision_monitor/collision_monitor"
  "nav2_smoother/smoother_server"
)
cleanup_existing_nav2() {
  local pattern found=false
  for pattern in "${NAV2_PATTERNS[@]}"; do
    if pgrep -f "$pattern" >/dev/null 2>&1; then found=true; break; fi
  done
  [[ "$found" == true ]] || return 0
  for pattern in "${NAV2_PATTERNS[@]}"; do pkill -TERM -f "$pattern" 2>/dev/null || true; done
  sleep 1
  for pattern in "${NAV2_PATTERNS[@]}"; do pkill -KILL -f "$pattern" 2>/dev/null || true; done
}
SPAWN_PID=""
NAV_PID=""
TRACKER_PID=""
cleanup() {
  trap - EXIT INT TERM
  [[ -n "$SPAWN_PID" ]] && kill "$SPAWN_PID" 2>/dev/null || true
  [[ -n "$NAV_PID" ]] && kill "$NAV_PID" 2>/dev/null || true
  [[ -n "$TRACKER_PID" ]] && kill "$TRACKER_PID" 2>/dev/null || true
}
trap cleanup EXIT INT TERM
cleanup_existing_nav2

ros2 launch bme_ros2_navigation spawn_robot.launch.py \
  world:="$WORLD" x:="$SPAWN_X" y:="$SPAWN_Y" z:="$SPAWN_Z" yaw:="$SPAWN_YAW" &
SPAWN_PID=$!
echo "S1 spawn started pid=${SPAWN_PID} world=${WORLD} x=${SPAWN_X} y=${SPAWN_Y} z=${SPAWN_Z} yaw=${SPAWN_YAW}"
sleep 5
ros2 launch bme_ros2_navigation navigation_with_slam.launch.py &
NAV_PID=$!
TRACKER_PARAMS_FILE="${BENCHMARK_ROOT}/install/rviz_autonomous_exploration_benchmark/share/rviz_autonomous_exploration_benchmark/config/frontier_path_tracker.yaml"
if [[ ! -f "$TRACKER_PARAMS_FILE" ]]; then
  TRACKER_PARAMS_FILE="${BENCHMARK_ROOT}/rviz/src/frontier_path_tracker.yaml"
fi
ros2 run rviz_autonomous_exploration_benchmark frontier_path_tracker.py \
  --ros-args --params-file "$TRACKER_PARAMS_FILE" -p use_sim_time:=true &
TRACKER_PID=$!
echo "S1 benchmark world/navigation/tracker running"
wait
