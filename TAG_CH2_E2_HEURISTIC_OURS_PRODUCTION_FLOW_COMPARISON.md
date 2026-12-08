# TAG_CH2 E2 Heuristic / Ours production-flow comparison

审计对象是当前 Algorithm repo `9b2cfc3e65400c4d06b47c556c5d7409cad45c47` 的 Runner、ROS adapter 与测试入口；未修改 `src/tag_ch2_core/`、`src/tag_ch2_ros_adapter/src/` 或 Explorer 生产源码。

| Flow stage | Heuristic DP | Two-stage Ours | Evidence / conclusion |
|---|---|---|---|
| E2 identity transfer | `HEURISTIC_DP_ONLINE` | `TWO_STAGE_OURS_ONLINE` | E2 passes `--algorithm-id` to E1; unknown or mismatched skip identity fails closed. |
| Explorer selection | `heuristic_dp` | `two_stage_ours` | Independent YAML contract and Fake ROS readback, 3 modes PASS. |
| Query budget | `0` | `3` | E2 configuration and E1 expected-parameter contract both enforce the values. |
| Candidate / horizon / DP | `12 / 8 / 32` | `12 / 8 / 32` | Contract checks and existing DP/path-refinement regression. |
| Phase-1 alpha | `0.4` | `0.4` | E2 contract, ROS expected parameters, isolated readback. |
| Snapshot / freeze | Shared | Shared | `build_frozen_bundle` and decision-cycle path are shared; no Ours-only bypass found. |
| Planner action | Shared | Shared | Planner-query contract, action evidence and real-oracle tests cover request identity, terminal observation and late result handling. |
| Currency / admission | Shared | Shared | Current currency and admission gates are common production flow; selected regression 8/8 PASS. |
| Fallback / cleanup | Shared | Shared | Common decision-cycle failure/cleanup path; no historical full-exploration claim is inferred from a preflight. |

## Audit conclusion

The current Ours/Heuristic difference is parameterized policy selection and query budget, not a separate unverified production branch. Historical Ours evidence remains diagnostic: it demonstrates participation and failure modes, not a successful current full Bookstore episode. No deterministic current-source defect was confirmed, so no algorithm-core or safety/math change is authorized by this task.

The remaining qualification is evidence scope: the risk-score influence on candidate ordering is not independently demonstrated by a dedicated current production-flow test; risk admission validity and unified-cost inputs are covered. This is recorded as a readiness review item, not silently promoted to PASS.
