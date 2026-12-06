# Preemption and Escape Integration Report

## Implemented

- Normal Native MRTSP selection and Escape selection pass a frozen snapshot to
  the same `IFrontierSelectionPolicy` boundary.
- Preemption reselection now uses the policy boundary instead of directly
  invoking `select_frontier_sequence()`.
- Escape preserves the zero-distance search snapshot; this fixed the regression
  where the policy received the preceding empty normal snapshot.
- TAG_CH2 selection uses an asynchronous bridge and keeps the existing result
  endpoint and lifecycle gates.

## Evidence

The corrected Jazzy Debug build registered ten Explorer tests. All ten passed,
including `test_preemption_flow`, `test_candidate_export`, and the new
`test_frontier_selection_policy`. No ROS/Gazebo/Action runtime was started.

## Runtime boundary after offline Gate 5/6

Cancel acceptance/rejection, Stop during an outstanding asynchronous selection,
and stale-result isolation are covered by the policy and preemption fixtures.
Real native executable behavior and Bookstore deployment remain outside this
offline task and are explicitly `NOT_VERIFIED`.
