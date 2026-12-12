# TAG_CH2 formal Runner gate closeout

## Status

`THREE_BASELINE_FORMAL_RUNNER_READY`

The old start-time blocks `FORMAL_REFERENCE_NOT_ADMITTED` and
`FORMAL_EVIDENCE_GATE_NOT_IMPLEMENTED` were removed. Start admission now
depends on identity, frozen resources, configuration, parameter/readiness,
Collector and G0-G8 checks. Coverage is evaluated after an Episode from saved
Collector artifacts.

The new `--offline-preflight` path exercises the formal wrapper's static gate
and run-identity path without Docker, Gazebo, ROS, Explorer Start, planner
queries, or navigation actions. It is explicitly marked `MOCKED_E1_PREFLIGHT`.
The normal production path still uses Capture → E2 → E1 and Persistent
lifecycle mode.

After a real future Episode, the wrapper invokes the simple evaluator when a
complete artifact manifest exists and writes `coverage_evaluation.json`. A
preflight writes `NOT_APPLICABLE_PRESTART`; it cannot manufacture an Episode
result.

## Three-mode checks

Original uses the existing `original_mrtsp` YAML, `mrtsp_solver=dp`, and
`--skip-tag-ch2`; its online node and query budget are `NOT_APPLICABLE`.
Heuristic and Ours use their existing online YAML and shared parameters. All
three require S0, use the same world SHA, and keep Endgame off/N/A.

## Seed boundary

The entry records the requested seed in the episode request and preflight
contract. This task does not prove that Gazebo, SLAM, Nav2, or every external
random source consumes it. Therefore `seed_applied_to_simulator` remains
`NOT_VERIFIED`; the formal contract must report recorded versus applied seed
separately.

## Evidence integrity

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

All new evaluator, ROI builder, runner gate, tests, contracts, and small result
files are committed. The archived 79021 raw evidence remains external and
immutable, identified by its existing archive and raw-map SHA.

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`

Offline tests and mocked E1 results are not described as live ROS readiness.
No real formal Episode was started.
