# TAG_CH2-CH2-THREE-BASELINE-S0-REAL-PILOT

Status: `INCOMPLETE`（三次工程 Pilot 已完成；Heuristic 未完成探索，因此不满足“三算法均完成真实探索”的强验收条件）

本报告只记录工程 Pilot，不构成正式统计样本，也不比较三算法优越性。三种算法各执行一次真实 Bookstore S0 运行，Explorer Start 各确认一次；未重试、未启动 Corridor、未启动下一轮正式实验。

## 身份与部署

- Algorithm source: `21a0a76bb133ceb035724f7eab6fbd273d2774be`
- Explorer source: `11bf6c2a542d05c924d1902e1e72588f9932ece2`
- Build: Jazzy Debug；部署清单：`/home/robot/TAG_CH2_THREE_BASELINE_S0_DEBUG_DEPLOYMENT_1797067966/deployment_manifest.json`
- Deployment manifest SHA256: `1b4310385d526ca6b16d04ae38fa1c1feef230c9a49c231df9bcf2a425de268b`
- RMW/configuration: 使用冻结 Bookstore 配置；`ACTUAL_RMW` 未由本轮运行直接查询，按规范记录为 `NOT_VERIFIED`。
- Skill/policy: `tag-ch2-delivery`，SKILL SHA256 `1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`。

## G0—G8 与运行结果

| Algorithm | Run ID / evidence | Start | Episode result | Cleanup | Ours participation |
|---|---|---:|---|---|---|
| Original MRTSP | `98201` / `/home/robot/TAG_CH2_THREE_BASELINE_S0_REAL_PILOT_ORIGINAL_98201` | 1 confirmed | `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED`，metric admission PASS | PASS | `NOT_APPLICABLE` |
| Heuristic DP | `98202` / `/home/robot/TAG_CH2_THREE_BASELINE_S0_REAL_PILOT_HEURISTIC_98202` | 1 confirmed | `EXPLORATION_RECOVERY_EXHAUSTED`，metric admission NOT_ADMITTED | PASS | `NOT_APPLICABLE` |
| Ours Two-Stage | `98203` / `/home/robot/TAG_CH2_THREE_BASELINE_S0_REAL_PILOT_OURS_98203` | 1 confirmed | `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED`，metric admission PASS | PASS | `CONFIRMED` |

所有运行均通过实际 Debug 身份、Persistent Nav2 lifecycle、完整 map/TF collector readiness、参数回读和 Start 前门禁；三次均未超出一次 Start 限额。最终 Stop 为 accepted，Explorer 进入 idle，进程和容器清理证据均可读并由 `evidence_export_status.json` 标记 PASS。

Heuristic 的首个直接异常为连续决策中的 `HARD_INVALIDATION:*INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE`；随后 `input_refresh_failure_count=6`，终止原因为 `EXPLORATION_RECOVERY_EXHAUSTED:INPUT_REFRESH_COUNT_LIMIT`。这是算法运行中的有界恢复耗尽，不是基础设施清理失败；因此按合同继续执行 Ours，但不把 Heuristic 标记为完成探索。

## 实际指标与方法证据

- Original：探索距离 `47.8528889221 m`，返回距离 `14.2419591631 m`，总距离 `62.0948480852 m`，总时间 `106.48 s`，Navigate dispatch `11`。
- Heuristic：探索和返回距离/时间 `NOT_MEASURED`，因为边界事件不完整；形式化决策请求 `8`，无 Planner 提交，恢复耗尽。
- Ours：探索距离 `36.3763653915 m`，返回距离 `7.6991753971 m`，总距离 `44.0755407886 m`，总时间 `91.54 s`，形式化决策请求 `20`，Planner 提交 `27`，矩阵更新 `20`，Final Working Matrix 决策 `9`，Navigate dispatch `10`。
- Ours 日志实际出现 `ONLINE_SELECTED` 与 `LIGHTWEIGHT_NONCERTIFIED_ESTIMATE`；`baseline_fallback_decision_count=0`。这证明本次工程运行实际参与了 Ours 决策链，但不证明方法质量或统计优越性。
- 三次均发生 Navigate 取消/终态记录；Ours 返回目标终态为 `4`（SUCCEEDED）。
- 同一 ROI 覆盖率：本轮真实 Collector 未产生完整 `full_map_artifacts` 评价输入，覆盖率记为 `NOT_MEASURED`，不得由固定 ROI 或旧历史值补写。

## 前置尝试与证据完整性

最终三组无 Gazebo preflight：`98107` Original、`98108` Heuristic、`98109` Ours 均 PASS。此前旧部署/转发缺陷导致的无 Start 尝试已废弃且未复用运行身份：`98101` 为工程标志未转发，`98104—98106` 为旧 Explorer revision identity；这些不计入真实 Start。

真实启动计数：`3/3`；Explorer Start 确认：`3/3`；自动重试：`0`。

原始证据保留在仓库外上述三个目录。每个目录包含 `critical_evidence_index.json`、`evidence_manifest.json`、Persistent gate、prestart readback、frontier log、metrics 和 cleanup 证据；大型原始日志不纳入 Git。

## 测试与交付判定

- Python 选择性最终回归：`94/94 PASS`；`bash -n`：PASS；`git diff --check`：PASS。
- 已有同一 Debug 身份构建证据：Algorithm CTest `17/17 PASS`；adapter 当前测试 `23/23 PASS`。其中 3 个既有 deterministic Currency recovery 测试仍 FAIL（首个事件为 `REQUEST_IDENTITY_OR_SINGLE_INFLIGHT_GATE`），另有 2 个历史 fixture 缺失而未运行；本任务未修改 Currency，也未将它们伪造为 PASS。
- `RUNTIME_DEPENDENCY_GIT_COVERAGE`: PASS（源码、部署清单和 Explorer revision 已绑定）。
- `ACCEPTANCE_EVIDENCE_INTEGRITY`: PARTIAL（Original/Ours 完整；Heuristic 有可信 Start/Stop/Cleanup 但 episode 未完成，覆盖率与距离未测量）。

结论：三次工程 Pilot、源码和证据交付完成，但任务整体不能标记 `COMPLETE`，因为 Heuristic 未达到 `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED`。本轮不批准正式论文样本冻结，不自动启动后续运行。
