# Bookstore three-mode Pilot G0 checklist

This checklist is an offline gate only; all runtime actions are zero in this task. G0-CLOSEOUT-1 corrects the previous evidence attribution.

| Gate | Evidence / command | Result |
|---|---|---|
| Configuration and budgets | `python3 scripts/e2/test_three_mode_pilot_contract.py` calls production `validate_config` | PASS |
| Mode semantics and fairness | Production config plus both deployed YAML common fields | PASS |
| Entrypoint | `run_e2_experiment.sh` delegates to `run_e1_online.sh`; original path uses `--skip-tag-ch2` | PASS |
| Runtime fingerprint | Production `capture_e2_runner.py --require-runtime-fingerprint` with controlled failing RMW import; child not started, exit 78 | PASS |
| Evidence permission provenance | Prior controlled root-container/host-reader evidence, SHA equality and remote readback | PASS (controlled only) |
| Completion classification | Production `analyze()` positive/terminal-UUID failure fixture | PASS (synthetic production) |
| Metric calculation | Production `episode_interval_metrics()` sample boundaries | PASS (synthetic production) |
| Metric provenance (offline) | `python3 scripts/e2/test_episode_metric_boundary.py` exercises Explorer event schema, bounded odometry association and production `episode_interval_metrics()` | PASS (synthetic production) |
| Metric provenance (real) | No Bookstore/ROS runtime is authorized in this closeout | NOT_YET_OBSERVED |
| Controlled ROS transport | `docker run --network none ... python3 scripts/e2/test_episode_metric_ros_transport.py` | PASS (synthetic ROS2 Jazzy transport) |
| Collector readiness | Current-episode ready file requires event subscription, `/clock`, `/odom` and identity | PASS (controlled transport) |
| Heuristic zero-query DP | Current C++ `test_tag_ch2_decision_cycle` asserts Bq=0, no query/update, final DP attempt and non-fallback reason | PASS (synthetic production) |
| Invalid configuration | Production `run_e2_experiment.sh --preflight --scene invalid` rejects before output | PASS |

Command executed:

```bash
python3 scripts/e2/test_episode_metric_boundary.py
python3 scripts/e2/test_three_mode_pilot_contract.py \
  --output /tmp/tag_ch2_pilot_g0.json \
  --zero-query-test-binary /ABS/DEBUG_BUILD/tag_ch2_path_refinement/test_tag_ch2_decision_cycle
```

The placeholder is an explicit input path, not evidence. The binary must be
produced by the current Debug build before the command is run.

The three future commands use Explorer runtime revision
`76f23ce8bcf4d7bc8f604776e75c11ee5a3dd17e`; this SHA is not a historical
Bookstore run and does not authorize execution.

Additional regression commands are recorded in the closeout report. No ROS runtime, Explorer Start, planner Action, or NavigateToPose was executed.
