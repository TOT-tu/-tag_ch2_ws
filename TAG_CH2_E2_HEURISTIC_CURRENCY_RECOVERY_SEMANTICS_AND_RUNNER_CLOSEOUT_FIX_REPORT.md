# TAG_CH2-E2 Heuristic Currency Recovery Semantics and Runner Closeout Fix

## 1. 状态

`COMPLETE_PENDING_GPT_REVIEW`（本任务实现、任务范围内专项测试、Debug 构建和 Git 交付已完成；未执行真实 Bookstore/Gazebo/Explorer Start、Nav2 Action 或正式科研 episode）。

## 2. 实现结论

- Algorithm：地图/占据、原始 cost 和安全几何变化统一归类为 `FROZEN_RESULT_INVALID`；在 session、source、epoch、endpoint、参数和几何兼容条件满足时，仅进入 `FRESH_INPUT_REENTRY_ELIGIBLE`。旧 selected result 被清除，不再 dispatch；`max_refreezes=0U` 保持不变。rolling width/height/origin 的几何变化可重新输入；frame/resolution/yaw 不兼容时拒绝。
- Explorer：输入刷新使用独立的连续失败计数和 monotonic wall-time 窗口，默认 `6` 次、`8.0s`；非刷新失败保持独立上限；成功可信 dispatch 清空两个计数和时间窗口；重复/身份不匹配结果不会重复计数；耗尽原因结构化为 `INPUT_REFRESH_COUNT_LIMIT`、`INPUT_REFRESH_WALL_TIME_LIMIT`、`NONREFRESH_FAILURE_LIMIT`，baseline fallback 仍只由显式请求触发。Heuristic/Ours 共用该生产核心。
- E1：精确识别 `EXPLORATION_RECOVERY_EXHAUSTED` 及兼容旧事件 `REDECISION_EXHAUSTED`；监视器写入 `episode_complete=false` 和失败 trigger；生产 cleanup 仍执行 Stop/Cleanup，最终以失败码退出，未使用 global kill。

## 3. 验收矩阵

| 项目 | 状态 | 证据 |
|---|---|---|
| G1 currency 分类/旧结果失效 | PASS | `test_tag_ch2_decision_cycle`、ROS bridge/online admission |
| G2 D3/D5/D6 fresh re-entry | PASS | rolling geometry、unsafe geometry 负例及 deterministic ROS chain |
| G3 不安全身份/来源/几何拒绝 | PASS | path refinement negative tests、online admission |
| G4 独立 refresh/non-refresh 计数 | PASS | `test_control_service_and_idle` 专项断言 |
| G5 6 次/8 秒 monotonic budget | PASS | 注入 steady clock 的 count/time 单元测试 |
| G6 新 batch/decision identity | PASS | deterministic ROS chain |
| G7 新决策 zero-query final DP | PASS | Decision 3 trace：`submitted_q=0`、final DP computed/cache hit |
| G8 Fake NavigateToPose dispatch | PASS | `test_tag_ch2_deterministic_ros_chain` |
| G9 成功 dispatch 清空 recovery window | PASS | production core dispatch/reset 路径及控制核心回归 |
| G10 Ours/Heuristic 共用生产语义 | PASS（静态+共享核心证据） | 两配置参数接入同一 Explorer core；未执行真实 Ours episode |
| G11 E1 exact event/failed trigger | PASS | 目标 E1 Python tests |
| G12 Stop/Cleanup 仍执行 | PASS | production runner cleanup + fake control STOP 测试 |
| G13 cleanup success 仍返回 failure | PASS | runner exit diagnostics：返回码 2、`exploration_complete=false` |
| G14 无真实运行越权/无 Nav2 查询 | PASS | 代码审查；未添加 Nav2 path-planning query |
| G15 Debug build/专项回归/证据一致性 | PASS（任务范围） | Debug build 无 `NDEBUG`；Path 16/16；adapter 任务专项 5/5；E1 targeted 23/23 |

## 4. 测试事实与限制

- Jazzy/Harmonic 容器 Debug 构建通过；compile commands 未发现 `-DNDEBUG` 或 `/DNDEBUG`。
- Path Refinement 全量：16/16 PASS。
- ROS adapter 全量：23/25 PASS；失败的 #22/#23 是既有 C4.3.1 fixture 测试，因外部历史路径缺少 `problem_manifest.json`，不触及本任务路径。任务专项 5/5 PASS：online admission、ROS bridge、real oracle、real refreeze、deterministic chain。
- E1 任务专项：23/23 PASS。完整历史 E1 discovery 中仍有 3 项环境/API 兼容错误（错误工作目录导入及当前 ROS Python Node 无 `count_services`），未改动无关测试或环境。
- 未启动真实 Docker/Gazebo/Explorer Start，未发送真实 NavigateToPose，未创建正式 episode；因此本报告不声称真实 ROS 证据。

## 5. 交付与证据完整性

- Algorithm 和 Explorer 分别提交、分别推送；提交 SHA 以最终 Git handoff 为准。
- 保留已有未跟踪 E1 报告、JSON 和 deterministic chain debug logs，未使用 `git add .`、未 reset/clean、未 force push。
- `ACCEPTANCE_EVIDENCE_INTEGRITY=PASS`：生产入口、实际状态转换、输入绑定和专项断言均与上述结论对应；历史 fixture 缺失和未运行真实环境已单独标注。
