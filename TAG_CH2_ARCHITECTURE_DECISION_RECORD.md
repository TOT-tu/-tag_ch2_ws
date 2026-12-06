# TAG_CH2 architecture decision record

Status: `DECISION_RECORDED_IMPLEMENTATION_NOT_STARTED`.

## Decision

Adopt a **unified Explorer selection-policy interface** (方案B) as the target
architecture, while keeping the Planner query transport asynchronous and
outside the Explorer callback thread. The policy interface owns only
candidate-pool-to-selection decisions; the Explorer owns map ingestion,
frontier extraction, common safety gates, goal construction, NavigateToPose
transport, cancellation and completion. The TAG_CH2 policy receives an
immutable candidate snapshot and returns a decision request/result; it does
not directly publish or dispatch a Nav2 goal.

The current independent online decision node is retained only as a migration
adapter until the policy interface has equivalent identity, Admission and
stale-result tests. It is not declared the final architecture.

## Alternatives

| Dimension | A: independent online node | B: in-Explorer policy interface |
|---|---|---|
| complexity | duplicate request/result and goal context | one common dispatch lifecycle |
| communication | candidate, request, result and cancellation ROS hops | one immutable in-process snapshot; async query boundary |
| identity | cross-node batch/context conversion | one Explorer-owned opportunity identity |
| safety | current guards remain split across nodes | one cancellation/UUID/cleanup state machine |
| unit testing | requires ROS bridge fixtures | policy and lifecycle can be tested separately |
| research reproducibility | hidden transport timing affects decisions | explicit strategy inputs/outputs |
| migration risk | lowest short-term risk | must preserve old adapter until tests pass |

方案B is preferred because the current code already has a common dispatch
path but the TAG request/result and preemption paths maintain overlapping
state. Directly merging Planner work into the callback thread is prohibited.

## Required invariants

1. A policy never mutates the candidate snapshot or Nav2 goal state.
2. Every selection carries batch, snapshot, opportunity and attempt identity.
3. A late query result can only update its matching attempt and never dispatch
   a stale goal.
4. Preemption, escape and blocked-goal handling enter the same policy API;
   they cannot call `select_frontier()` as a hidden Original-only bypass.
5. Admission, query budgets, currency checks and fallback remain research
   semantics, not transport shortcuts.
6. Stop and cleanup have priority over any late policy callback.

## Implementation gate

No production refactor is authorized by this record alone. Before D3/D4 code
changes, add policy-interface fixtures and negative lifecycle tests for cancel,
late result, preemption replacement, escape, fallback and return-to-start.
This preserves the paper model and prevents a large untestable rewrite.
