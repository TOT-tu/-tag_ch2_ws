#!/usr/bin/env bash
# Run from a separate build workspace containing source and explorer symlinks.
set -eo pipefail
mkdir -p ws deploy
export CMAKE_BUILD_PARALLEL_LEVEL=2 MAKEFLAGS=-j2
export ALG=$(git -C source rev-parse HEAD) EXP=$(git -C explorer rev-parse HEAD)
env|grep -E '^(ALG|EXP|CMAKE_BUILD_PARALLEL_LEVEL|MAKEFLAGS)='
I=sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59
test "$(docker image inspect autonomous-exploration-benchmark:jazzy-harmonic --format '{{.Id}}')" = "$I"
docker run --rm --network none --pull=never --user "$(id -u):$(id -g)" -e HOME=/tmp -e CMAKE_BUILD_PARALLEL_LEVEL -e MAKEFLAGS -e ALG -e EXP -v "$PWD/ws:/work" -v "$PWD/deploy:/validation" -v "$PWD/source:/algo:ro" -v "$PWD/explorer:/exp:ro" -w /work "$I" bash -ec '
source /opt/ros/jazzy/setup.bash
env | grep -E "^(ALG|EXP|CMAKE_BUILD_PARALLEL_LEVEL|MAKEFLAGS)="
test "$CMAKE_BUILD_PARALLEL_LEVEL" = 2; test "$MAKEFLAGS" = -j2
test "$(git -C /algo rev-parse HEAD)" = "$ALG"; test "$(git -C /exp rev-parse HEAD)" = "$EXP"
set -x
colcon build --base-paths /exp /algo/src/tag_ch2_path_refinement /algo/src/tag_ch2_ros_adapter --executor sequential --install-base /validation/install --packages-up-to tag_ch2_ros_adapter --cmake-args -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS_DEBUG=-g0 -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DFRONTIER_EXPLORATION_SOURCE_REVISION_OVERRIDE="$EXP" -DTAG_CH2_BUILD_SOURCE_REVISION_OVERRIDE="$ALG"
! grep -q -- -DNDEBUG build/*/compile_commands.json || exit 5

source /validation/install/setup.bash
export ROS_DOMAIN_ID=173 ROS_LOCALHOST_ONLY=1
for p in tag_ch2_path_refinement frontier_exploration_ros2 tag_ch2_ros_adapter; do
 base=build/$p
 case $p in
 tag_ch2_path_refinement) src=/algo/src/$p; targets="test_tag_ch2_v6_7_candidate_gain_prefilter test_tag_ch2_decision_cycle test_tag_ch2_full_plancost test_tag_ch2_v6_4_max_feasible_dp";;
 frontier_exploration_ros2) src=/exp; targets="test_tag_ch2_v6_1_explorer_acceptance test_preemption_flow test_unified_navigation_dispatch test_control_service_and_idle";;
 tag_ch2_ros_adapter) src=/algo/src/$p; targets="test_tag_ch2_v6_7_prefilter_production test_tag_ch2_v6_1_r2_prepilot_rework";;
 esac
 cmake -S $src -B $base -DBUILD_TESTING=ON
 cmake --build $base --parallel 2 --target $targets
 ! grep -q -- -DNDEBUG $base/compile_commands.json || exit 5
 for t in $targets; do
   echo RUNNING $t
   timeout 75 "$base/$t"
   echo PASS_TARGET "$t"
 done
done
'
