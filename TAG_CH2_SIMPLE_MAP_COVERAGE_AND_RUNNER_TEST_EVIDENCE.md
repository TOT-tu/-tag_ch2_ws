# Simple map coverage and Runner test evidence

Commands:

```text
python3 scripts/e2/build_simple_bookstore_roi.py ...
python3 scripts/e2/tag_ch2_simple_map_coverage_evaluator.py ...
python3 scripts/e2/run_three_baseline_offline_preflight.py --output TAG_CH2_BOOKSTORE_THREE_BASELINE_PREFLIGHT_RESULT.json
PYTHONPATH=scripts/e2:scripts/e1 python3 -m unittest \
  scripts.e2.test_ch2_calibration scripts.e2.test_e2_online_readiness_closeout \
  scripts.e1.test_prestart_parameter_gate scripts.e2.test_preflight_forwarding \
  scripts.e2.test_ch2_formal_preflight scripts.e2.test_coverage_evaluator_fix_and_three_baseline \
  scripts.e2.test_simple_map_coverage_and_runner scripts.e2.test_79021_simplified_diagnosis
```

The final directed run passed 104 tests in the affected suites, plus the
three-mode E2 and formal-wrapper offline preflight. The final full regression
command is recorded in the delivery report. No Gazebo, ROS, Explorer Start,
ComputePathToPose, or NavigateToPose was sent.

Evidence classes:

- `SYNTHETIC_TEST`: map states, origin translation/rotation, ROI partition,
  and failure cases.
- `STATIC_REVIEW`: YAML, source identity, S0, and frozen world checks.
- `MOCKED_E1_PREFLIGHT`: common production entry with a controlled E1
  substitute; real ROS readiness is not claimed.
- `NOT_VERIFIED`: seed application and live Collector in this task.
