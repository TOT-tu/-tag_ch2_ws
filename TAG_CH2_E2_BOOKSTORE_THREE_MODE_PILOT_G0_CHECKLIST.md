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
| Metric provenance | `collect_episode_metrics.py` has no Start/frontier/return event binding | NOT_VERIFIED |
| Heuristic zero-query DP | Current C++ `test_tag_ch2_decision_cycle` asserts Bq=0, no query/update, final DP attempt and non-fallback reason | PASS (synthetic production) |
| Invalid configuration | Production `run_e2_experiment.sh --preflight --scene invalid` rejects before output | PASS |

Command executed:

```bash
python3 scripts/e2/test_three_mode_pilot_contract.py --output /tmp/tag_ch2_pilot_g0.json
```

Additional regression commands are recorded in the closeout report. No ROS runtime, Explorer Start, planner Action, or NavigateToPose was executed.
