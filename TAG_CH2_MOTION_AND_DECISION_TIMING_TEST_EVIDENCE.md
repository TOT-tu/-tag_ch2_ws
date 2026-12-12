# Motion and decision timing test evidence

Task: `TAG_CH2-CH2-S0-MEASUREMENT-CHAIN-RECOVERY-AND-MOTION-FAIRNESS-VERIFY`.

| Scope | Command or entry | Observation |
|---|---|---|
| Synthetic Gazebo/coverage | `python3 -m unittest scripts.e2.test_coverage_evaluator_fix_and_three_baseline scripts.e2.test_simple_map_coverage_and_runner -q` | 37/37 PASS, including timestamp/entity/pose negative cases; 98406 raw unavailable |
| Synthetic Observer/metrics/parity | `PYTHONPATH=scripts/e2 python3 -m unittest scripts.e2.test_nav_stall_observer scripts.e2.test_nav_stall_observer_e1_e2_integration scripts.e2.test_experiment_metrics scripts.e2.test_motion_fairness -q` | 26/26 PASS; first invocation lacked PYTHONPATH and import failed before correction |
| Shell | `bash -n scripts/e1/run_e1_online.sh scripts/e2/run_ch2_formal_bookstore.sh` | PASS |
| Jazzy Debug | `colcon build --packages-up-to tag_ch2_ros_adapter` with Algorithm `b20124c0f60ce29330093813bab22533d1ee16f3`, Explorer `11bf6c2a542d05c924d1902e1e72588f9932ece2` | 3 packages built; Debug, no NDEBUG override |
| Core CTest | `ctest --test-dir /validation/build/tag_ch2_path_refinement --output-on-failure` | 17/17 PASS |
| ROS Adapter CTest | `ctest --test-dir /validation/build/tag_ch2_ros_adapter -R 'test_tag_ch2_(online_admission|planner_action_executor|real_decision_oracle|real_refreeze|deterministic_ros_chain|two_consecutive_currency_recovery|six_consecutive_currency_recovery)' --output-on-failure` | 7/7 PASS |
| No Gazebo preflight | `bash scripts/e2/run_ch2_formal_bookstore.sh --preflight ... --run-id 98407 --algorithm heuristic --engineering-pilot` | `preflight_forwarding_status=PASS`, container removed, Start 0 |
| Real 98408 | same production chain, `--real-execution-authorized --run-id 98408` | pose PASS, Start 1, return PASS, Collector cleanup FAIL; container removed, exit 137 |

Actual production evidence is outside Git under `/home/robot/TAG_CH2_S0_MOTION_PREFLIGHT_20261212_98407` and `/home/robot/TAG_CH2_S0_MOTION_REAL_20261212_98408`. The audit scripts and generated matrix/summary JSON are versioned. The 98408 G8 failure means full map, certified ROI, Observer shutdown and timing overhead checks remain `NOT_VERIFIED`. No production timing instrumentation for full decision or Currency recovery was added; its overhead test is therefore `NOT_RUN`.
