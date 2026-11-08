# TAG_CH2 D-Fix-1 阶段报告

## 状态

D-Fix-1.1、D-Fix-1.2、D-Fix-1.3 的独立适配接口已实现，未修改 B2 的严格
`check_joint_snapshot_currency()` 语义，也未修改 B3 的 Action 生命周期、单在途门禁、
超时取消、迟到结果隔离或 `gate_planner_result_by_currency()` 门控行为。

## 实现内容

- `MapRecord` 绑定有效地图接收时的 `steady_clock` 时间；乱序消息仍在旧记录年龄上不产生刷新。
- `MapSnapshotStore::observe()` 与 `FrontierBatchStore::observe()` 在各自同一把锁内返回记录和版本计数。
- `tag_ch2_online_admission.hpp/.cpp` 提供 `FullCurrencyObservation`、`RiskAdmission`、
  `PlannerObservation`、`CostAdmission` 以及冻结身份和规划器配置身份。
- 多维观察同时保留 occupancy、raw Costmap、epoch、几何、候选、端点、探索器参数、本地参数、
  规划器配置、source missing 和版本围栏变化原因；围栏变化返回 `INDETERMINATE`。
- 风险只可产生 `ONLINE_ADMISSIBLE`，严格验证器未实现，因此不产生 `STRICT_VERIFIED`，也不填充
  `JointRelationRisk::decision_risk_score`。
- 规划代价从 `CurrencyGatedPlannerResult::diagnostic_refined_cost` 读取；Costmap 变化降为
  `DIAGNOSTIC_ONLY`，仅 occupancy 变化可在其他条件满足时形成 `ONLINE_ESTIMATE`。
- `frozen_identity_json()` 将 64 位身份/版本写为 JSON 字符串，避免浮点精度损失。

## 测试与证据等级

- `SYNTHETIC_TEST`：新增 `test_tag_ch2_online_admission`，设计覆盖 stale+occupancy 变化的
  `ONLINE_ESTIMATE`、raw Costmap 变化拒绝、身份不一致、年龄过期、Action 失败和 64 位 JSON 字符串；
  受依赖/运行时环境限制本次未执行。
- `NOT_VERIFIED`：受影响包构建尝试因环境缺少 `nav2_msgs` CMake 包终止；现有 B2/B3 回归二进制
  进一步因运行时 `GLIBCXX_3.4.32`/`GLIBC_2.38` 高于当前容器版本而无法执行。
- `STATIC_REVIEW`：确认 B2/B3 原接口未被覆盖，诊断代价只取自 `diagnostic_refined_cost`，未回填
  `current_refined_cost`，且未接入 A4 `verified_costs` 或 DP。
- `NOT_VERIFIED`：本环境缺少 `nav2_msgs` CMake 包，无法编译 ROS 适配包；未宣称真实 ROS 验证。

## 未解决问题

OI-02、OI-05、OI-09 保持 OPEN；D-Fix-1 不实现严格地图同源验证、DP 接入、在线矩阵更新或
真实规划器配置监控。探索器仓库未修改。

## 下一阶段条件

具备进入 D-Fix-2 设计讨论的接口基础，但在完整 ROS 依赖环境中编译并完成真实 ROS 只读烟测前，
不得将本阶段标记为 `REAL_ROS_VERIFIED`，也不得输出严格认证结论。
