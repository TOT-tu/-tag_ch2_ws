# TAG_CH2 Experiment 1：第一次 Bookstore Real Capture 合同（后续审查用）

状态：`FIRST_BOOKSTORE_CAPTURE_STILL_BLOCKED`。本文件不是启动命令，不授予本轮真实运行权限。

## 1. 前置条件

只有用户另行授权后，才可使用一个新的唯一运行身份开展一次 Bookstore 短时 capture。开始前必须复核：Algorithm/Explorer 源码 SHA、配置 SHA、实际镜像和挂载、运行 UID/GID、证据目录读写权限、`CONFIGURED_RMW` 与现场 `ACTUAL_RMW`、Bookstore S0 身份、Persistent lifecycle gate 和 G0–G8 全部门禁。

任何 CLI lifecycle gate、readiness 不稳定、S0 身份不明、Start 送达不明、旧会话未清理或原始证据不可读，都必须在 Gazebo/Explorer 启动前停止。

## 2. 单次范围

- 只允许 Bookstore；不自动加入 Corridor；
- 只允许一个新的运行身份和一次 Start 送达；
- 使用 `experiment1_capture_v1.json` 的 M/K/选择和 90 秒/3 goal 上限；
- 每 Episode 最多两个不同 Candidate Batch Problem；不足不补跑凑数；
- 不修改 Ours 算法、Currency、Fallback、Navigation、Risk、Sensitivity 或旧 C4；
- 结束必须确认 Action 终态、Explorer Stop、环境清理、证据可读和 SHA。

## 3. 必须归档

除完整原始日志（按授权决定是否留在仓库外）外，至少归档：运行身份、部署 manifest、配置快照、场景及起点证据、Candidate Batch、全部 exported Problem、选择状态/未选原因、Stop/Cleanup 证据和计数。每个 Problem 必须绑定 Problem/Episode/Scene/Candidate Batch/Map/Costmap/Planner identity、M/K、M² relation 和实际 capture sequence。

## 4. 不得提前声称

取得两个 Problem 只代表 `CAPTURE_ENTRY` 有输出，不代表 `REFERENCE_CHAIN`、`RISK_SENSITIVITY_VALID`、`DECISION_QUALITY_VERIFIED` 或论文样本资格通过。必须把真实 Explorer 事件、候选导出、reference 查询、风险/敏感性及来源资格分开审查。

## 5. 当前阻断

本任务真实执行开关关闭；Bookstore S0 仍是 `HISTORICAL_S0_NOT_CURRENTLY_RUNTIME_VERIFIED`。因此本合同仅作为下一次独立审查的输入，不得由当前脚本自动启动。
