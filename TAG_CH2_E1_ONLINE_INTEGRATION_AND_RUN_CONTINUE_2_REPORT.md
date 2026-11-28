# TAG_CH2-E1-ONLINE-INTEGRATION-AND-RUN-CONTINUE-2

状态：`INCOMPLETE`（工程修复和真实运行已执行；真实闭环达到 2 次，但运行器未在请求上限处停止，未满足本轮完整验收）

## 身份

- 算法 HEAD：`2fc7714c2ac704fe709e6b6a6739dd59321ea3bb`
- Explorer HEAD：`00d0865eba6487a92f157ad43e810bc65a135f5c`
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- overlay 已安装 Explorer revision：`00d0865eba6487a92f157ad43e810bc65a135f5c`

## 修复与测试

1. 有效视距实际传入 `run_decision_cycle`，使用 `min(K_cfg,M)`。
2. 正式请求批次必须被 Store 接纳；同批次仅在适配内容一致时复用。
3. 活动 Oracle 期间地图、Costmap、候选和仿真时间使用 Oracle ingress，避免双写。
4. 清理确认来自实际结果和 `ros_idle()`，不再手工填写 `true`；未确认清理形成跨实例安全阻断。
5. 冻结池 `candidate_id → source_index → request sequence` 映射，并拒绝无效导航端点。
6. 仅对真实、当前、已提交且明确 `NO_VALID_PATH` 的关系执行 `CONSERVATIVE_NO_VALID_PATH_REJECTION`。
7. Debug 构建成功；针对性 CTest 5/5 PASS（probe support、planner executor、query contract、oracle、admission）。

## 真实运行证据

目录：`/home/robot/TAG_CH2_E1_ONLINE_INTEGRATION_AND_RUN_CONTINUE_2_20261128_R1`

- Explorer Start：1 次，响应 `accepted=true, state=running`。
- TAG_CH2 决策请求：36 次。
- `ComputePathToPose` 提交：38 次（由审计的 `submitted_queries` 求和）。
- `NavigateToPose`：2 次成功到达；对应决策 2、3 的 `ONLINE_SELECTED`。
- 连续 TAG_CH2 导航闭环：2 次；目标要求至少 3 次，因此未通过。
- 其余请求主要因 `HARD_INVALIDATION`、`PREPARATION_TIMEOUT` 或 `ACTION_FAILURE:COMPLETED` 被安全拒绝/取消。
- Stop：类型化控制客户端返回 `accepted=true, state=idle`；随后容器已清理。

本轮实际请求数和查询数超过合同上限（15/45）；这是运行器缺少运行时预算门禁造成的验收缺陷，必须在再次真实运行前修复，不能将本轮结果标记 COMPLETE，也不能把超限运行作为正式科研样本。

保持：`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。

## 后续阻断

- 在运行器/Explorer 控制路径加入实际请求、查询和导航预算门禁，并增加离线回归。
- 只有取得新的明确真实运行授权后，才能再次启动 Bookstore；本轮不自动重试。
