# TAG_CH2-C4-3-C2-A Pilot Capture and Freeze Report

Status: **INCOMPLETE（RUN-1九槽已执行，但没有获得可选Problem）**

## Identity and gates

- Algorithm HEAD used for the final attempt: `4d7f1ff876b8d77b0152e229e96a06de2d98a632` (pushed to `origin/main`).
- Explorer SHA: `37db975e0ec26cba504a194b0d5dad2a22d6d012`.
- Image: `autonomous-exploration-benchmark:jazzy-harmonic`, `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`.
- PA-T1, PA-T2, PA-T3, PA-T4 and PA-T5: `PASS` (`SYNTHETIC_TEST_ONLY`); Debug deployment build completed.
- PA-3 execution source: `/home/robot/TAG_CH2_C4_3_C2_A_PILOT_RUN_20261124_R11`.

## Real pilot result

The production orchestrator started exactly one independent container for `PILOT-01` and performed no Explorer Start, no C1 Exporter Action submission and no C3 reference query. The readiness gate stopped the episode before Start with:

`bounded readiness timeout: planner ACTIVE and raw Costmap`

The preceding readiness state reached SLAM/OccupancyGrid but did not obtain a usable planner/raw Costmap pair. Benchmark evidence shows Gazebo/robot spawning succeeded after headless Qt configuration; the remaining log contains repeated `base_link`→`map` extrapolation and costmap transform waits. No inference is made beyond these recorded facts. Slots `PILOT-02`…`PILOT-09` are explicitly `NOT_RUN` under the protocol safety-stop rule.

Counts: planned slots 9; environment starts 1; formal exploration starts 0; exported Problems 0; strict C1 Problems 0; NavigateToPose dispatches 0; C1 Exporter submissions 0; C3 reference submissions 0; selected M2/M3/M4 = 0/0/0; new L3 qualifications 0; new risk exports 0.

The produced freeze directory is an empty, `REAL_ROS_EVIDENCE`-labelled selection with all nine attempt states preserved. It is not a valid selected-case dataset and does not authorize C4-3-C2-B.

## Evidence and boundaries

Small extracted artifacts are under [`TAG_CH2_C4_3_C2_A_PILOT_CAPTURE_AND_FREEZE_ARTIFACTS`](TAG_CH2_C4_3_C2_A_PILOT_CAPTURE_AND_FREEZE_ARTIFACTS). `artifact_inventory.json` records SHA-256 and distinguishes extracted/derived files from the external raw run directory. Full logs remain outside Git. No reference batch, ComputePathToPose, risk export or L3 evidence was created.

Evidence labels: offline gates `SYNTHETIC_TEST_ONLY`; the one real deployment attempt and its lifecycle summary `REAL_ROS_EVIDENCE`; strict source-map association `NOT_VERIFIED`.

## RUN-1 result (2026-11-24)

After comparing R11 with the historical successful deployment, the orchestrator was corrected to use bridge networking, 1 GiB shared memory, X11/Qt runtime settings, and the production strict validator CLI. The fixed source was `6ffb07e125431f37a48178d1f822ba9ea1232bff` locally. All nine authorized slots were then executed in order. Each slot had exactly one Explorer Start and a confirmed Stop; all nine ended `NO_ELIGIBLE_CAPTURE`, with zero exported Problems and zero NavigateToPose dispatches. No slot was retried. `PILOT-01` through `PILOT-09` are preserved in `/home/robot/TAG_CH2_C4_3_C2_A_PILOT_RUN_20261124_R12`.

The R11 readiness blockage is therefore classified as `SUPPORTED_FAILURE_MECHANISM` for the prior deployment mismatch, not as an algorithm defect. RUN-1 itself reached the readiness gate and completed bounded episodes, but the environment produced no formal candidate event. The selection freeze is valid as an empty `REAL_ROS_EVIDENCE` result only; no selected case, reference batch, L3 qualification or risk export exists.

## Remaining work

Resolve the fixed deployment's planner/raw-Costmap readiness issue (without changing selection or algorithm rules), then obtain explicit authorization to rerun the bounded pilot. Do not count this blocked attempt as a successful episode or infer target-M availability.
