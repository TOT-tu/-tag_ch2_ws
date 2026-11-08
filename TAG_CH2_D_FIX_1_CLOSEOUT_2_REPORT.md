# TAG_CH2-D-Fix-1-CLOSEOUT-2

## 完成状态

本轮最后定点返工已完成。P1-1、P1-2 已修复，受控 PlannerObservation、RiskAdmission、
FullCurrencyObservation 专项测试已补齐并实际通过；未修改 B3 Action 生命周期、STALE 门控、
统一代价、DP 或探索器仓库。

## 关键修复

1. build_planner_observation() 直接核对实际 PlannerQueryRequest 与冻结身份：起点、终点、frame、
   action_name、planner_id、use_start，以及传入规划器配置与冻结配置。它同时复用
   adapt_planner_execution_result() 和 diagnostic_refined_cost，验证原始 Action 成功、error
   code=0、路径和统一代价下界。失败原因写入 evidence_reasons，不能由调用方成功布尔值伪造。
2. observe_full_currency() 不再用当前消息的 goal_point.value_or(center_point) 重新选端点。
   正式 session/batch/source-generation 身份成立时，复用冻结 CandidatePoolSnapshot 已保存的
   规范化代表位置；候选身份变化仍由 candidate_changed 拒绝跨冻结复用。合法 goal 与无效 goal
   的 center fallback 均通过同一冻结规范化结果保持 endpoints_changed=false。

## 实际修改

- src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_online_admission.hpp
- src/tag_ch2_ros_adapter/src/tag_ch2_online_admission.cpp
- src/tag_ch2_ros_adapter/test/test_tag_ch2_online_admission.cpp
- TAG_CH2_D_FIX_1_REPORT.md
- TAG_CH2_D_FIX_1_CLOSEOUT_2_REPORT.md

## 构建与测试

环境：autonomous-exploration-benchmark:jazzy-harmonic，digest
sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59，ROS 2 Jazzy。
探索器仓库以只读方式构建消息接口，未产生修改。

容器内使用独立临时目录重新构建：

    colcon build --packages-select tag_ch2_path_refinement tag_ch2_ros_adapter
      --build-base /tmp/tag_ch2_closeout_build
      --install-base /tmp/tag_ch2_closeout_install
      --cmake-args -DBUILD_TESTING=ON

CTest 实际结果：

- tag_ch2_ros_adapter：5/5 通过：test_tag_ch2_online_admission、test_tag_ch2_map_snapshot、
  test_tag_ch2_joint_snapshot、test_tag_ch2_planner_query_contract、test_tag_ch2_query_diagnostics。
- tag_ch2_path_refinement：test_tag_ch2_cost_model 1/1 通过。

专项测试直接覆盖：

- 同一请求合法成功路径的 B3_CURRENT 和 occupancy-only STALE 的 ONLINE_ESTIMATE；
- 请求起点、规划器身份不一致拒绝；
- goal 有效和 goal 无效时 center fallback 的冻结端点复用；
- 风险 VALID、风险缺失、occupancy-only 变化、Costmap/候选同时变化、围栏 INDETERMINATE、
  0.5 秒年龄过期；
- Action 失败、诊断代价缺失、三时刻任一硬失效；
- 64 位 JSON 身份和引号/反斜杠转义。

## 未验证与剩余问题

真实 bookstore ROS 查询和 NavigateToPose 未运行，证据等级为 NOT_VERIFIED。OI-02、OI-05、
OI-09 保持 OPEN；本轮不进入 D-Fix-2。
