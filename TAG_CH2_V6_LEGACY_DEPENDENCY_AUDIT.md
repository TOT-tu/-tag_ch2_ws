# TAG_CH2 V6 legacy dependency audit

## Scope and identity

This is the pre-deletion audit for `TAG_CH2-V6-LEGACY-REMOVAL-AND-ROLLING-EXPLORATION-REBUILD`.
The Algorithm archive ref `archive/tag-ch2-legacy-before-v6` points to
`c461698ca0126b4f6ec07de00902473b2d741361`; the V6 work branch is
`feature/ch2-v6-clean-rolling-exploration`. The Explorer archive ref points to
`79c63e292b2ed5022b680c7233f7b2c705d1d4d4` and is retained before any Explorer
change. No historical report or raw evidence directory is a deletion target.

## Classification

| Area | Current dependency | V6 action | Reason/evidence |
| --- | --- | --- | --- |
| Exact-K DP | `tag_ch2_competition.*` | RETAIN | Public exact-K solver is the specified DP capability. |
| Distance/orientation | `tag_ch2_da_etpp.*` | RETAIN | The four V6 modes use the existing formula and configurable `.1/.2` parameters. |
| Candidate contract | `tag_ch2_candidate_contract.*` | RETAIN | Source, batch, endpoint and M-candidate identity remain safety-critical. |
| Planner action lifecycle | `tag_ch2_planner_action_executor.*`, `tag_ch2_action_evidence.*`, query lifecycle/contract | RETAIN/ADAPT | Action terminal state, cleanup and endpoint/frame identity remain public safety capabilities. |
| Map snapshot ingestion | `tag_ch2_map_snapshot.*`, `tag_ch2_map_adapter.*` | RETAIN/ADAPT | V6 uses typed content/geometry/frame/epoch classification, not global Currency. |
| `tag_ch2_decision_cycle.*` | Legacy/Paper/V5 dispatcher and Currency-driven cycle | REPLACE, then DELETE production dependency | V5 `run_full_plancost_rolling_decision()` delegates to `run_decision_cycle_impl()`, which is explicitly forbidden for V6 production. |
| `tag_ch2_online_admission.*` | FullCurrency/RiskAdmission/CostAdmission | REPLACE in V6 production | These types are not the V6 rolling validity contract. Historical tests remain only until migrated or retired. |
| `tag_ch2_joint_snapshot.*` and risk snapshot path | Old risk/strict-freeze assembly | REPLACE in V6 production | V6 input is candidates + pose + map identity; no risk/sensitivity gate is allowed. |
| `tag_ch2_query_selection.*` | Legacy two-stage and Paper Layered query ordering | DELETE from V6 production | Full M² enumeration has no risk/sensitivity ordering. Preserve archived history and independent MRTSP baseline. |
| `tag_ch2_risk_features.*`, occupancy/risk export tools | Research-only risk pipeline | DELETE/RETAIN analysis-only as dependency review finds | Must not be linked by V6 production; historical analysis outputs remain recoverable. |
| `tag_ch2_b3_action_scheduler.*` | Old B3 admission scheduler | REPLACE | V6 still uses action lifecycle and cleanup, but not old B3 Currency qualification. |
| Explorer recovery counters | non-refresh/input-refresh threshold path | REPLACE | Typed result status must distinguish rebuild, partial matrix, planner failure, cleanup and identity failure. |
| Existing five untracked audit Markdown files | User-owned historical audit material | RETAIN untouched | AGENTS.md explicitly requires preservation. |

## First implementation checkpoint

`tag_ch2_full_plancost.*` is now an independent core module. It enumerates
`M` robot-to-frontier relations plus `M(M-1)` frontier-to-frontier relations,
validates planner result identity and cleanup, builds a path-length matrix,
runs the existing exact-K DP, and applies the existing DA/orientation selector.
It has no include or call dependency on `tag_ch2_decision_cycle.hpp`,
`tag_ch2_online_admission.hpp`, risk features, or query selection.

The ROS adapter has not yet been rewired at this checkpoint. Therefore this
audit intentionally does **not** claim `FULL_PLANCOST_INDEPENDENT` for the
running node until the adapter and Explorer result path are migrated and the
old production targets are removed or isolated.

## Deletion gate

No legacy source is deleted until all direct CMake and source references are
classified, the new production path is connected, old tests are either migrated
or explicitly marked retired, and a Debug build plus the V6 targeted matrix is
green. The pre-deletion archive refs above are read-only recovery anchors.

`RUNTIME_DEPENDENCY_GIT_COVERAGE: NOT_APPLICABLE` for this static source audit;
the V6 task forbids a real ROS run. Final delivery must replace this with the
actual status for every delivered runtime dependency.

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS` for the source/test checkpoint only:
the new test exercises production core behavior, not a manually injected final
qualification flag. It is not evidence of real ROS validity.

## Post-audit deletion outcome

The V6 branch subsequently retired the three confirmed obsolete test sources and
their CTest registrations: the deterministic ROS Currency-chain test, the
Currency diagnostics JSON checker, and the real-refreeze test. Historical reports
and raw evidence were retained. The production compatibility/plumbing sources
listed above remain, so this deletion does not change the audit conclusion that
full legacy removal is still `PARTIAL`.
