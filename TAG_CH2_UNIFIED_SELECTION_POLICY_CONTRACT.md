# TAG_CH2 Unified Selection Policy Contract

Status: `IN_PROGRESS` — Gate 4 implementation checkpoint

The Explorer now exposes one policy boundary for frontier selection. A request
contains a frozen `FrontierSelectionContext` and a `SelectionIdentity` carrying
session, navigation-opportunity, batch, attempt, snapshot-generation and request
IDs. A policy may order/select candidates only; it never constructs or submits a
`NavigateToPose` goal.

`NativeMrtspPolicy` delegates to the existing `build_mrtsp_frontier_sequence()`
implementation. It does not duplicate the cost matrix, pruning or DP solver.
`TagCh2SelectionPolicy` is an asynchronous bridge for the existing decision
transport. It stores at most one callback per request and consumes each result
once; late or cancelled results are rejected.

The Explorer remains the sole owner of candidate identity validation, live map /
costmap safety checks, goal construction, dispatch and terminal lifecycle.
Callbacks are accepted only when the request identity is current. Escape and
preemption requests use the same interface and preserve their trigger value.

This contract does not claim asynchronous ROS production behavior or native
historical executable behavior; those remain pending Gate 5/6 verification.
