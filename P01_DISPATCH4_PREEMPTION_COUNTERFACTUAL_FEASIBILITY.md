# P01 Dispatch 4 preemption counterfactual feasibility

Status: `NOT_VERIFIABLE_FROM_RETAINED_EVIDENCE`.

The retained P01 record identifies Dispatch 4 by UUID
`a8fc37f520ed390331792b6dce38dfcc` and records a 303.433407 s
`NavigateToPose` interval with terminal status 6 and error code 0. The
available observer data contain feedback, clock, odometry and velocity streams,
but no complete preemption decision trace containing a candidate that would
have superseded this goal, its gain, distance, or the map/costmap state at the
decision instant.

The image configuration sets `goal_preemption_enabled=true` and
`goal_preemption_min_interval_s=2.0`; P01 sets the former to false. This is a
real configuration difference, but the counterfactual question cannot be
answered from retained evidence. No candidate snapshot, frontier gain
comparison, or UUID-bound map/costmap fence proves that a qualifying
replacement existed. It would be invalid to infer one from duration alone.

Evidence paths include the P01 `navigate_feedback.jsonl`,
`observer_clock_anchors.jsonl`, `odom_pose.jsonl`,
`decision_navigation_closure_summary.json`, and `episode_request.json` under
`bookstore_pilot_v2_r1_20261206/P01_ORIGINAL_DOMAIN_FIX/episode/`.

Conclusion: preemption is a plausible diagnostic hypothesis, not a
demonstrated cause. Enabling it in a future run requires an explicit fairness
decision and safety-state-machine regression for cancellation, replacement,
UUID isolation, budget accounting, and bounded cleanup.
