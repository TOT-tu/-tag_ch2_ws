#!/usr/bin/env bash
set -euo pipefail
mode=preflight
out=""
while (($#)); do
  case "$1" in
    --preflight) mode=preflight; shift ;;
    --real-execution-authorized) echo "REAL_EXECUTION_REQUIRES_A_NEW_AUTHORIZED_TASK" >&2; exit 2 ;;
    --output) out=$2; shift 2 ;;
    -h|--help) echo "usage: $0 --preflight [--output DIR]"; exit 0 ;;
    *) echo "unknown argument: $1" >&2; exit 2 ;;
  esac
done
[[ "$mode" == preflight ]] || exit 2
if [[ -z "$out" ]]; then out="/tmp/tag_ch2_c4_3_runtime_preflight_$(date +%Y%m%d_%H%M%S)"; fi
[[ "$out" = /* && ! -e "$out" ]] || { echo "output must be a new absolute path" >&2; exit 2; }
mkdir -p "$out"
IMAGE_NAME=autonomous-exploration-benchmark:jazzy-harmonic
IMAGE_ID=sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59
ALGORITHM_REPO=/home/robot/tag_ch2_ws
FROZEN_FRONTIER=/home/robot/TAG_CH2_FRONTIER_FROZEN_SOURCE_37db975e
DEPLOYMENT_ROOT=/home/robot/TAG_CH2_C4_3_C2_A_SOURCE_GATE_DEPLOYMENT_MmOL
explorer_host="$DEPLOYMENT_ROOT/deployment_ws/install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_explorer"
control_host="$DEPLOYMENT_ROOT/deployment_ws/install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_exploration_ctl"
exporter_host="$DEPLOYMENT_ROOT/deployment_ws/install/tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_fixed_problem_exporter"
actual_image=$(docker image inspect "$IMAGE_NAME" --format '{{.Id}}')
[[ "$actual_image" == "$IMAGE_ID" ]] || { echo "IMAGE_ID_MISMATCH" >&2; exit 3; }
set +e
docker run --rm --network none \
  -e ROS_DISTRO=jazzy -e ROS_LOCALHOST_ONLY=1 -e TAG_CH2_IMAGE_ID="$actual_image" \
  -e TAG_CH2_EXPLORER_BINARY_SHA="$(sha256sum "$explorer_host" | awk '{print $1}')" \
  -e TAG_CH2_CONTROL_BINARY_SHA="$(sha256sum "$control_host" | awk '{print $1}')" \
  -e TAG_CH2_EXPORTER_BINARY_SHA="$(sha256sum "$exporter_host" | awk '{print $1}')" \
  -e GIT_CONFIG_COUNT=2 -e GIT_CONFIG_KEY_0=safe.directory -e GIT_CONFIG_VALUE_0=/workspace/tag_ch2_ws \
  -e GIT_CONFIG_KEY_1=safe.directory -e GIT_CONFIG_VALUE_1=/workspace/frontier_exploration_ros2 \
  -v "$ALGORITHM_REPO":/workspace/tag_ch2_ws:ro -v "$FROZEN_FRONTIER":/workspace/frontier_exploration_ros2:ro \
  -v "$DEPLOYMENT_ROOT":/evidence:ro -v "$out":/preflight "$IMAGE_NAME" \
  bash -lc 'set -eo pipefail; set +u; source /opt/ros/jazzy/setup.bash; source /evidence/deployment_ws/install/setup.bash; export PYTHONPATH="/workspace/tag_ch2_ws/scripts/c2:/workspace/tag_ch2_ws/scripts/c3:/workspace/tag_ch2_ws/scripts/c4:/workspace/tag_ch2_ws/scripts/verification:${PYTHONPATH:-}"; exec python3 /workspace/tag_ch2_ws/scripts/c3/run_c4_1_c1_real_capture.py --deployment-preflight-only --run-id 1 --capture-configuration /workspace/tag_ch2_ws/TAG_CH2_C4_3_PILOT_CAPTURE_CONFIGURATION_V3.json --expected-explorer-revision 37db975e0ec26cba504a194b0d5dad2a22d6d012 --explorer-executable /evidence/deployment_ws/install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_explorer --control-executable /evidence/deployment_ws/install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_exploration_ctl --explorer-params-file /workspace/frontier_exploration_ros2/config/params.yaml --validator /workspace/tag_ch2_ws/scripts/verification/validate_c1_problem.py --benchmark-launch-script /opt/benchmark_ws/launch.sh' > "$out/preflight.log" 2>&1
exit_code=$?
set -e
printf '%s\n' "$exit_code" > "$out/exit_code.txt"
printf '%s\n' "$out" > "$out/output_path.txt"
exit "$exit_code"
