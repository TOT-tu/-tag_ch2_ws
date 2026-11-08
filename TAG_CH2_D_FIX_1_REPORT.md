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

## D-Fix-1-CLOSEOUT-1 返工记录

初版宿主机构建失败的历史原因保留：宿主机为 ROS Humble，找不到 nav2_msgs，且旧二进制要求
GLIBCXX_3.4.32/GLIBC_2.38。返工使用只读挂载的探索器源码和 Docker 镜像
autonomous-exploration-benchmark:jazzy-harmonic，digest
sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59；ROS 2 Jazzy，
nav2_msgs 与 frontier_exploration_ros2 均可解析。探索器仓库未修改。

修复：admit_cost() 统一检查提交、完成、使用三个时刻；新增
build_planner_observation() 从同一 PlannerQueryRequest、原始 PlannerExecutionResult 和
CurrencyGatedPlannerResult 交叉校验路径、错误码、统一代价、诊断代价和身份；查询身份的必要字段
必须非零/非空；补齐规范化 source/target 位置、机器人起点、frame、参数和规划器配置检查；
JSON 补齐候选、关系和规划器字段并以字符串无损保存 64 位整数；风险/代价默认有效期改为 0.5 秒。

返工构建成功。容器内专项和受影响回归结果：

    tag_ch2_ros_adapter: 5/5 passed
    test_tag_ch2_online_admission
    test_tag_ch2_map_snapshot
    test_tag_ch2_joint_snapshot
    test_tag_ch2_planner_query_contract
    test_tag_ch2_query_diagnostics
    tag_ch2_path_refinement: test_tag_ch2_cost_model 1/1 passed

证据等级为 SYNTHETIC_TEST。真实 bookstore ROS 查询和 NavigateToPose 烟测未运行，仍为
NOT_VERIFIED；B2/B3 Action 生命周期、STALE 门控和统一代价未修改。

## D-Fix-1-CLOSEOUT-2 返工记录

本轮修复 P1-1 和 P1-2，并补齐直接专项测试。初版构建失败及 CLOSEOUT-1 的返工历史均保留。

- build_planner_observation() 现在比较 request 的冻结规范化起点、终点和 frame，以及
  action_name、planner_id、use_start 和完整 PlannerConfigurationIdentity；任何不一致都保留明确
  evidence_reasons，并拒绝在线资格。
- observe_full_currency() 不再从当前候选的 goal_point 或 center_point 重新选择端点。正式
  session/batch/source-generation 身份是候选不可变边界，匹配时继续使用冻结 CandidatePoolSnapshot
  的规范化代表位置；身份变化仍报告 candidate_changed。
- test_tag_ch2_online_admission 现实际构造 JointDecisionSnapshot、PlannerQueryRequest、
  PlannerExecutionResult 和 CurrencyGatedPlannerResult，调用受控转换；同时覆盖 goal 点、
  center fallback、端点/规划器身份拒绝、风险资格、年龄、多维变化和版本围栏。

本轮证据等级为 SYNTHETIC_TEST；未运行真实 bookstore ROS 查询或 NavigateToPose，仍为
NOT_VERIFIED。未进入 D-Fix-2。

具备进入 D-Fix-2 设计讨论的接口基础，但在完整 ROS 依赖环境中编译并完成真实 ROS 只读烟测前，
不得将本阶段标记为 `REAL_ROS_VERIFIED`，也不得输出严格认证结论。
