# Native behavior integration report (D1)

Status: `STATIC_REVIEW_COMPLETE`; no runtime execution.

| Native module | Current Explorer | TAG_CH2 integration | classification |
|---|---|---|---|
| map subscription/QoS | `frontier_explorer_core_maps.cpp`, node QoS parser | shared Explorer input | `NATIVE_MECHANISM_PRESERVED` |
| decision-map preprocessing | `decision_map.cpp`, `refresh_decision_map()` | shared candidate input | `NATIVE_MECHANISM_PRESERVED` |
| WFD frontier extraction | `frontier_search.cpp` and core snapshot | shared candidate input | `NATIVE_MECHANISM_PRESERVED` |
| distance/blocked filtering | global/local costmap gates | applied before TAG request | `NATIVE_MECHANISM_PRESERVED` |
| representative endpoint | `frontier_position()` / goal point | exported and validated by TAG | `NATIVE_MECHANISM_PRESERVED` |
| MRTSP cost model | `mrtsp_ordering.cpp` | Original path; TAG baseline/contract uses its own matrix | `NATIVE_MECHANISM_MODIFIED` |
| candidate pruning | native bounded DP pruning | TAG receives post-suppression pool and applies its top-M | `NATIVE_MECHANISM_MODIFIED` |
| bounded DP | native `select_frontier_sequence()` | Original uses native; TAG final DP is separate | `NATIVE_MECHANISM_DUPLICATED` |
| goal dispatch | common `send_frontier_goal()` | TAG decision result reaches common dispatch | `NATIVE_MECHANISM_PRESERVED` |
| Goal preemption | `consider_preempt_active_goal()` | disabled in old P01; direct native selection remains in preemption path | `NATIVE_MECHANISM_BYPASSED` |
| escape | native relaxed-distance retry | TAG input can carry escape snapshot but old P01 disables it | `NATIVE_MECHANISM_DISABLED` |
| blocked-goal handling | costmap/local-costmap cancellation | shared core gate | `NATIVE_MECHANISM_PRESERVED` |
| result/cancel callbacks | UUID-bound core state | shared Navigate lifecycle | `NATIVE_MECHANISM_PRESERVED` |
| post-goal settle | core settle timer/map refresh | common policy in all P01-P03 | `NATIVE_MECHANISM_MODIFIED` |
| frontier exhaustion | `handle_exploration_complete()` | common; return policy differs | `NATIVE_MECHANISM_MODIFIED` |
| return-to-start | native optional dispatch | research runner enabled it for episodes | `NATIVE_MECHANISM_MODIFIED` |

The most important architectural gap is not frontier extraction. It is that
preemption currently calls native `select_frontier()` and
`select_frontier_sequence()` directly; if TAG preemption is enabled without a
policy boundary, it silently switches strategy. This is the reason for the
方案B decision record.

Native escape is a bounded relaxed-distance retry, not an unconditional
“navigate to an unreachable point” override. It should be shared only after
the same goal-validity and cleanup tests cover TAG decisions.

The native cost model combines distance/time lower-bound and information gain;
TAG's unified access cost and risk/sensitivity refinement are research
semantics. They must remain distinct and be compared on the same frozen pool,
not silently replaced.
