#!/usr/bin/env bash
set -eo pipefail

# E1 launcher. Benchmark/Gazebo/Nav2 are intentionally external: this script
# owns only the TAG_CH2 online node and the single Explorer instance.
SOURCE_REVISION=""
OUTPUT_DIRECTORY=""
DURATION_S=600
PARAMS_FILE=""
START_BOOKSTORE=false
REAL_EXECUTION_AUTHORIZED=false
PREFLIGHT_ONLY=false
DEPLOYMENT_MANIFEST=""
while [[ $# -gt 0 ]]; do
  case "$1" in
    --source-revision) SOURCE_REVISION="$2"; shift 2 ;;
    --output) OUTPUT_DIRECTORY="$2"; shift 2 ;;
    --duration-s) DURATION_S="$2"; shift 2 ;;
    --params-file) PARAMS_FILE="$2"; shift 2 ;;
    --bookstore) START_BOOKSTORE=true; shift ;;
    --real-execution-authorized) REAL_EXECUTION_AUTHORIZED=true; shift ;;
    --preflight) PREFLIGHT_ONLY=true; shift ;;
    --deployment-manifest) DEPLOYMENT_MANIFEST="$2"; shift 2 ;;
    *) echo "unknown argument: $1" >&2; exit 2 ;;
  esac
done
[[ -n "$SOURCE_REVISION" && -n "$OUTPUT_DIRECTORY" && -n "$DEPLOYMENT_MANIFEST" ]] || {
  echo "usage: $0 --source-revision <explorer-source-sha> --output <dir> --deployment-manifest <path> [--real-execution-authorized] [--preflight]" >&2
  exit 2
}
[[ "$SOURCE_REVISION" =~ ^[0-9a-fA-F]{40}$ ]] || {
  echo "source revision must be a full 40-hex Git SHA" >&2
  exit 2
}
SOURCE_CHECKOUT="${TAG_CH2_SOURCE_CHECKOUT:-/workspace/frontier_exploration_ros2}"
[[ -d "$SOURCE_CHECKOUT/.git" ]] || { echo "source checkout missing .git: $SOURCE_CHECKOUT" >&2; exit 1; }
actual_source_revision=$(git -c safe.directory="$SOURCE_CHECKOUT" -C "$SOURCE_CHECKOUT" rev-parse HEAD 2>/dev/null || true)
[[ "$actual_source_revision" == "$SOURCE_REVISION" ]] || {
  echo "source revision mismatch: requested=$SOURCE_REVISION actual=$actual_source_revision" >&2
  exit 1
}
git -c safe.directory="$SOURCE_CHECKOUT" -C "$SOURCE_CHECKOUT" diff --quiet HEAD -- src include test CMakeLists.txt package.xml 2>/dev/null || {
  echo "source checkout has tracked production changes" >&2
  exit 1
}
ALGORITHM_CHECKOUT="${TAG_CH2_ALGORITHM_CHECKOUT:-/workspace/tag_ch2_ws}"
[[ -d "$ALGORITHM_CHECKOUT/.git" ]] || { echo "algorithm checkout missing .git: $ALGORITHM_CHECKOUT" >&2; exit 1; }
algorithm_revision=$(git -c safe.directory="$ALGORITHM_CHECKOUT" -C "$ALGORITHM_CHECKOUT" rev-parse HEAD 2>/dev/null || true)
git -c safe.directory="$ALGORITHM_CHECKOUT" -C "$ALGORITHM_CHECKOUT" diff --quiet HEAD -- src scripts CMakeLists.txt package.xml 2>/dev/null || {
  echo "algorithm checkout has tracked production changes" >&2
  exit 1
}
source /opt/ros/jazzy/setup.bash
if [[ -n "${TAG_CH2_OVERLAY:-}" && -f "$TAG_CH2_OVERLAY/install/setup.bash" ]]; then
  source "$TAG_CH2_OVERLAY/install/setup.bash"
fi
set -u
PARAMS_FILE="${PARAMS_FILE:-$(ros2 pkg prefix frontier_exploration_ros2)/share/frontier_exploration_ros2/config/tag_ch2_online_explorer.yaml}"
mkdir -p "$OUTPUT_DIRECTORY"
python3 "$(dirname "$0")/runtime_guards.py" validate-manifest "$DEPLOYMENT_MANIFEST" \
  --algorithm-sha "$algorithm_revision" --explorer-sha "$actual_source_revision"
if "$PREFLIGHT_ONLY"; then
  printf '{"preflight":"PASS","real_execution_authorized":%s}\n' "$REAL_EXECUTION_AUTHORIZED" >"$OUTPUT_DIRECTORY/preflight_result.json"
  exit 0
fi
if ! "$REAL_EXECUTION_AUTHORIZED"; then
  echo "formal execution requires --real-execution-authorized" >&2
  exit 1
fi
printf '{"explorer_source_revision":"%s","algorithm_source_revision":"%s","build_type":"Debug","source_checkout":"%s","algorithm_checkout":"%s"}\n' "$actual_source_revision" "$algorithm_revision" "$SOURCE_CHECKOUT" "$ALGORITHM_CHECKOUT" >"$OUTPUT_DIRECTORY/deployment_manifest.json"

require_control_service() {
  local count type
  count=$(timeout 10 ros2 service list 2>/dev/null | awk '$1 == "/control_exploration" {count++} END {print count+0}')
  type=$(timeout 10 ros2 service type /control_exploration 2>/dev/null || true)
  [[ "$count" -eq 1 && "$type" == "frontier_exploration_ros2/srv/ControlExploration" ]] || {
    echo "control service identity invalid: count=$count type=$type" >&2
    return 1
  }
}

count_frontier_nodes() {
  timeout 10 ros2 node list 2>/dev/null | awk '$1 == "/frontier_explorer" {count++} END {print count+0}'
}

count_frontier_processes() {
  local count=0 pid exe base
  for proc in /proc/[0-9]*; do
    pid=${proc##*/}
    exe=$(readlink "$proc/exe" 2>/dev/null || true)
    base=${exe##*/}
    if [[ "$base" == "frontier_explorer" ]]; then count=$((count + 1)); fi
  done
  echo "$count"
}

write_frontier_process_inventory() {
  local path="$OUTPUT_DIRECTORY/frontier_process_inventory.txt"
  : > "$path"
  for proc in /proc/[0-9]*; do
    local pid=${proc##*/} exe base start cmdline
    exe=$(readlink "$proc/exe" 2>/dev/null || true); base=${exe##*/}
    [[ "$base" == "frontier_explorer" ]] || continue
    start=$(awk '{print $22}' "$proc/stat" 2>/dev/null || true)
    cmdline=$(tr '\0' ' ' < "$proc/cmdline" 2>/dev/null || true)
    {
      echo "pid=$pid"
      echo "ppid=$(awk '{print $4}' "$proc/stat" 2>/dev/null || true)"
      echo "exe=$exe"
      echo "start_ticks=$start"
      echo "cmdline=$cmdline"
      echo "cgroup=$(tr '\n' ';' < "$proc/cgroup" 2>/dev/null || true)"
      echo "maps="
      grep -E 'frontier_exploration_ros2|libtag_ch2' "$proc/maps" 2>/dev/null || true
      echo "---"
    } >> "$path"
  done
}

write_online_process_inventory() {
  local path="$OUTPUT_DIRECTORY/tag_ch2_process_inventory.txt"
  : > "$path"
  for proc in /proc/[0-9]*; do
    local pid=${proc##*/} exe base start cmdline
    exe=$(readlink "$proc/exe" 2>/dev/null || true); base=${exe##*/}
    [[ "$base" == "tag_ch2_online_decision_node" ]] || continue
    start=$(awk '{print $22}' "$proc/stat" 2>/dev/null || true)
    cmdline=$(tr '\0' ' ' < "$proc/cmdline" 2>/dev/null || true)
    {
      echo "pid=$pid"
      echo "ppid=$(awk '{print $4}' "$proc/stat" 2>/dev/null || true)"
      echo "exe=$exe"
      echo "start_ticks=$start"
      echo "cmdline=$cmdline"
      echo "cgroup=$(tr '\n' ';' < "$proc/cgroup" 2>/dev/null || true)"
      echo "maps="
      grep -E 'tag_ch2_ros_adapter|libtag_ch2' "$proc/maps" 2>/dev/null || true
      echo "---"
    } >> "$path"
  done
}

count_online_processes() {
  local count=0 pid exe base
  for proc in /proc/[0-9]*; do
    pid=${proc##*/}
    exe=$(readlink "$proc/exe" 2>/dev/null || true)
    base=${exe##*/}
    [[ "$base" == "tag_ch2_online_decision_node" ]] && count=$((count + 1))
  done
  echo "$count"
}

require_unique_frontier() {
  local nodes processes
  nodes=$(count_frontier_nodes)
  processes=$(count_frontier_processes)
  if [[ "$nodes" -ne 1 || "$processes" -ne 1 ]]; then
    echo "expected exactly one frontier_explorer node and process; nodes=$nodes processes=$processes" >&2
    return 1
  fi
}

cleanup() {
  set +e
  local stop_rc=0
  timeout 10 ros2 run frontier_exploration_ros2 frontier_exploration_ctl stop >"${OUTPUT_DIRECTORY:-.}/cleanup_stop.log" 2>&1 || stop_rc=$?
  [[ -n "${EXPLORER_PID:-}" ]] && kill -INT "$EXPLORER_PID" 2>/dev/null || true
  [[ -n "${ONLINE_PID:-}" ]] && kill -INT "$ONLINE_PID" 2>/dev/null || true
  [[ -n "${BENCHMARK_PID:-}" ]] && kill -INT "$BENCHMARK_PID" 2>/dev/null || true
  bounded_wait_pid() {
    local pid="$1" label="$2" seconds="$3" end
    [[ -n "$pid" ]] || return 0
    end=$((SECONDS + seconds))
    while kill -0 "$pid" 2>/dev/null && (( SECONDS < end )); do sleep 1; done
    if kill -0 "$pid" 2>/dev/null; then kill -TERM "$pid" 2>/dev/null || true; sleep 2; fi
    if kill -0 "$pid" 2>/dev/null; then kill -KILL "$pid" 2>/dev/null || true; fi
    wait "$pid" 2>/dev/null || true
    echo "cleanup_${label}_alive=$(kill -0 "$pid" 2>/dev/null && echo true || echo false)" >> "${OUTPUT_DIRECTORY:-.}/process_cleanup_summary.txt"
  }
  : > "${OUTPUT_DIRECTORY:-.}/process_cleanup_summary.txt"
  echo "explorer_stop_exit=$stop_rc" >> "${OUTPUT_DIRECTORY:-.}/process_cleanup_summary.txt"
  bounded_wait_pid "${EXPLORER_PID:-}" explorer 10
  bounded_wait_pid "${ONLINE_PID:-}" online 10
  bounded_wait_pid "${BENCHMARK_PID:-}" benchmark 20
}
trap cleanup EXIT INT TERM

if "$START_BOOKSTORE"; then
  /opt/benchmark_ws/launch.sh bookstore >"$OUTPUT_DIRECTORY/benchmark.log" 2>&1 &
  BENCHMARK_PID=$!
  for _ in $(seq 1 180); do
    if ! kill -0 "$BENCHMARK_PID" 2>/dev/null; then
      echo "benchmark exited before readiness" >&2
      exit 1
    fi
    planner_state=$(timeout 10 ros2 lifecycle get /planner_server 2>/dev/null || true)
    controller_state=$(timeout 10 ros2 lifecycle get /controller_server 2>/dev/null || true)
    navigator_state=$(timeout 10 ros2 lifecycle get /bt_navigator 2>/dev/null || true)
    if grep -Eq '^active([[:space:]]|\[)' <<<"$planner_state" && grep -Eq '^active([[:space:]]|\[)' <<<"$controller_state" && grep -Eq '^active([[:space:]]|\[)' <<<"$navigator_state"; then
      break
    fi
    sleep 1
  done
  grep -Eq '^active([[:space:]]|\[)' <<<"$(timeout 10 ros2 lifecycle get /planner_server 2>/dev/null)"
  grep -Eq '^active([[:space:]]|\[)' <<<"$(timeout 10 ros2 lifecycle get /controller_server 2>/dev/null)"
  grep -Eq '^active([[:space:]]|\[)' <<<"$(timeout 10 ros2 lifecycle get /bt_navigator 2>/dev/null)"
fi

# The benchmark must provide only Gazebo/SLAM/Nav2.  Refuse to continue if it
# already started an Explorer, before launching the E1-owned instance.
if [[ "$START_BOOKSTORE" == true ]]; then
  write_frontier_process_inventory
  nodes=$(count_frontier_nodes)
  processes=$(count_frontier_processes)
  if [[ "$nodes" -ne 0 || "$processes" -ne 0 ]]; then
    echo "benchmark started an unexpected frontier_explorer; nodes=$nodes processes=$processes" >&2
    exit 1
  fi
fi

ros2 launch tag_ch2_ros_adapter tag_ch2_online_decision.launch.py \
  required_source_revision:="$SOURCE_REVISION" output_directory:="$OUTPUT_DIRECTORY" \
  >"$OUTPUT_DIRECTORY/tag_ch2_online.log" 2>&1 &
ONLINE_PID=$!
ros2 launch frontier_exploration_ros2 frontier_explorer.launch.py \
  params_file:="$PARAMS_FILE" use_sim_time:=true autostart:=false \
  >"$OUTPUT_DIRECTORY/frontier_explorer.log" 2>&1 &
EXPLORER_PID=$!

for _ in $(seq 1 120); do
  node_count=$(timeout 10 ros2 node list 2>/dev/null | awk '$1 == "/frontier_explorer" {count++} END {print count+0}')
  online_count=$(timeout 10 ros2 node list 2>/dev/null | awk '$1 == "/tag_ch2_online_decision_node" {count++} END {print count+0}')
  if [[ "$node_count" -eq 1 && "$online_count" -eq 1 ]]; then break; fi
  sleep 1
done
node_count=$(timeout 10 ros2 node list 2>/dev/null | awk '$1 == "/frontier_explorer" {count++} END {print count+0}')
[[ "$node_count" -eq 1 ]] || { echo "expected exactly one /frontier_explorer, got $node_count" >&2; exit 1; }
online_count=$(timeout 10 ros2 node list 2>/dev/null | awk '$1 == "/tag_ch2_online_decision_node" {count++} END {print count+0}')
[[ "$online_count" -eq 1 ]] || { echo "expected exactly one online decision node, got $online_count" >&2; exit 1; }
require_unique_frontier
require_control_service
write_frontier_process_inventory
write_online_process_inventory
online_processes=$(count_online_processes)
[[ "$online_processes" -eq 1 ]] || {
  echo "expected exactly one tag_ch2_online_decision_node process, got $online_processes" >&2
  exit 1
}
timeout 10 ros2 topic info /explore/tag_ch2/decision_request >/dev/null
timeout 10 ros2 topic info /explore/tag_ch2/decision_result >/dev/null
ros2 run frontier_exploration_ros2 frontier_exploration_ctl start \
  >"$OUTPUT_DIRECTORY/explorer_start.log" 2>&1
timeout --signal=INT "${DURATION_S}s" bash -c 'while kill -0 "$1" 2>/dev/null; do sleep 1; done' _ "$EXPLORER_PID" || true
