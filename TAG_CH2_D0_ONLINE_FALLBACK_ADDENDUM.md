# TAG_CH2 D0 online fallback addendum

Continue-2 verification (2026-11-30): offline production tests confirmed raw-only pre-submit currency propagation and independent baseline qualification. Real readiness was blocked by Gazebo rendering/sensor infrastructure: GUI mode lacked X11, server-only mode produced no GPU-lidar Costmap, and headless rendering segfaulted in OpenGL. No Explorer Start or planning Action was sent; no online fallback success is claimed.

This addendum records the bounded practical fallback policy; it does not alter the frozen D0 algorithm or the strict currency rules.

1. A normal `REFINEMENT` request keeps the existing query budget and two-stage decision cycle.
2. After a recoverable, identity-bound refinement failure whose action cleanup is confirmed, Explorer may issue at most one `BASELINE_FALLBACK` request for that navigation opportunity.
3. The online node maps that request to a zero-query decision cycle (`query_budget=0`). The cycle rebuilds the current baseline input and uses the production baseline DP path; it does not reuse the old WORKING matrix or stale query result. Baseline qualification is independent from strict refinement currency: a raw Costmap content-only change may be tolerated, while epoch, candidate/source, endpoint, geometry, parameter, planner, or missing-data invalidity remains a hard rejection. The resulting matrix is explicitly `BASELINE`, never `CURRENT` or a strict refinement result.
4. Fallback output is separately identified in the decision audit (`request_mode`, `baseline_fallback`) and runtime summary. Unknown failures, identity failures, unconfirmed cleanup, and invalid targets remain blocked.
5. This policy tolerates no weakening of strict currency for refinement. A fallback is a bounded safety/degradation path, not evidence that the raw Costmap was source-consistent.

The practical task run remained incomplete: one Start reached the request gate but used an abbreviated embedded Explorer revision; two corrected-deployment attempts did not reach readiness and did not send Start. No full-exploration or thesis-statistics claim follows from this addendum.
