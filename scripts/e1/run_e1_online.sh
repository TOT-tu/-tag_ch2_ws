#!/usr/bin/env bash
set -euo pipefail

# E1 launcher. Benchmark/Gazebo/Nav2 are intentionally external: this script
# owns only the TAG_CH2 online node and the single Explorer instance.
SOURCE_REVISION=""
OUTPUT_DIRECTORY=""
DURATION_S=600
PARAMS_FILE=""
while [[ $# -gt 0 ]]; do
  case "$1" in
    --source-revision) SOURCE_REVISION="$2"; shift 2 ;;
    --output) OUTPUT_DIRECTORY="$2"; shift 2 ;;
    --duration-s) DURATION_S="$2"; shift 2 ;;
    --params-file) PARAMS_FILE="$2"; shift 2 ;;
    *) echo "unknown argument: $1" >&2; exit 2 ;;
  esac
done
[[ -n "$SOURCE_REVISION" && -n "$OUTPUT_DIRECTORY" ]] || {
  echo "usage: $0 --source-revision <explorer-source-sha> --output <dir> [--duration-s N] [--params-file path]" >&2
  exit 2
}
source /opt/ros/jazzy/setup.bash
PARAMS_FILE="${PARAMS_FILE:-$(ros2 pkg prefix frontier_exploration_ros2)/share/frontier_exploration_ros2/config/tag_ch2_online_explorer.yaml}"
mkdir -p "$OUTPUT_DIRECTORY"

cleanup() {
  set +e
  ros2 run frontier_exploration_ros2 frontier_exploration_ctl stop >/dev/null 2>&1 || true
  [[ -n "${EXPLORER_PID:-}" ]] && kill -INT "$EXPLORER_PID" 2>/dev/null || true
  [[ -n "${ONLINE_PID:-}" ]] && kill -INT "$ONLINE_PID" 2>/dev/null || true
  wait "${EXPLORER_PID:-}" 2>/dev/null || true
  wait "${ONLINE_PID:-}" 2>/dev/null || true
}
trap cleanup EXIT INT TERM

ros2 launch tag_ch2_ros_adapter tag_ch2_online_decision.launch.py \
  required_source_revision:="$SOURCE_REVISION" output_directory:="$OUTPUT_DIRECTORY" \
  >"$OUTPUT_DIRECTORY/tag_ch2_online.log" 2>&1 &
ONLINE_PID=$!
ros2 launch frontier_exploration_ros2 frontier_explorer.launch.py \
  params_file:="$PARAMS_FILE" use_sim_time:=true autostart:=false \
  >"$OUTPUT_DIRECTORY/frontier_explorer.log" 2>&1 &
EXPLORER_PID=$!

for _ in $(seq 1 120); do
  if ros2 service type /frontier_explorer/control_exploration >/dev/null 2>&1; then break; fi
  sleep 1
done
ros2 service type /frontier_explorer/control_exploration >/dev/null
ros2 run frontier_exploration_ros2 frontier_exploration_ctl start \
  >"$OUTPUT_DIRECTORY/explorer_start.log" 2>&1
timeout --signal=INT "${DURATION_S}s" bash -c 'while kill -0 "$1" 2>/dev/null; do sleep 1; done' _ "$EXPLORER_PID" || true
