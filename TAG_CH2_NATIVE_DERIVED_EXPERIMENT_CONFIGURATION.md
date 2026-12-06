# Native-derived experiment configuration proposal

Status: `PROPOSAL_NOT_FROZEN`.

For a future fair comparison, derive one common configuration from the native
MRTSP file: `dp_solver_candidate_limit=12`, `dp_planning_horizon=8`,
`frontier_map_optimization_enabled=true`, `occ_threshold=65`, minimum goal
distance `0.8`, visit tolerance `0.40`, and native distance/gain weights and
speed lower bounds. Keep Original, Heuristic and Ours on the same candidate
pool and common execution safety policy. Only the strategy and explicitly
authorized query budget differ.

Keep `autostart=false` and the control service for the existing automated
runner; this is an execution-contract difference, not an algorithm change.
Keep return-to-start only if all modes use it and report exploration and
return intervals separately. Do not merge existing K=4 evidence with a new
K=8 group. If K=8 violates the bounded online budget, run a separately
authorized K-ablation and record the measured decision time.

Preemption, escape, blocked-goal skipping and near-goal completion require
the unified safety state-machine tests from the architecture decision record
before being enabled in a new episode. This document does not authorize a
Bookstore run.
