cmake_minimum_required(VERSION 3.16)
project(tag_ch2_path_refinement VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(tag_ch2_core
  src/tag_ch2_cost_model.cpp
  src/tag_ch2_candidate_contract.cpp
  src/tag_ch2_competition.cpp
  src/tag_ch2_refinement.cpp
  src/tag_ch2_geometry.cpp
  src/tag_ch2_grid_geometry.cpp
  src/tag_ch2_fast_corridor.cpp
  src/tag_ch2_occupancy_features.cpp
  src/tag_ch2_cost_features.cpp
  src/tag_ch2_risk_features.cpp
  src/tag_ch2_online_decision.cpp
  src/tag_ch2_query_selection.cpp
  src/tag_ch2_decision_cycle.cpp
  src/tag_ch2_da_etpp.cpp
  src/tag_ch2_full_plancost.cpp
  src/tag_ch2_offline_evaluator.cpp)
target_include_directories(tag_ch2_core
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_compile_options(tag_ch2_core PRIVATE -Wall -Wextra -Wpedantic)
target_compile_features(tag_ch2_core PUBLIC cxx_std_17)

add_executable(tag_ch2_risk_export_worker
  tools/tag_ch2_risk_export_worker.cpp)
target_link_libraries(tag_ch2_risk_export_worker PRIVATE tag_ch2_core)
target_compile_options(tag_ch2_risk_export_worker PRIVATE -Wall -Wextra -Wpedantic)

add_executable(tag_ch2_risk_reference_audit
  tools/tag_ch2_risk_reference_audit.cpp)
target_link_libraries(tag_ch2_risk_reference_audit PRIVATE tag_ch2_core)
target_compile_options(tag_ch2_risk_reference_audit PRIVATE -Wall -Wextra -Wpedantic)

add_executable(tag_ch2_offline_strategy_evaluator
  tools/tag_ch2_offline_strategy_evaluator.cpp)
target_link_libraries(tag_ch2_offline_strategy_evaluator PRIVATE tag_ch2_core)
target_compile_options(tag_ch2_offline_strategy_evaluator PRIVATE -Wall -Wextra -Wpedantic)

include(CTest)
if(BUILD_TESTING)
  foreach(test_name IN ITEMS
      cost_model candidate_contract competition refinement geometry grid_geometry fast_corridor occupancy_features
      cost_features risk_features integration online_decision query_selection decision_cycle)
    add_executable(test_tag_ch2_${test_name}
      test/test_tag_ch2_${test_name}.cpp)
    target_link_libraries(test_tag_ch2_${test_name} PRIVATE tag_ch2_core)
    target_compile_options(test_tag_ch2_${test_name} PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME test_tag_ch2_${test_name} COMMAND test_tag_ch2_${test_name})
  endforeach()
  add_executable(test_tag_ch2_full_plancost test/test_tag_ch2_full_plancost.cpp)
  target_link_libraries(test_tag_ch2_full_plancost PRIVATE tag_ch2_core)
  target_compile_options(test_tag_ch2_full_plancost PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME test_tag_ch2_full_plancost COMMAND test_tag_ch2_full_plancost)
  add_executable(test_tag_ch2_v6_1_core_acceptance test/test_tag_ch2_v6_1_core_acceptance.cpp)
  target_link_libraries(test_tag_ch2_v6_1_core_acceptance PRIVATE tag_ch2_core)
  target_compile_options(test_tag_ch2_v6_1_core_acceptance PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME test_tag_ch2_v6_1_core_acceptance COMMAND test_tag_ch2_v6_1_core_acceptance)
  add_executable(test_tag_ch2_v6_4_max_feasible_dp test/test_tag_ch2_v6_4_max_feasible_dp.cpp)
  target_link_libraries(test_tag_ch2_v6_4_max_feasible_dp PRIVATE tag_ch2_core)
  target_compile_options(test_tag_ch2_v6_4_max_feasible_dp PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME test_tag_ch2_v6_4_max_feasible_dp COMMAND test_tag_ch2_v6_4_max_feasible_dp)
  add_executable(test_tag_ch2_v6_7_candidate_gain_prefilter
    test/test_tag_ch2_v6_7_candidate_gain_prefilter.cpp)
  target_link_libraries(test_tag_ch2_v6_7_candidate_gain_prefilter PRIVATE tag_ch2_core)
  target_compile_options(test_tag_ch2_v6_7_candidate_gain_prefilter PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME test_tag_ch2_v6_7_candidate_gain_prefilter
    COMMAND test_tag_ch2_v6_7_candidate_gain_prefilter)
  add_executable(test_tag_ch2_decision_relevant_currency
    test/test_tag_ch2_decision_relevant_currency.cpp)
  target_link_libraries(test_tag_ch2_decision_relevant_currency PRIVATE tag_ch2_core)
  target_compile_options(test_tag_ch2_decision_relevant_currency PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME test_tag_ch2_decision_relevant_currency
    COMMAND test_tag_ch2_decision_relevant_currency)
  add_executable(test_tag_ch2_offline_evaluator
    test/test_tag_ch2_offline_evaluator.cpp)
  target_link_libraries(test_tag_ch2_offline_evaluator PRIVATE tag_ch2_core)
  target_compile_options(test_tag_ch2_offline_evaluator PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME test_tag_ch2_offline_evaluator COMMAND test_tag_ch2_offline_evaluator)
  add_executable(test_tag_ch2_da_etpp
    test/test_tag_ch2_da_etpp.cpp)
  target_link_libraries(test_tag_ch2_da_etpp PRIVATE tag_ch2_core)
  target_compile_options(test_tag_ch2_da_etpp PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME test_tag_ch2_da_etpp COMMAND test_tag_ch2_da_etpp)
  add_executable(test_tag_ch2_cost_model_golden
    test/test_tag_ch2_cost_model_golden.cpp)
  target_link_libraries(test_tag_ch2_cost_model_golden PRIVATE tag_ch2_core)
  target_compile_options(test_tag_ch2_cost_model_golden PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME test_tag_ch2_cost_model_golden COMMAND test_tag_ch2_cost_model_golden)
  add_executable(test_tag_ch2_v6_8_exhaustive_65536_and_four_mode
    test/test_tag_ch2_v6_8_exhaustive_65536_and_four_mode.cpp)
  target_link_libraries(test_tag_ch2_v6_8_exhaustive_65536_and_four_mode PRIVATE tag_ch2_core)
  target_compile_options(test_tag_ch2_v6_8_exhaustive_65536_and_four_mode PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME test_tag_ch2_v6_8_exhaustive_65536_and_four_mode
    COMMAND test_tag_ch2_v6_8_exhaustive_65536_and_four_mode)
  find_package(Threads REQUIRED)
  target_link_libraries(test_tag_ch2_integration PRIVATE Threads::Threads)
endif()

add_executable(tag_ch2_v6_8_dp_timing_bench
  tools/tag_ch2_v6_8_dp_timing_bench.cpp)
target_link_libraries(tag_ch2_v6_8_dp_timing_bench PRIVATE tag_ch2_core)
target_compile_options(tag_ch2_v6_8_dp_timing_bench PRIVATE -Wall -Wextra -Wpedantic)

include(CMakePackageConfigHelpers)
configure_package_config_file(
  cmake/tag_ch2_path_refinementConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/tag_ch2_path_refinementConfig.cmake
  INSTALL_DESTINATION lib/cmake/tag_ch2_path_refinement)
write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/tag_ch2_path_refinementConfigVersion.cmake
  VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion)
install(TARGETS tag_ch2_core EXPORT tag_ch2_core_targets
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin)
install(TARGETS tag_ch2_risk_export_worker RUNTIME DESTINATION bin)
install(TARGETS tag_ch2_risk_reference_audit RUNTIME DESTINATION bin)
install(TARGETS tag_ch2_offline_strategy_evaluator RUNTIME DESTINATION bin)
install(DIRECTORY include/ DESTINATION include)
install(EXPORT tag_ch2_core_targets NAMESPACE tag_ch2::
  DESTINATION lib/cmake/tag_ch2_path_refinement)
install(FILES
  ${CMAKE_CURRENT_BINARY_DIR}/tag_ch2_path_refinementConfig.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/tag_ch2_path_refinementConfigVersion.cmake
  DESTINATION lib/cmake/tag_ch2_path_refinement)
