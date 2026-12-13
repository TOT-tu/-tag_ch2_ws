# TAG_CH2 Experiment1 First Bookstore Capture Contract V3

本合同只定义首次真实固定 Problem 采集；它不要求完整自主探索，也不授权本轮执行。

| 项目 | 约束 |
|---|---|
| 场景/起点 | Bookstore / `BOOKSTORE_S0`，现场验证 |
| 状态生成 | 真实公共 Explorer 候选批次 |
| 后置评价 | Ours 风险与敏感性（冻结 C1 后置运行） |
| 规划视距/候选 | K=8 / M≤12 |
| 采集窗口 | ≤90 秒 |
| C1 导出 / 预查询入选 | ≤3 / ≤2 个不同 Candidate Batch |
| Navigation Goal | ≤3 |
| Gazebo / Explorer Start | ≤1 / ≤1 |
| 自动补跑 | 0 |
| C2/C3 参考查询 | 0 |
| 完整探索/返航 | 不要求 |

## 工程成功

场景和起点身份可信；唯一 Explorer Start；窗口和导航上限未超标；Stop 已确认；所有活动 Navigation Action 达到可信终态；进程和容器 Cleanup 完成；原始运行证据可读取、可核 SHA。

## Problem 数据成功

至少一个新 Problem；K=8 配置身份正确；严格 C1 Loader PASS；M² 有向关系完整；Candidate Batch、capture sequence、冻结地图身份可追溯；采集前选择没有读取风险或参考结果。

判定组合：

- `CAPTURE_ENGINEERING_PASS / PROBLEM_DATA_PASS`：两者均满足；
- `CAPTURE_ENGINEERING_PASS / NO_ELIGIBLE_PROBLEM`：工程成功但无合格 Problem，不得自动补跑；
- `PROBLEM_DATA_PRESENT / ENGINEERING_INCOMPLETE`：有文件但 Stop/Cleanup 或终态证据不足，不得数据准入。

`FRONTIER_EXHAUSTED`、`RETURN_SUCCEEDED` 不是本合同的强制条件。`DECISION_OUTPUT_AVAILABLE` 不等于 `DECISION_QUALITY_VERIFIED`。
