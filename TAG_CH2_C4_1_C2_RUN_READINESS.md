# TAG_CH2-C4-1-C2 运行准备状态

本文只记录 C4-1-C1 完成后的准入事实，不构成 C4-1-C2 执行或 Action 授权。

## 当前结论

```text
M3_REAL_PROBLEM_STATUS: PASS
M3_REAL_PROBLEM_ID: 5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126
STRICT_C1_RELOAD: PASS
M3_RELATION_COVERAGE: 9/9
FROZEN_ROUNDTRIP: PASS
C4_1_C2_PREPARATION_STATUS: READY_FOR_SEPARATE_REVIEW
ACTION_AUTHORIZATION: NOT_AUTHORIZED
```

正式问题位于：

```text
/home/robot/TAG_CH2_C4_1_C1_REAL_M3_CAPTURE_20261122.HkiXyB/attempt_01/c1_export/problem_5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126
```

该目录由 run 6411、ROS domain 191 的唯一真实 bookstore episode 导出，schema 1、`candidate_count=3`、`effective_horizon=3`，严格 loader 重新计算身份并通过。OccupancyGrid SHA-256 为 `0fdd6c67c361d957e0f80ed1b0ce486e271575e4dc2a547a211c79c2393e2b96`，raw Costmap SHA-256 为 `82aee64c0e70dc2245f282959cdd58ba5b9119557f2e9650ec2d813c356ba542`。

## 下一阶段仍须独立完成的门禁

C4-1-C2 必须在新指令中重新核对当前源码、正式问题不可变性、Controlled Context、Planner/Probe 身份、H0 恢复策略、查询上限、停止与证据目录。C1 只证明同一合法冻结中的真实 M=3 问题可严格重载；`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、受控 Planner 地图一致性未测试，未执行 9 条 `ComputePathToPose`，未生成 Batch、参考矩阵或 L3 证书。

本阶段 Explorer 的一个正常 `NavigateToPose` 已在 Stop 后进入 CANCELED 终态，没有活动目标或停止后新增派发。C1 exporter 和 C3 正式参考查询提交数均为 0。
