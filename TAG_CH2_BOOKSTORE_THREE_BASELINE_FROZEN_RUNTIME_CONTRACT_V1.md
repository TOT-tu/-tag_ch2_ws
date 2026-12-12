# Three-baseline frozen runtime contract V1

## Common contract

Bookstore, default S0, identical robot/sensors/SLAM/Nav2, fixed ROI `TAG_CH2_BOOKSTORE_SIMPLE_INDOOR_ROI_V1.json`, common Collector, navigation executor, termination `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED`, distance/time definitions, safety gates, M=12 and K=8. Future runs must use one declared Algorithm deployment SHA, Explorer SHA and manifest; historical pilots are not silently mixed with formal samples.

## Algorithm contracts

| mode | runtime behavior |
|---|---|
| Original MRTSP | `original_mrtsp`, `mrtsp_solver=dp`, `--skip-tag-ch2`; no TAG_CH2 node, Lightweight, Planner refinement, Phase 1 or Phase 2 |
| Heuristic DP | `heuristic_dp`, Bq=0, Bdp=32, Lightweight ON, Endgame OFF; finite-horizon heuristic DP, no Phase 1/2 Planner queries |
| Ours Two-Stage | `two_stage_ours`, Bq=3, Bdp=32, alpha=.4, Lightweight ON, Endgame OFF; risk/sensitivity and two-stage queries with working matrix |

Lightweight is a shared Heuristic/Ours runtime condition, not an Ours-only advantage. Endgame is OFF for both online modes; normal frontier exhaustion and return must not be labeled an endgame stop.

## Evidence and admission

Before Start, the production chain must capture and validate actual Gazebo entity `mogi_bot` pose for the selected S0/S1, including entity uniqueness, finite quaternion, positive Gazebo timestamp, start tolerance, episode ID, scene SHA and runtime SHA. Failure forbids Explorer Start. Preflight has no Gazebo and is explicitly `NOT_APPLICABLE_NO_GAZEBO` for this evidence item.

Historical identities: 98201/98203 used Algorithm `21a0a76...`; 98302 used `1b2c104...`; all used Explorer `11bf6c2...`. These are historical, not the current report commit identity.
