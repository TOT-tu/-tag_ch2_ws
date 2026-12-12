# Chapter 2 formal readiness matrix — simple coverage closeout

| item | status | evidence boundary |
| --- | --- | --- |
| fixed S0 for all three modes | PASS | static validators and offline Runner preflight |
| fixed indoor ROI | PASS | static SDF-derived polygon, 192.825 m² |
| raw OccupancyGrid metric | PASS | decompressed Collector bytes and state partition |
| 79021 exploration-end simple coverage | PASS_DIAGNOSTIC | 91.3198496%, not formal world-truth certification |
| map/ROI transform check | LIMITED | historical start TF candidate; S1 archive, temporal qualification limited |
| Original MRTSP semantics | PASS_STATIC | `mrtsp_solver=dp`, `--skip-tag-ch2` |
| common Capture → E2 → E1 entry | PASS_STATIC | all three production E2 branches exercised |
| Collector live readiness | NOT_VERIFIED | no ROS/Gazebo allowed this task |
| seed application | NOT_VERIFIED | recorded seed is not proof of simulator consumption |
| formal real pilot authorization | FALSE | requires separate task and full live G0-G8 |

## Q1–Q16

1. Yes. Complete OccupancyGrid bytes directly produce known/free/occupied/
   unknown canvas areas.
2. ROI is the fixed polygon derived from the frozen Bookstore outer-wall SDF
   projection; internal obstacles remain in the denominator.
3. Yes. It is generated before and independently of algorithm outputs.
4. Candidate world-to-map transform uses the saved initial Gazebo pose and
   initial map→odom→base TF, with map Origin translation and yaw applied.
5. Yes. Outside, Unknown, Free, and Occupied are disjoint.
6. 79021 exploration-end ROI coverage is `91.3198496046%`; return/cleanup is
   `91.4430182808%` and is auxiliary.
7. The ROI is not a small result-fitted region; its fixed area is 192.825 m²,
   with 2.9775 m² reported as one-cell boundary uncertainty. Ordinary
   boundary/model limitations remain explicit.
8. No further complex Gazebo geometry registration is required for this
   simple metric.
9. Yes, all use S0.
10. Yes, Original retains MRTSP DP.
11. Yes, the old S1 V1 qualification is no longer a start gate.
12. Yes, old placeholder gates are replaced by identity/configuration/readiness
    checks and post-run evaluation.
13. The existing G0-G8 and Persistent gate remain in the normal path; live
    completion is not claimed here.
14. Yes by existing Collector design and historical 79021 evidence; live
    current-task collection is not run.
15. Seed is recorded; application to Gazebo/SLAM/Nav2 is `NOT_VERIFIED`.
16. The offline necessary conditions are ready for independent review, but a
    real three-baseline pilot still requires a new explicit authorization and
    live G0-G8 evidence.

## Final status

- `SIMPLE_MAP_COVERAGE_READY`
- `THREE_BASELINE_FORMAL_RUNNER_READY`
- `NOT_READY_FOR_REAL_PILOT`
- `FORMAL_EPISODE_AUTHORIZED=false`
