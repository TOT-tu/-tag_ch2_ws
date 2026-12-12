# Chapter 2 frozen experiment protocol V1

Two scenes: Bookstore and Corridor. Three algorithms: Original MRTSP, Heuristic DP and Ours Two-Stage. Formal design is 2 scenes × 3 algorithms × 10 episodes = 60 episodes; historical 98201/98202/98203/98302 are engineering pilots and do not count.

Use a shared fixed Problem, fixed versions, common start per scene, predeclared run order, preserve failures/timeouts, and retain per-episode identity, pose, map, TF, navigation and cleanup evidence. Report completion rate, time, distance, fixed-ROI metric where qualified, and computation overhead with uncertainty analysis.

Query-strategy comparison retains: `HEURISTIC_DP`, `RANDOM`, `RISK_ONLY`, `SENSITIVITY_ONLY`, `ONE_STAGE_ADAPTIVE`, `TWO_STAGE_OURS`, `FULL_QUERY_REFERENCE`. Query budgets are `Bq∈{0,1,2,3,6}`. Record reference-decision loss, first-goal agreement, actual queries, Planner time, risk/sensitivity/DP time and decision overhead.

Risk/sensitivity validity is assessed separately from online completion: compare risk with planning-path cost deviation, isolate single risk features, measure sensitivity and reference-first-goal changes, estimate critical perturbation δ*, and record whether actual path-cost correction changes the first goal. A valid output is not by itself a quality-verified decision.

No experiment was started in this task. Future execution requires a separate explicit runtime authorization and the frozen G0–G8/Persistent lifecycle procedure.
