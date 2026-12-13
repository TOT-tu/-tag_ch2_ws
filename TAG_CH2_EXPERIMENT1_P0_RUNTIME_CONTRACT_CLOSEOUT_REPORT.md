# TAG_CH2-EXPERIMENT1-FIRST-REAL-CAPTURE-P0-RUNTIME-CONTRACT-CLOSEOUT

## 状态

`COMPLETE`（P0 离线合同收尾完成；本轮按合同未启动真实 Bookstore）。最终建议：`READY_FOR_FIRST_BOOKSTORE_CAPTURE_AUTHORIZATION_REVIEW`。这不是现场门禁通过，也不是真实采集成功。

基准身份：Algorithm `44119d09a781e0ee2e6663225909caf3eb1cdc02`，Explorer `11bf6c2a542d05c924d1902e1e72588f9932ece2`。两仓在任务开始时均 clean；Algorithm `origin/main` 与本地基准一致，Explorer 远端工作区无修改。

## P0 验收矩阵

| requirement_id | production_entrypoint | actual test/observation | status | evidence |
|---|---|---|---|---|
| P0-1 | `execute_real_capture` → old C1 `validate_args` | 正式目录保持不存在；独立 reservation；重复身份拒绝；plan 不建目录；受控委托测试 | PASS | `scripts/experiment1/test_p0_runtime_contract.py` |
| P0-2 | `runtime_identity_preflight` / `validate_deployment_identity` | 实际计算文件 SHA；缺 probe、缺 image、错误 SHA、旧结构均 fail-closed；旧 C1 字段由验证结果适配 | PASS | `experiment1_deployment_identity.py`、P0 tests |
| P0-3 | V3 contract / `finalize_capture` | 不再要求 `FRONTIER_EXHAUSTED` 或 `RETURN_SUCCEEDED`；工程成功与 Problem 成功分开 | PASS | V3、`finalize_capture` test |
| P0-4 | Jazzy clean source overlay | `TagCh2FrontierBatch` symbols present；Exporter/关键 node `ldd -r` 无 undefined/not found；3 个历史恢复测试仍失败，归类为非链接状态机回归 | PASS（链接项） | linkage report |
| P0-5 | new Runner → reservation → old C1 gate → controlled stub | 生产 `execute_real_capture` 被实际调用；stub 返回 23；正式目录未创建；计数为 0 | PASS | full offline evidence |
| P0-6 | `execution_counts_from_evidence` / `finalize_capture` | 无 root=0；缺 summary/cleanup=`NOT_VERIFIED`；Stop、Action terminality、Cleanup、strict load、selection 分开判定 | PASS | counter audit |

## 最终分类

```text
P0_DIRECTORY_AND_RESERVATION_CONTRACT = PASS
P0_DEPLOYMENT_IDENTITY_VERIFICATION = PASS (validator contract; live image/RMW remains NOT_VERIFIED)
P0_EXPERIMENT1_SHORT_CAPTURE_CONTRACT = PASS
P0_EXPERIMENT1_RUNTIME_LINKAGE = PASS (direct linkage; unrelated historical tests FAIL)
P0_FULL_OFFLINE_DELEGATION = PASS
P0_RUNTIME_COUNTER_AND_ADMISSION_SEMANTICS = PASS
LEGACY_C4_REGRESSION = PASS (scoped Experiment1/old-C1 regression; ROS-only wider tests NOT_RUN)
FIRST_BOOKSTORE_CAPTURE_READINESS = NOT_VERIFIED (requires next authorized G0-G8)
```

## 真实计数与停止边界

本轮 `Gazebo Starts=0`、`Explorer Starts=0`、`NavigateToPose=0`、`ComputePathToPose=0`、`New Episodes=0`、`New C1 Problems=0`。没有真实 ROS 图、Gazebo、Explorer 或 Action。

未修改 Ours、Currency、Lightweight、Fallback、Explorer 候选/导航、SLAM/Nav2 或 C1 原始格式。遗留的 3 个 Currency ROS 恢复测试失败没有被改写或归因给身份合同；详见链接诊断。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

本轮项目自有 Runner、身份验证器、C1 兼容分支、测试和合同均纳入本次 Algorithm 提交；Docker/Jazzy、ROS、Explorer 源仓库和外部历史原件作为外部依赖记录身份，不复制构建产物或大型日志。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`

证据类型明确区分 `STATIC_REVIEW`、`SYNTHETIC_TEST`、`REAL_ROS_VERIFIED`（本轮无）和 `NOT_VERIFIED`。本报告及同组报告不把受控 stub 或 Debug build 冒充真实现场证据。

## 交付审查信息

正式入口与测试文件：`scripts/experiment1/experiment1_real_runner.py`、`scripts/experiment1/experiment1_deployment_identity.py`、`scripts/c3/run_c4_1_c1_real_capture.py`、Experiment1 tests、V3 contract。

Skill：`SKILL_SOURCE_PATH=/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`；SHA-256 `1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`；policy markers found；本轮重新读取并按其显式暂存/普通 push 规则执行。

后续只允许在独立授权下执行现场 G0-G8；本任务完成后停止。
