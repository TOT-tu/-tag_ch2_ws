# TAG_CH2-E2-BOOKSTORE-THREE-MODE-PILOT-CONTRACT report

## Status

`PILOT_CONTRACT_FROZEN_PENDING_GPT_REVIEW`

This is a contract/G0 task, not a Pilot result. Bookstore, Gazebo, SLAM, Nav2, Explorer Start, ComputePathToPose and NavigateToPose counts are all zero.

G0-CLOSEOUT-1 found that the former all-boolean summary overclaimed three items: permission was inferred from the RMW gate, completion was source-token based, and zero-query semantics did not execute the C++ production cycle. The closeout changes these to direct evidence and preserves `NOT_VERIFIED` where the production chain is incomplete.

## Contract review

The frozen JSON defines the three modes, M=12/K=4, common scene and infrastructure, Bq/Bdp budgets, alpha, fairness invariants, bounded attempts, completion semantics, termination classes, metric provenance and non-admission status. The execution plan uses the verified production entry chain and requires both runtime fingerprint and explicit real-execution authorization. No automatic retry is permitted. Target-coverage stopping is disabled while the coverage reference is unverified.

The offline checker invokes production `validate_config`, production metric derivation, production capture fingerprint gate, and the production E2 preflight rejection path. It does not hand-write a PASS qualification or use an empty runtime record as evidence of a completed episode.

## G0 result

The superseded `/tmp/tag_ch2_pilot_g0.json` PASS summary is not reused. The corrected closeout result is `PILOT_G0_OFFLINE_ACCEPTANCE=PARTIAL`: production zero-query and completion tests pass, but production Episode event-to-sample provenance remains `NOT_VERIFIED`.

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

See `TAG_CH2_E2_BOOKSTORE_THREE_MODE_PILOT_G0_CLOSEOUT_REPORT.md` for the closeout matrix and unresolved metric provenance.

## Limitations and next step

This freezes an engineering Pilot contract only. Coverage reference remains unverified, dataset admission is not granted, and formal thesis statistics are not authorized. GPT review is required before any future run; the future run must separately satisfy ROS Runtime Policy V2 and its explicit authorization.
