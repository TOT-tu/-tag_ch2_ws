# 79021 evaluator fix test evidence

Test command:

```text
PYTHONPATH=/home/robot/tag_ch2_ws/scripts/e2:/home/robot/tag_ch2_ws/scripts/e1 \
python3 -m unittest scripts.e2.test_e2_online_readiness_closeout \
scripts.e1.test_prestart_parameter_gate scripts.e2.test_preflight_forwarding \
scripts.e2.test_ch2_formal_preflight \
scripts.e2.test_coverage_evaluator_fix_and_three_baseline \
scripts.e2.test_79021_simplified_diagnosis
```

Result: 74 tests passed. The first invocation without the required module path
failed during test import only; it did not execute an acceptance assertion. The
corrected invocation above passed.

Coverage-specific assertions include rectangle, L-shape, hollow geometry,
explicit Unknown/Free/Occupied/Outside partition, translated and rotated map
origins, raw/compressed SHA semantics, historical 0.637 m re-computation,
qualification failure, and Original/Heuristic/Ours production E2 branch
selection.

Evidence classes:

- `SYNTHETIC_TEST`: geometry and map-origin counterexamples.
- `STATIC_REVIEW`: frozen YAML, configuration, and source identity checks.
- `NOT_VERIFIED`: no real ROS or live Collector was started in this task.
