# P02/P03 causal assessment

## P02

`REPEATED_LOCAL_NAV_FAILURE_SUPPORTED`: dispatch 6–9 are distinct goals with four ABORTED terminal states, near-identical odometry terminal positions and repeated controller progress failures/recovery actions. The evidence does not contain the selected target pose or a historical map transform, so `TARGET_SELECTION_GEOMETRY_CAUSALITY=NOT_VERIFIED`. Dispatch 10 is a safety-stop CANCELED goal and is not counted as a fifth Nav2 ABORT.

## P03

`NAVIGATION_EXECUTION_DOMINANT`: the two largest intervals are active NavigateToPose executions of 308.15 s and 308.30 s, both ABORTED. Post-terminal scheduling gaps are at most about 1.95 s in the observed sequence. The decision trace has counts and statuses but no common absolute timestamps for preparation, planner, sensitivity or DP; `DECISION_COMPUTATION_CAUSALITY=NOT_VERIFIED`.

## P01 versus P03

P03 takes 720.20 sim s from exploration start to frontier exhaustion versus P01's 238.17 s, a 482.03 s difference. The available evidence supports the two long failed navigation executions and their recovery cycles as the dominant observable difference. It does not support claiming that the online decision algorithm itself caused the entire difference.

## Evidence limitations

No production code or historical raw evidence was changed. Goal map coordinates, screenshot files and complete `odom→map` TF are absent from the captured source set. The analysis therefore preserves `NOT_VERIFIED` rather than manufacturing coordinates or latency attribution.
