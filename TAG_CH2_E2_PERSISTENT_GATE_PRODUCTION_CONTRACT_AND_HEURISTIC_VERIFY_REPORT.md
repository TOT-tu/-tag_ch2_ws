# TAG_CH2-E2-PERSISTENT-GATE-PRODUCTION-CONTRACT-AND-HEURISTIC-VERIFY

## 状态

`INCOMPLETE / EXPLORATION_FAILURE`

Persistent 生命周期门禁、构建和部署身份预检均通过；唯一获授权的 Heuristic Bookstore 运行已启动并安全清理，但未完成自然探索和返航。因此本阶段不能标记 COMPLETE，也未启动 Ours。

## 运行身份与范围

- Algorithm 构建源码：`0f4f4fe63e62415525bf78976c936906f12ca1ca`
- Explorer 冻结运行源码：`b22ad1a905b647eac65c2733e8b9d71b92f84c39`
- Docker：`autonomous-exploration-benchmark:jazzy-harmonic`，镜像 SHA-256 `8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- 证据根目录：`/home/robot/TAG_CH2_E2_PERSISTENT_GATE_HEURISTIC_VERIFY_20261207/`
- 运行次数：Bookstore 1；Explorer Start 1；NavigateToPose 1；ComputePathToPose 0；Ours 0；自动重试 0；Corridor 0。

## Phase A：前序失败根因

前序 Heuristic 失败证据中的 `benchmark.log` 明确记录 `qt.qpa.xcb: could not connect to display` 及 Gazebo Qt xcb 插件失败；该运行未正确继承 `DISPLAY=:0`、X11 socket 和 Xauthority。该问题属于运行环境，不是 Heuristic 算法结论。此前 CLI lifecycle 统计为 planner ACTIVE 4/TIMEOUT 21/NONZERO 3、controller ACTIVE 6/TIMEOUT 19/NONZERO 3、bt_navigator ACTIVE 5/TIMEOUT 21/NONZERO 2，且 `first_all_active_monotonic_ns=null`，故只能标记 `CLI_TIMEOUT_SUSPECTED`，不能据此证明节点不活跃。

## Phase B/C：生产契约修改

生产 E1/E2 默认生命周期门禁改为 `persistent`。显式 `--lifecycle-gate-mode cli` 在 Gazebo/Explorer 启动前拒绝，并输出 `CLI_LIFECYCLE_GATE_FORBIDDEN_IN_PRODUCTION`；Persistent 失败不回退 CLI。修改文件：

- `scripts/e1/run_e1_online.sh`
- `scripts/e2/run_e2_experiment.sh`
- `AGENTS.md`
- `.agents/skills/tag-ch2-delivery/SKILL.md`
- `TAG_CH2_ROS_RUNTIME_GUIDE.md`
- `scripts/e2/test_persistent_gate_production_contract.py`

现有 TAG_CH2 Preemption 仍走统一决策路径：可信取消后重新进入 TAG_CH2 决策，未重新调用 Native MRTSP；目标派发保留 `tag_ch2_refinement` 身份和索引上下文。Explorer 生产源码未修改。

## 离线测试矩阵

| 检查 | 实际命令 | 结果 |
|---|---|---|
| Persistent lifecycle unit | `(cd scripts/e1 && python3 test_persistent_lifecycle_gate.py)` | PASS，6/6 |
| Gate result validation | `python3 scripts/e1/test_lifecycle_gate_result.py` | PASS，6/6 |
| Runner integration | `python3 scripts/e1/test_runner_persistent_gate_integration.py` | PASS，4/4 |
| E2 forwarding | `python3 scripts/e2/test_preflight_forwarding.py` | PASS，5/5 |
| Production contract | `python3 scripts/e2/test_persistent_gate_production_contract.py` | PASS；默认 persistent、E1/E2 CLI 均前置拒绝、Action=0 |
| Shell syntax | `bash -n scripts/e1/run_e1_online.sh scripts/e2/run_e2_experiment.sh` | PASS |

完整输出：`/home/robot/TAG_CH2_E2_PERSISTENT_GATE_HEURISTIC_VERIFY_20261207/offline_contract_tests.log`（SHA-256 `8a0e700811fd127d94148d3b8b955172937a891f1272e0854ef92509e740c58e`）。

## 构建、Manifest 与无仿真 Preflight

在独立 Jazzy Debug 工作区构建 Explorer、Path Refinement 和 ROS adapter；Explorer CTest 为 10/10，Path Refinement 为 16/16，ROS adapter 受影响的 5 项为 5/5。一个额外的 `test_tag_ch2_controlled_environment` 因仓库外历史 `tag_ch2_c1_producer.json` fixture 缺失而失败，未归因于本次修改，且不作为本阶段通过证据。

Manifest：`preflight/deployment_manifest.json`。其中 Algorithm SHA 为完整 `0f4f4fe63e62415525bf78976c936906f12ca1ca`，Explorer SHA 为 `b22ad1a905b647eac65c2733e8b9d71b92f84c39`；`runtime_guards.py validate-manifest` 返回 `MANIFEST_VALID`。E1 直接 preflight、E2 chain preflight、X11/GLX 预检均通过。构建产物中的嵌入 SHA 与 Manifest 一致；未修改或重建 Explorer 源码。

## Heuristic Bookstore 结果

Persistent readiness 三个 Nav2 服务在同一最终复查轮均为 ACTIVE，随后 Explorer 正常 Start。Heuristic 节点报告 `query_budget=0`，首个决策为零查询路径的 `FALLBACK_SELECTED`，实际提交 0 次 ComputePathToPose；该状态与 Bq=0 的合法零查询分支一致，不单独视作异常。

实际事件：

1. 首个 TAG_CH2 决策被 Explorer 接受，`decision=1`、`batch=2`、`opportunity=1`、`sequence_index=0`、`source_index=0`。
2. NavigateToPose UUID `89b65327da0ab80df4822c44e9e9990f` 被接受，终态为 ROS status 5（CANCELED）。
3. 后续决策因 `HARD_INVALIDATION:FINAL_OUTPUT_CURRENCY_CHECK:NONRECOVERABLE_CURRENCY_INVALIDATION` 被取消；有界恢复耗尽，记录 `EXPLORATION_RECOVERY_EXHAUSTED`。
4. 运行达到时间上限后，应用 Stop、Oracle cleanup、Explorer、Benchmark、metrics、TAG_CH2 进程均确认终止；`runner_exit_code=0`，但 `episode_complete=false`、`metric_finalization_status=NOT_ADMITTED`，未自然耗尽前沿，未返航成功。

关键证据：`heuristic_run/decision_navigation_closure_summary.json`、`frontier_explorer.log`、`tag_ch2_online.log`、`persistent_lifecycle_gate_summary.json`、`persistent_lifecycle_gate_validation.json`、`process_cleanup_summary.txt`、`runner_invocation_status.json`、`metric_finalization_status.json`、`oracle_cleanup_status.json`。

## 结论与剩余问题

Persistent 生产门禁和部署身份链已得到真实运行验证；Heuristic 运行失败发生在首个导航目标取消后的 currency 硬失效/恢复路径，不能把它描述为 Persistent readiness 失败，也不能据此宣称 Heuristic 完成探索。该问题需后续单独审查，当前不自动重试、不启动 Ours、不进入论文正式 episode。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（本项目脚本、文档和测试已纳入 Git；Docker、ROS、运行证据和构建产物为外部/仓库外依赖并已记录身份）。

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`：强制 Heuristic 完整探索条件未满足。
