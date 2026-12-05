# TAG_CH2-E2 Bookstore three-mode Pilot execution plan

Status: `PILOT_CONTRACT_FROZEN_PENDING_GPT_REVIEW`. This file freezes commands; it does not authorize or execute a run.

## Entry chain and identity

The only supported chain is `capture_e2_runner.py -> run_e2_experiment.sh -> run_e1_online.sh`. Each run must use a fresh absolute evidence directory and a freshly verified deployment manifest. The pre-observation runtime source revision was `7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1`; the corrected episode-boundary observation implementation and production event test are Explorer revision `87e32da84764c55a178aee89950564b0849d0463` and must be used for any future run. An outer `--require-runtime-fingerprint` gate and E2 `--real-execution-authorized` are mandatory.

Each future command must preserve one identity across Capture, E2, E1,
Explorer and Collector: `run-id == episode-id == episode_boundary_episode_id`.
E2 exports `E2_EPISODE_ID` to E1; E1 enables the observation publisher and
passes the same ID to `collect_episode_metrics.py`. The Collector must be ready
and subscribed before Explorer Start is sent.

The following commands are templates. Replace only the documented fresh run directory and manifest values after G0; do not reuse a prior run tree.

```bash
python3 scripts/e2/capture_e2_runner.py --run-id E2-PILOT-P01-ORIGINAL --require-runtime-fingerprint --evidence-root /ABS/FRESH/P01 --timeout-s 2100 -- bash scripts/e2/run_e2_experiment.sh --real-execution-authorized --algorithm-id ORIGINAL_MRTSP --episode-id E2-PILOT-P01-ORIGINAL --output /ABS/FRESH/P01/episode --configuration scripts/e2/e2_pilot_configuration.json --scene bookstore --source-revision 87e32da84764c55a178aee89950564b0849d0463 --deployment-manifest /ABS/FRESH/P01/deployment_manifest.json --lifecycle-gate-mode persistent --duration-s 1200 --wall-time-safety-limit-s 1800
python3 scripts/e2/capture_e2_runner.py --run-id E2-PILOT-P02-HEURISTIC --require-runtime-fingerprint --evidence-root /ABS/FRESH/P02 --timeout-s 2100 -- bash scripts/e2/run_e2_experiment.sh --real-execution-authorized --algorithm-id HEURISTIC_DP_ONLINE --episode-id E2-PILOT-P02-HEURISTIC --output /ABS/FRESH/P02/episode --configuration scripts/e2/e2_pilot_configuration.json --scene bookstore --source-revision 87e32da84764c55a178aee89950564b0849d0463 --deployment-manifest /ABS/FRESH/P02/deployment_manifest.json --lifecycle-gate-mode persistent --duration-s 1200 --wall-time-safety-limit-s 1800
python3 scripts/e2/capture_e2_runner.py --run-id E2-PILOT-P03-OURS --require-runtime-fingerprint --evidence-root /ABS/FRESH/P03 --timeout-s 2100 -- bash scripts/e2/run_e2_experiment.sh --real-execution-authorized --algorithm-id TWO_STAGE_OURS_ONLINE --episode-id E2-PILOT-P03-OURS --output /ABS/FRESH/P03/episode --configuration scripts/e2/e2_pilot_configuration.json --scene bookstore --source-revision 87e32da84764c55a178aee89950564b0849d0463 --deployment-manifest /ABS/FRESH/P03/deployment_manifest.json --lifecycle-gate-mode persistent --duration-s 1200 --wall-time-safety-limit-s 1800
```

`ORIGINAL_MRTSP` is passed through with `--skip-tag-ch2`; the two TAG_CH2 modes use the same scene and infrastructure and differ only in the frozen algorithm budgets. No command may add a retry, alter fairness parameters, or dispatch a second Explorer.

## Required post-run evidence

Record runtime fingerprint, deployment identity, Start/Action/cleanup events, trusted simulation-time boundaries, odometry distance, termination class, and all missing evidence. A run without confirmed return UUID terminal `SUCCEEDED` and credible cleanup is not complete. Coverage remains `NOT_MEASURED` while the reference is unverified.
