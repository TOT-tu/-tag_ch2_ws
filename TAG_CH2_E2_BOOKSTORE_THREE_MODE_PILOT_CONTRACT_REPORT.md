# TAG_CH2-E2-BOOKSTORE-THREE-MODE-PILOT-CONTRACT report

## Status

`PILOT_CONTRACT_FROZEN_PENDING_GPT_REVIEW`

This is a contract/G0 task, not a Pilot result. Bookstore, Gazebo, SLAM, Nav2, Explorer Start, ComputePathToPose and NavigateToPose counts are all zero.

## Contract review

The frozen JSON defines the three modes, M=12/K=4, common scene and infrastructure, Bq/Bdp budgets, alpha, fairness invariants, bounded attempts, completion semantics, termination classes, metric provenance and non-admission status. The execution plan uses the verified production entry chain and requires both runtime fingerprint and explicit real-execution authorization. No automatic retry is permitted.

The offline checker invokes production `validate_config`, production metric derivation, production capture fingerprint gate, and the production E2 preflight rejection path. It does not hand-write a PASS qualification or use an empty runtime record as evidence of a completed episode.

## G0 result

`PILOT_G0_OFFLINE_ACCEPTANCE=PASS`, from `/tmp/tag_ch2_pilot_g0.json` (regenerated during this task). The checker also confirmed the controlled RMW failure exits 78 and does not start its child, and invalid scene configuration is rejected.

Relevant regression commands:

```bash
python3 scripts/e2/test_three_mode_pilot_contract.py --output /tmp/tag_ch2_pilot_g0.json
python3 scripts/e2/test_capture_e2_runner.py
python3 scripts/e2/test_e2_readiness.py
python3 scripts/e2/test_e2_online_readiness_closeout.py
python3 scripts/e2/test_experiment_metrics.py
python3 scripts/e2/test_monitor_regression.py
python3 scripts/e1/test_runner_exit_diagnostics.py
python3 -m py_compile scripts/e2/capture_e2_runner.py scripts/e2/test_three_mode_pilot_contract.py
bash -n scripts/e1/run_e1_online.sh scripts/e2/run_e2_experiment.sh
```

The production-source and test identity is the current worktree; no historical runtime result is reused. The two pre-existing untracked E1 files were preserved and not staged.

## Limitations and next step

This freezes an engineering Pilot contract only. Coverage reference remains unverified, dataset admission is not granted, and formal thesis statistics are not authorized. GPT review is required before any future run; the future run must separately satisfy ROS Runtime Policy V2 and its explicit authorization.
