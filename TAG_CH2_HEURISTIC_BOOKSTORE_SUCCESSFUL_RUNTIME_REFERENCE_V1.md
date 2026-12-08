# Heuristic DP online — Bookstore successful runtime reference V1

状态：`REFERENCE_COMPLETE_WITH_PRESTART_GATE_LIMITATION`

## 运行身份

- Task：`TAG_CH2-E2-HEURISTIC-BOOKSTORE-POST-PREEMPTION-VERIFY`
- Run/Episode：`TAG_CH2-E2-HEURISTIC-BOOKSTORE-POST-PREEMPTION-20261208-01`
- Algorithm SHA：`cfcacf97da2392aef3753bb04bd26355413e0d25`
- Explorer SHA：`afb52e1cac7e3374589ba6c2ae09d2201c6feade`
- Image：`autonomous-exploration-benchmark:jazzy-harmonic` / `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- ROS Domain：`222`（仅历史记录，未来必须重新确认无冲突）
- 原始证据：`/home/robot/TAG_CH2_E2_HEURISTIC_BOOKSTORE_POST_PREEMPTION_VERIFY_PARENT/formal-20261208-01/episode`

证据等级：真实运行结果为 `REAL_RUNTIME_VERIFIED`（以历史报告及其原始证据索引为依据）；本次独立审查未重新读取全部外部原件。

## 成功结果

`FRONTIER_EXHAUSTED`、`RETURN_SUCCEEDED`（Return UUID `2393d4cbeccbf63e2a7e1274bfb8080d`）、Application Stop Confirmed、Oracle Cleanup Confirmed、Observer Flush Confirmed、Process Cleanup Confirmed。运行包含 13 Decision、9 NavigateToPose、8 Frontier `CANCELED` 和 1 Return `SUCCEEDED`；Heuristic 额外 Planner Queries 为 0。

## 配置与限制

- `tag_ch2_decision_mode=tag_ch2_refinement`、`tag_ch2_selection_strategy=heuristic_dp`、`tag_ch2_candidate_export_enabled=true`、fallback=true。
- `query_budget=0`、`max_candidates=12`、`planning_horizon=8`、`dp_budget=32`、`phase1_alpha=0.4`；refresh failures `6`、wall `8.0 s`。
- 当前配置 SHA-256：`scripts/e2/e2_pilot_configuration.json=4be1336f344e7429800923d44204ef2cd77532a30de2c2ce045a7b9d951f5a7f`；`scripts/e2/config/tag_ch2_online_explorer_heuristic.yaml=5bebb6c938c11a2dd37abae68d77b39d7fb9cd03d7895d07171a2c3388b5b677`。历史运行文件 SHA 未保存，不能回填。

必须保留原有缺口：`PRESTART_PARAMETER_READBACK_TIMING_NOT_VERIFIED`。完整参数回读虽与冻结值相符，但写入发生在唯一 Start 之后；这次工程 Pilot 不得升级为全部准入 PASS、正式论文 Episode 或性能结论。目标 Pose 和部分精确墙钟字段也未持久化。
