# First Real Bookstore Capture Contract V2

本文件只是下一轮授权审查草案，不是本轮授权，也不会自动启动采集。

## 必须先满足

- 双仓源码 SHA、分支、工作区 clean 状态与预期身份。
- Jazzy Debug/Manifest、镜像 ID、现场 `ACTUAL_RMW`、Explorer/control/exporter binary SHA。
- G0—G8：证据目录 UID/GID/可读写预检、无 Gazebo preflight、Persistent lifecycle readiness、scene/start identity、稳定复查和唯一 run identity。
- `--experiment1-mode`、K=8、M≤12、`DISTINCT_CANDIDATE_BATCH_FIRST_SUCCESS`、最多 3 个 exported Problems/3 个 Navigate goals。

## 工程成功与 Problem 数据成功

工程成功要求：场景和起点现场可信、唯一 Explorer Start、窗口和导航上限未超标、Stop 已确认、活动 Navigation Action 均为可信终态、进程/容器 Cleanup 完成、原始证据可读取。

Problem 数据成功要求：至少 1 个新 Problem、K=8 身份正确、严格 C1 Loader PASS、M² 完整、Candidate Batch 与冻结地图可追溯、采集前选择未读取风险或参考结果。

工程成功但没有合格 Problem 时使用 `CAPTURE_ENGINEERING_PASS / NO_ELIGIBLE_PROBLEM`，不得自动补跑；有 Problem 但 Stop/Cleanup 失败时不得授予数据准入。

## 运行与停止

仅一次 Explorer Start；不得补跑或切换算法。必须记录候选批次、C1 strict loader、M² relations、capture sequence、两个 distinct batch 的 selection reason、Stop、Action 终态和 Cleanup。任何真实 C2/C3 query 必须按其独立授权和证据资格执行；本合同不自动授权 Planner Action。

## 交付判定

首次固定 Problem 采集不要求 `FRONTIER_EXHAUSTED` 或 `RETURN_SUCCEEDED`。只按上述工程成功与 Problem 数据成功分别判定，并记录 `OURS_METHOD_PARTICIPATION`。`DECISION_OUTPUT_AVAILABLE` 不等于 `DECISION_QUALITY_VERIFIED`；历史 K4 不能当作 K8。
