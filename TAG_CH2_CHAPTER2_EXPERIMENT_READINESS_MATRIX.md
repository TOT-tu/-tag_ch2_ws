# Chapter 2 experiment readiness update

## Current status

| area | status |
| --- | --- |
| geometry evaluator | `GEOMETRY_EVALUATOR_FIXED` |
| coverage qualification | `COVERAGE_EVALUATION_NOT_QUALIFIED` |
| three-baseline offline entry | `THREE_BASELINE_OFFLINE_PREFLIGHT_PASS` |
| formal episode authorization | `FORMAL_EPISODE_AUTHORIZED=false` |

## Q1–Q12 answers

1. Yes. Boundary extraction now uses erosion difference and excludes interior
   raster cells.
2. Yes. Unknown is an explicit mutually exclusive state and is not Known Free.
3. Yes. Raw decompressed OccupancyGrid SHA and compressed artifact SHA are
   separate fields.
4. Corrected P95 values are wall `0.3227327947 m`, building boundary
   `0.2575446240 m`, and complex proxy `0.6932100365 m`.
5. The 0.637 m result is a nearest-occupied diagnostic affected by reference
   proxy/registration limitations; it is not sufficient to attribute the
   result to SLAM alone.
6. No credible severe SLAM deformation is established.
7. No. Coverage remains `NOT_VERIFIED` and the qualification conclusion is
   `COVERAGE_EVALUATION_NOT_QUALIFIED`.
8. Yes, Original is integrated into the unified offline formal entry.
9. Yes. It retains MRTSP DP and passes `--skip-tag-ch2`; no online node is
   required.
10. Yes, all three passed the same S0 no-Gazebo preflight.
11. The formal design uses the common Collector interface. Live Collector
   execution in this task is `NOT_VERIFIED`; historical runs provide the real
   common-chain evidence.
12. No. The minimum blockers are a qualified fixed reference/registration
   method and a future separately authorized real run.

## Stop rule

This task stops at the corrected V2 diagnostic. No V3/V4 geometry system,
SLAM/Nav2 change, real Bookstore episode, or formal comparison was started.
