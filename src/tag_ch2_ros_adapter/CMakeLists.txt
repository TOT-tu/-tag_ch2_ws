cmake_minimum_required(VERSION 3.16)
project(tag_ch2_ros_adapter VERSION 0.1.0 LANGUAGES CXX)
set(TAG_CH2_BUILD_SOURCE_REVISION_OVERRIDE "" CACHE STRING
  "Explicit Git revision embedded in the TAG_CH2 deployment identity")
set(TAG_CH2_EXPECTED_EXPLORER_SOURCE_REVISION "" CACHE STRING
  "Explorer Git revision used by deterministic ROS identity tests")
if(TAG_CH2_BUILD_SOURCE_REVISION_OVERRIDE)
  set(TAG_CH2_BUILD_SOURCE_REVISION "${TAG_CH2_BUILD_SOURCE_REVISION_OVERRIDE}")
else()
  execute_process(
    COMMAND git -C "${CMAKE_CURRENT_SOURCE_DIR}" rev-parse --show-toplevel
    OUTPUT_VARIABLE TAG_CH2_GIT_ROOT
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    RESULT_VARIABLE TAG_CH2_ROOT_RESULT)
  execute_process(
    COMMAND git -C "${TAG_CH2_GIT_ROOT}" rev-parse --verify HEAD
    OUTPUT_VARIABLE TAG_CH2_BUILD_SOURCE_REVISION
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    RESULT_VARIABLE TAG_CH2_GIT_RESULT)
endif()
if(TAG_CH2_BUILD_SOURCE_REVISION STREQUAL "")
  set(TAG_CH2_BUILD_SOURCE_REVISION "UNKNOWN")
endif()
find_package(ament_cmake REQUIRED)
find_package(nav_msgs REQUIRED)
find_package(nav2_msgs REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_action REQUIRED)
find_package(lifecycle_msgs REQUIRED)
find_package(frontier_exploration_ros2 REQUIRED)
find_package(tag_ch2_path_refinement CONFIG REQUIRED)
find_package(Threads REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(tf2 REQUIRED)
find_package(ament_index_cpp REQUIRED)
find_package(std_srvs REQUIRED)
find_package(OpenSSL REQUIRED)

option(TAG_CH2_BUILD_REAL_FRONTIER_PROBE
  "Build the passive B2.2.2 probe against an audited frontier_exploration_ros2 source tree" OFF)
set(TAG_CH2_FRONTIER_EXPLORATION_SOURCE_DIR "" CACHE PATH
  "Audited frontier_exploration_ros2 source directory used to compile debug_analyzer.cpp")

add_library(tag_ch2_map_adapter
  src/tag_ch2_map_adapter.cpp
  src/tag_ch2_map_snapshot.cpp
  src/tag_ch2_frontier_batch_adapter.cpp
  src/tag_ch2_joint_snapshot.cpp
  src/tag_ch2_planner_query_contract.cpp
  src/tag_ch2_controlled_query.cpp
  src/tag_ch2_nav2_planner_adapter.cpp
  src/tag_ch2_query_configuration.cpp
  src/tag_ch2_query_diagnostics.cpp
  src/tag_ch2_query_lifecycle.cpp
  src/tag_ch2_online_admission.cpp
  src/tag_ch2_b3_action_scheduler.cpp
  src/tag_ch2_planner_action_executor.cpp
  src/tag_ch2_action_evidence.cpp
  src/tag_ch2_graph_confirmation.cpp
  src/tag_ch2_real_decision_oracle.cpp
  src/tag_ch2_raw_costmap_pair_observer.cpp
  src/tag_ch2_decision_ros_bridge.cpp)
target_compile_features(tag_ch2_map_adapter PUBLIC cxx_std_17)
target_compile_options(tag_ch2_map_adapter PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(tag_ch2_map_adapter PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>)
target_link_libraries(tag_ch2_map_adapter PUBLIC tag_ch2::tag_ch2_core Threads::Threads OpenSSL::Crypto
  frontier_exploration_ros2::frontier_exploration_ros2__rosidl_typesupport_cpp)
target_link_libraries(tag_ch2_map_adapter PRIVATE nlohmann_json::nlohmann_json tf2::tf2)
ament_target_dependencies(tag_ch2_map_adapter PUBLIC
  frontier_exploration_ros2 nav_msgs nav2_msgs rclcpp_action)

add_library(tag_ch2_fixed_problem_io src/tag_ch2_fixed_problem_io.cpp)
target_compile_features(tag_ch2_fixed_problem_io PUBLIC cxx_std_17)
target_compile_options(tag_ch2_fixed_problem_io PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(tag_ch2_fixed_problem_io PUBLIC tag_ch2_map_adapter PRIVATE nlohmann_json::nlohmann_json)
add_executable(tag_ch2_fixed_problem_exporter src/tag_ch2_fixed_problem_exporter.cpp)
target_link_libraries(tag_ch2_fixed_problem_exporter PRIVATE tag_ch2_fixed_problem_io nlohmann_json::nlohmann_json)
ament_target_dependencies(tag_ch2_fixed_problem_exporter PUBLIC rclcpp ament_index_cpp std_srvs)

add_executable(tag_ch2_snapshot_probe src/tag_ch2_snapshot_probe.cpp)
target_compile_features(tag_ch2_snapshot_probe PRIVATE cxx_std_17)
target_compile_options(tag_ch2_snapshot_probe PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(tag_ch2_snapshot_probe PRIVATE tag_ch2_map_adapter)
ament_target_dependencies(tag_ch2_snapshot_probe PUBLIC rclcpp nav_msgs nav2_msgs)

# Passive B2-CLOSEOUT-2 validation only: this executable subscribes to the
# formal candidate export and the two map streams.  It has no publisher,
# service client, action client, or explorer-control dependency.
add_executable(tag_ch2_joint_snapshot_validator
  src/tag_ch2_joint_snapshot_validator.cpp)
target_compile_features(tag_ch2_joint_snapshot_validator PRIVATE cxx_std_17)
target_compile_options(tag_ch2_joint_snapshot_validator PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(tag_ch2_joint_snapshot_validator PRIVATE tag_ch2_map_adapter)
ament_target_dependencies(tag_ch2_joint_snapshot_validator PUBLIC
  rclcpp nav_msgs nav2_msgs frontier_exploration_ros2)

add_executable(tag_ch2_single_edge_query src/tag_ch2_single_edge_query.cpp)
target_compile_features(tag_ch2_single_edge_query PRIVATE cxx_std_17)
target_compile_options(tag_ch2_single_edge_query PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(tag_ch2_single_edge_query PRIVATE tag_ch2_map_adapter)
ament_target_dependencies(tag_ch2_single_edge_query PUBLIC
  rclcpp rclcpp_action nav_msgs nav2_msgs frontier_exploration_ros2)

# D-Fix-3.1 passive preview only. This target has subscriptions and local
# evidence output, but no publisher, service client, or action client.
add_executable(tag_ch2_readonly_decision_probe
  src/tag_ch2_readonly_decision_probe.cpp)
target_compile_features(tag_ch2_readonly_decision_probe PRIVATE cxx_std_17)
target_compile_options(tag_ch2_readonly_decision_probe PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(tag_ch2_readonly_decision_probe PRIVATE tag_ch2_map_adapter)
ament_target_dependencies(tag_ch2_readonly_decision_probe PUBLIC
  rclcpp nav_msgs nav2_msgs frontier_exploration_ros2)

# D-Fix-3.2-C: one-shot, read-only recommendation probe.  It creates a
# ComputePathToPose client only after a legal freeze and explicit opt-in.
add_executable(tag_ch2_real_decision_probe
  src/tag_ch2_real_decision_probe.cpp)
target_compile_features(tag_ch2_real_decision_probe PRIVATE cxx_std_17)
target_compile_options(tag_ch2_real_decision_probe PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(tag_ch2_real_decision_probe PRIVATE tag_ch2_map_adapter)
ament_target_dependencies(tag_ch2_real_decision_probe PUBLIC
  rclcpp rclcpp_action nav_msgs nav2_msgs frontier_exploration_ros2)

add_executable(tag_ch2_online_decision_node
  src/tag_ch2_online_decision_node.cpp)
target_compile_features(tag_ch2_online_decision_node PRIVATE cxx_std_17)
target_compile_options(tag_ch2_online_decision_node PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(tag_ch2_online_decision_node PRIVATE tag_ch2_map_adapter)
target_link_libraries(tag_ch2_online_decision_node PRIVATE
  frontier_exploration_ros2::frontier_exploration_ros2__rosidl_typesupport_cpp)
target_link_options(tag_ch2_online_decision_node PRIVATE -Wl,--no-as-needed)
target_compile_definitions(tag_ch2_online_decision_node PRIVATE
  TAG_CH2_BUILD_SOURCE_REVISION="${TAG_CH2_BUILD_SOURCE_REVISION}")
ament_target_dependencies(tag_ch2_online_decision_node PUBLIC
  rclcpp rclcpp_action nav_msgs nav2_msgs frontier_exploration_ros2)

# C2-2: isolated reference-only client.  It is deliberately not linked to
# online Admission/DP code and has no NavigateToPose client.
add_executable(tag_ch2_controlled_query_probe src/tag_ch2_controlled_query_probe.cpp)
target_compile_features(tag_ch2_controlled_query_probe PRIVATE cxx_std_17)
target_compile_options(tag_ch2_controlled_query_probe PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(tag_ch2_controlled_query_probe PRIVATE tag_ch2_map_adapter nlohmann_json::nlohmann_json)
ament_target_dependencies(tag_ch2_controlled_query_probe PUBLIC
  rclcpp rclcpp_action nav2_msgs lifecycle_msgs)

# Passive graph-only qualification entrypoint. It shares the production graph
# confirmation helper but never constructs an Action client or executor.
add_executable(tag_ch2_graph_discovery_probe src/tag_ch2_graph_discovery_probe.cpp)
target_compile_features(tag_ch2_graph_discovery_probe PRIVATE cxx_std_17)
target_compile_options(tag_ch2_graph_discovery_probe PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(tag_ch2_graph_discovery_probe PRIVATE tag_ch2_map_adapter nlohmann_json::nlohmann_json)
ament_target_dependencies(tag_ch2_graph_discovery_probe PUBLIC rclcpp)

if(TAG_CH2_BUILD_REAL_FRONTIER_PROBE)
  find_package(frontier_exploration_ros2 REQUIRED)
  find_package(geometry_msgs REQUIRED)
  find_package(tf2_ros REQUIRED)
  set(TAG_CH2_DEBUG_ANALYZER_SOURCE
    "${TAG_CH2_FRONTIER_EXPLORATION_SOURCE_DIR}/src/debug/debug_analyzer.cpp")
  if(NOT EXISTS "${TAG_CH2_DEBUG_ANALYZER_SOURCE}")
    message(FATAL_ERROR
      "TAG_CH2_BUILD_REAL_FRONTIER_PROBE requires the audited explorer source; missing: "
      "${TAG_CH2_DEBUG_ANALYZER_SOURCE}")
  endif()

  add_library(tag_ch2_frontier_probe_contract
    src/tag_ch2_frontier_probe_contract.cpp)
  target_compile_features(tag_ch2_frontier_probe_contract PUBLIC cxx_std_17)
  target_compile_options(tag_ch2_frontier_probe_contract PRIVATE -Wall -Wextra -Wpedantic)
  target_include_directories(tag_ch2_frontier_probe_contract PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
  target_link_libraries(tag_ch2_frontier_probe_contract PUBLIC
    tag_ch2::tag_ch2_core
    frontier_exploration_ros2::frontier_exploration_ros2_core)

  add_executable(tag_ch2_real_frontier_probe
    src/tag_ch2_real_frontier_probe.cpp
    "${TAG_CH2_DEBUG_ANALYZER_SOURCE}")
  target_compile_features(tag_ch2_real_frontier_probe PRIVATE cxx_std_17)
  target_compile_options(tag_ch2_real_frontier_probe PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(tag_ch2_real_frontier_probe PRIVATE
    tag_ch2_map_adapter
    tag_ch2_frontier_probe_contract
    frontier_exploration_ros2::frontier_exploration_ros2_core)
  ament_target_dependencies(tag_ch2_real_frontier_probe PUBLIC
    geometry_msgs nav_msgs rclcpp tf2 tf2_ros)

  install(TARGETS tag_ch2_frontier_probe_contract tag_ch2_real_frontier_probe
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION lib/${PROJECT_NAME})
endif()

if(BUILD_TESTING)
  enable_testing()
  add_executable(test_tag_ch2_fixed_problem_io test/test_tag_ch2_fixed_problem_io.cpp)
  target_link_libraries(test_tag_ch2_fixed_problem_io PRIVATE tag_ch2_fixed_problem_io nlohmann_json::nlohmann_json)
  target_compile_definitions(test_tag_ch2_fixed_problem_io PRIVATE
    C1_VALIDATOR_SCRIPT="${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/verification/validate_c1_problem.py")
  add_test(NAME test_tag_ch2_fixed_problem_io COMMAND test_tag_ch2_fixed_problem_io)
  set(TAG_CH2_REAL_BATCH_EVIDENCE_CSV "" CACHE FILEPATH
    "Optional B2.2.3-A real candidate evidence CSV used for offline contract validation")
  add_executable(test_tag_ch2_map_snapshot test/test_tag_ch2_map_snapshot.cpp)
  target_compile_options(test_tag_ch2_map_snapshot PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(test_tag_ch2_map_snapshot PRIVATE tag_ch2_map_adapter)
  add_test(NAME test_tag_ch2_map_snapshot COMMAND test_tag_ch2_map_snapshot)
  add_executable(test_tag_ch2_raw_costmap_pair_observer
    test/test_tag_ch2_raw_costmap_pair_observer.cpp)
  target_compile_options(test_tag_ch2_raw_costmap_pair_observer PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(test_tag_ch2_raw_costmap_pair_observer PRIVATE tag_ch2_map_adapter)
  add_test(NAME test_tag_ch2_raw_costmap_pair_observer
    COMMAND test_tag_ch2_raw_costmap_pair_observer)
  add_executable(test_tag_ch2_joint_snapshot test/test_tag_ch2_joint_snapshot.cpp)
  target_compile_options(test_tag_ch2_joint_snapshot PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(test_tag_ch2_joint_snapshot PRIVATE tag_ch2_map_adapter)
  if(TAG_CH2_REAL_BATCH_EVIDENCE_CSV)
    target_compile_definitions(test_tag_ch2_joint_snapshot PRIVATE
      TAG_CH2_REAL_BATCH_EVIDENCE_CSV="${TAG_CH2_REAL_BATCH_EVIDENCE_CSV}")
  endif()
  add_test(NAME test_tag_ch2_joint_snapshot COMMAND test_tag_ch2_joint_snapshot)
  add_executable(test_tag_ch2_planner_query_contract
    test/test_tag_ch2_planner_query_contract.cpp)
  target_compile_options(test_tag_ch2_planner_query_contract PRIVATE
    -Wall -Wextra -Wpedantic)
  target_link_libraries(test_tag_ch2_planner_query_contract PRIVATE tag_ch2_map_adapter)
  add_test(NAME test_tag_ch2_planner_query_contract
    COMMAND test_tag_ch2_planner_query_contract)
  add_executable(test_tag_ch2_query_diagnostics
    test/test_tag_ch2_query_diagnostics.cpp)
  target_compile_options(test_tag_ch2_query_diagnostics PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(test_tag_ch2_query_diagnostics PRIVATE tag_ch2_map_adapter)
  add_test(NAME test_tag_ch2_query_diagnostics COMMAND test_tag_ch2_query_diagnostics)
  add_executable(test_tag_ch2_online_admission
    test/test_tag_ch2_online_admission.cpp)
  target_compile_options(test_tag_ch2_online_admission PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(test_tag_ch2_online_admission PRIVATE tag_ch2_map_adapter nlohmann_json::nlohmann_json)
  add_test(NAME test_tag_ch2_online_admission COMMAND test_tag_ch2_online_admission)
  add_executable(test_tag_ch2_decision_ros_bridge
    test/test_tag_ch2_decision_ros_bridge.cpp)
  target_compile_options(test_tag_ch2_decision_ros_bridge PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(test_tag_ch2_decision_ros_bridge PRIVATE tag_ch2_map_adapter)
  add_test(NAME test_tag_ch2_decision_ros_bridge COMMAND test_tag_ch2_decision_ros_bridge)
  add_executable(test_tag_ch2_planner_action_executor
    test/test_tag_ch2_planner_action_executor.cpp)
  target_compile_options(test_tag_ch2_planner_action_executor PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(test_tag_ch2_planner_action_executor PRIVATE tag_ch2_map_adapter)
  add_test(NAME test_tag_ch2_planner_action_executor
    COMMAND test_tag_ch2_planner_action_executor)
  add_executable(test_tag_ch2_graph_confirmation
    test/test_tag_ch2_graph_confirmation.cpp)
  target_compile_options(test_tag_ch2_graph_confirmation PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(test_tag_ch2_graph_confirmation PRIVATE tag_ch2_map_adapter)
  add_test(NAME test_tag_ch2_graph_confirmation COMMAND test_tag_ch2_graph_confirmation)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  add_executable(test_tag_ch2_action_evidence
    test/test_tag_ch2_action_evidence.cpp)
  target_compile_options(test_tag_ch2_action_evidence PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(test_tag_ch2_action_evidence PRIVATE tag_ch2_map_adapter)
  add_test(NAME test_tag_ch2_action_evidence COMMAND test_tag_ch2_action_evidence)
  add_test(NAME test_tag_ch2_action_evidence_python
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test/check_c3_action_evidence.py)
  set_tests_properties(test_tag_ch2_action_evidence_python PROPERTIES
    DEPENDS test_tag_ch2_action_evidence)
  add_executable(test_tag_ch2_real_decision_oracle
    test/test_tag_ch2_real_decision_oracle.cpp)
  target_compile_options(test_tag_ch2_real_decision_oracle PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(test_tag_ch2_real_decision_oracle PRIVATE tag_ch2_map_adapter)
  add_test(NAME test_tag_ch2_real_decision_oracle
    COMMAND test_tag_ch2_real_decision_oracle)
  add_executable(test_tag_ch2_v6_1_ros_acceptance
    test/test_tag_ch2_v6_1_ros_acceptance.cpp)
  target_compile_options(test_tag_ch2_v6_1_ros_acceptance PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(test_tag_ch2_v6_1_ros_acceptance PRIVATE tag_ch2_map_adapter)
  add_test(NAME test_tag_ch2_v6_1_ros_acceptance
    COMMAND test_tag_ch2_v6_1_ros_acceptance)
  add_executable(test_tag_ch2_v6_1_r1_ros_rework
    test/test_tag_ch2_v6_1_r1_ros_rework.cpp
    src/tag_ch2_online_decision_node.cpp)
  target_compile_features(test_tag_ch2_v6_1_r1_ros_rework PRIVATE cxx_std_17)
  target_compile_options(test_tag_ch2_v6_1_r1_ros_rework PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_definitions(test_tag_ch2_v6_1_r1_ros_rework PRIVATE
    TAG_CH2_ONLINE_DECISION_TEST_SEAM
    TAG_CH2_BUILD_SOURCE_REVISION="${TAG_CH2_BUILD_SOURCE_REVISION}")
  target_link_libraries(test_tag_ch2_v6_1_r1_ros_rework PRIVATE
    tag_ch2_map_adapter
    nlohmann_json::nlohmann_json
    frontier_exploration_ros2::frontier_exploration_ros2_core
    frontier_exploration_ros2::frontier_exploration_ros2__rosidl_typesupport_cpp)
  ament_target_dependencies(test_tag_ch2_v6_1_r1_ros_rework PUBLIC
    rclcpp rclcpp_action nav_msgs nav2_msgs frontier_exploration_ros2)
  add_test(NAME test_tag_ch2_v6_1_r1_ros_rework
    COMMAND test_tag_ch2_v6_1_r1_ros_rework)
  set_tests_properties(test_tag_ch2_v6_1_r1_ros_rework PROPERTIES TIMEOUT 15)
  add_executable(test_tag_ch2_v6_1_r2_prepilot_rework
    test/test_tag_ch2_v6_1_r2_prepilot_rework.cpp
    src/tag_ch2_online_decision_node.cpp)
  target_compile_features(test_tag_ch2_v6_1_r2_prepilot_rework PRIVATE cxx_std_17)
  target_compile_options(test_tag_ch2_v6_1_r2_prepilot_rework PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_definitions(test_tag_ch2_v6_1_r2_prepilot_rework PRIVATE
    TAG_CH2_ONLINE_DECISION_TEST_SEAM
    TAG_CH2_BUILD_SOURCE_REVISION="${TAG_CH2_BUILD_SOURCE_REVISION}")
  target_link_libraries(test_tag_ch2_v6_1_r2_prepilot_rework PRIVATE
    tag_ch2_map_adapter
    nlohmann_json::nlohmann_json
    frontier_exploration_ros2::frontier_exploration_ros2_core
    frontier_exploration_ros2::frontier_exploration_ros2__rosidl_typesupport_cpp)
  ament_target_dependencies(test_tag_ch2_v6_1_r2_prepilot_rework PUBLIC
    rclcpp rclcpp_action nav_msgs nav2_msgs frontier_exploration_ros2)
  add_test(NAME test_tag_ch2_v6_1_r2_prepilot_rework
    COMMAND test_tag_ch2_v6_1_r2_prepilot_rework)
  set_tests_properties(test_tag_ch2_v6_1_r2_prepilot_rework PROPERTIES TIMEOUT 30)
  add_executable(test_tag_ch2_v6_4_ros_and_replay
    test/test_tag_ch2_v6_4_ros_and_replay.cpp
    src/tag_ch2_online_decision_node.cpp)
  target_compile_features(test_tag_ch2_v6_4_ros_and_replay PRIVATE cxx_std_17)
  target_compile_options(test_tag_ch2_v6_4_ros_and_replay PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_definitions(test_tag_ch2_v6_4_ros_and_replay PRIVATE
    TAG_CH2_ONLINE_DECISION_TEST_SEAM
    TAG_CH2_BUILD_SOURCE_REVISION="${TAG_CH2_BUILD_SOURCE_REVISION}")
  target_link_libraries(test_tag_ch2_v6_4_ros_and_replay PRIVATE
    tag_ch2_map_adapter
    nlohmann_json::nlohmann_json
    frontier_exploration_ros2::frontier_exploration_ros2_core
    frontier_exploration_ros2::frontier_exploration_ros2__rosidl_typesupport_cpp)
  ament_target_dependencies(test_tag_ch2_v6_4_ros_and_replay PUBLIC
    rclcpp rclcpp_action nav_msgs nav2_msgs frontier_exploration_ros2)
  add_test(NAME test_tag_ch2_v6_4_ros_and_replay
    COMMAND test_tag_ch2_v6_4_ros_and_replay)
  set_tests_properties(test_tag_ch2_v6_4_ros_and_replay PROPERTIES TIMEOUT 30)
  add_executable(test_tag_ch2_v6_5_pre_truncation_logging
    test/test_tag_ch2_v6_5_pre_truncation_logging.cpp
    src/tag_ch2_online_decision_node.cpp)
  target_compile_features(test_tag_ch2_v6_5_pre_truncation_logging PRIVATE cxx_std_17)
  target_compile_options(test_tag_ch2_v6_5_pre_truncation_logging PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_definitions(test_tag_ch2_v6_5_pre_truncation_logging PRIVATE
    TAG_CH2_ONLINE_DECISION_TEST_SEAM
    TAG_CH2_BUILD_SOURCE_REVISION="${TAG_CH2_BUILD_SOURCE_REVISION}")
  target_link_libraries(test_tag_ch2_v6_5_pre_truncation_logging PRIVATE
    tag_ch2_map_adapter
    nlohmann_json::nlohmann_json
    frontier_exploration_ros2::frontier_exploration_ros2_core
    frontier_exploration_ros2::frontier_exploration_ros2__rosidl_typesupport_cpp)
  ament_target_dependencies(test_tag_ch2_v6_5_pre_truncation_logging PUBLIC
    rclcpp rclcpp_action nav_msgs nav2_msgs frontier_exploration_ros2)
  add_test(NAME test_tag_ch2_v6_5_pre_truncation_logging
    COMMAND test_tag_ch2_v6_5_pre_truncation_logging)
  set_tests_properties(test_tag_ch2_v6_5_pre_truncation_logging PROPERTIES TIMEOUT 30)
  add_executable(test_tag_ch2_v6_7_prefilter_production
    test/test_tag_ch2_v6_7_prefilter_production.cpp
    src/tag_ch2_online_decision_node.cpp)
  target_compile_options(test_tag_ch2_v6_7_prefilter_production PRIVATE
    -Wall -Wextra -Wpedantic)
  target_compile_definitions(test_tag_ch2_v6_7_prefilter_production PRIVATE
    TAG_CH2_ONLINE_DECISION_TEST_SEAM
    TAG_CH2_BUILD_SOURCE_REVISION="${TAG_CH2_BUILD_SOURCE_REVISION}")
  target_link_libraries(test_tag_ch2_v6_7_prefilter_production PRIVATE
    tag_ch2_map_adapter
    nlohmann_json::nlohmann_json
    frontier_exploration_ros2::frontier_exploration_ros2_core
    frontier_exploration_ros2::frontier_exploration_ros2__rosidl_typesupport_cpp)
  ament_target_dependencies(test_tag_ch2_v6_7_prefilter_production PUBLIC
    rclcpp rclcpp_action nav_msgs nav2_msgs frontier_exploration_ros2)
  add_test(NAME test_tag_ch2_v6_7_prefilter_production
    COMMAND test_tag_ch2_v6_7_prefilter_production)
  set_tests_properties(test_tag_ch2_v6_7_prefilter_production PROPERTIES TIMEOUT 30)
  # Retired in V6: these three targets were deterministic Currency recovery
  # chains for the removed pre-V6 production contract. Their historical source
  # and results remain in Git/archive refs; they are not V6 regression gates.
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  add_test(NAME test_tag_ch2_fixed_problem_validation COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/test/check_fixed_problem.py
    ${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/verification/validate_c1_problem.py)
  set_tests_properties(test_tag_ch2_fixed_problem_validation PROPERTIES DEPENDS test_tag_ch2_fixed_problem_io)
  add_test(NAME test_tag_ch2_controlled_environment COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/c2/test_controlled_environment.py)
  set_tests_properties(test_tag_ch2_controlled_environment PROPERTIES
    DEPENDS test_tag_ch2_fixed_problem_io)
  add_test(NAME test_tag_ch2_selection_trace_json
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test/check_selection_trace_json.py)
  set_tests_properties(test_tag_ch2_selection_trace_json PROPERTIES
    DEPENDS test_tag_ch2_real_decision_probe_support)
  add_test(NAME test_tag_ch2_c4_1_c2_fix_1
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/c3/tests/test_c4_1_c2_fix_1.py)
  add_test(NAME test_tag_ch2_c4_1_c2_fix_1_patch_1
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/c3/tests/test_c4_1_c2_fix_1_patch_1.py)
  add_executable(test_tag_ch2_real_decision_probe_support
    test/test_tag_ch2_real_decision_probe_support.cpp)
  target_compile_options(test_tag_ch2_real_decision_probe_support PRIVATE
    -Wall -Wextra -Wpedantic)
  target_link_libraries(test_tag_ch2_real_decision_probe_support PRIVATE tag_ch2_map_adapter)
  add_test(NAME test_tag_ch2_real_decision_probe_support
    COMMAND test_tag_ch2_real_decision_probe_support)
  add_executable(test_tag_ch2_batch_sampling test/test_tag_ch2_batch_sampling.cpp)
  target_compile_options(test_tag_ch2_batch_sampling PRIVATE -Wall -Wextra -Wpedantic)
  target_include_directories(test_tag_ch2_batch_sampling PRIVATE include)
  add_test(NAME test_tag_ch2_batch_sampling COMMAND test_tag_ch2_batch_sampling)
  if(TAG_CH2_BUILD_REAL_FRONTIER_PROBE)
    add_executable(test_tag_ch2_frontier_probe_contract
      test/test_tag_ch2_frontier_probe_contract.cpp)
    target_compile_options(test_tag_ch2_frontier_probe_contract PRIVATE
      -Wall -Wextra -Wpedantic)
    target_link_libraries(test_tag_ch2_frontier_probe_contract PRIVATE
      tag_ch2_frontier_probe_contract)
    add_test(NAME test_tag_ch2_frontier_probe_contract
      COMMAND test_tag_ch2_frontier_probe_contract)
  endif()
endif()

install(TARGETS tag_ch2_map_adapter EXPORT tag_ch2_map_adapter_targets
  ARCHIVE DESTINATION lib LIBRARY DESTINATION lib RUNTIME DESTINATION bin)
install(TARGETS tag_ch2_fixed_problem_io ARCHIVE DESTINATION lib LIBRARY DESTINATION lib)
install(TARGETS tag_ch2_fixed_problem_exporter DESTINATION lib/${PROJECT_NAME})
install(PROGRAMS ${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/verification/validate_c1_problem.py
  DESTINATION share/${PROJECT_NAME}/scripts)
install(TARGETS tag_ch2_snapshot_probe tag_ch2_joint_snapshot_validator tag_ch2_single_edge_query
  tag_ch2_readonly_decision_probe tag_ch2_real_decision_probe tag_ch2_controlled_query_probe
  tag_ch2_online_decision_node
  tag_ch2_graph_discovery_probe
  DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY include/ DESTINATION include)
install(DIRECTORY launch config DESTINATION share/${PROJECT_NAME})
ament_export_targets(tag_ch2_map_adapter_targets HAS_LIBRARY_TARGET)
ament_export_dependencies(
  tf2 nlohmann_json
  frontier_exploration_ros2 nav_msgs nav2_msgs tag_ch2_path_refinement Threads)
ament_package()
