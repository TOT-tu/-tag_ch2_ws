# Ours 98203 Planner query timing audit

Status: `OURS_PLANNER_TIMING_AUDIT_COMPLETE` at trace end-to-end scope; internal Planner and full decision timing remain `NOT_MEASURED`.

Source: `/home/robot/TAG_CH2_THREE_BASELINE_S0_REAL_PILOT_OURS_98203/episode/decision_*_traces.json`, historical Algorithm runtime SHA `21a0a76bb133ceb035724f7eab6fbd273d2774be`, Explorer SHA `11bf6c2a542d05c924d1902e1e72588f9932ece2`.

The 27 records contain submit, completion and use offsets. Computing `completed_at_offset_ns - submitted_at_offset_ns` gives:

| measure | result |
|---|---:|
| queries | 27 |
| PHASE1 / PHASE2 | 17 / 10 |
| SUCCESS / FAILURE / STALE | 11 / 3 / 13 |
| mean | 4.400068 ms |
| median | 3.955816 ms |
| P95 | 8.251736 ms |
| maximum | 8.585210 ms |
| sum | 118.801848 ms |

These are trace-level request-to-result intervals. They are not Planner server CPU time, because the trace has no server-side start/end or CPU counters. It also lacks independent risk-feature, sensitivity, DP and full decision start/end timestamps. Those fields are `NOT_MEASURED`, not estimated from query count.

No query has `completed_at_offset_ns > used_at_offset_ns`; this supports no observed query interval extending beyond decision use in these traces, but does not prove absence of system-level concurrency with navigation. Query intervals must not be added to the 77.30 s exploration time. The 3.59 s Heuristic-minus-Ours exploration-time difference and approximately 7.3764 m distance difference are separate descriptive pilot quantities.

The CSV preserves every row and scope. Future formal runs need observation-only monotonic timestamps for Planner submit/response/result, risk, sensitivity, DP and decision completion, plus a measured instrumentation-overhead check.
