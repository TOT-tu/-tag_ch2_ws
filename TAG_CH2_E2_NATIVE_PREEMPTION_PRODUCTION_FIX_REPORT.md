# TAG_CH2-E2-NATIVE-ASYNC-PREEMPTION-PRODUCTION-INTEGRATION-FIX

Status: `PARTIAL_COMPLETE_PREFLIGHT_PENDING`

本轮仅完成离线源码、配置和隔离Debug测试；Bookstore/Gazebo、Explorer Start、NavigateToPose、ComputePathToPose及正式科研episode均为0。真实部署Preflight未执行，不能据此宣称真实在线闭环已验证。

## 修改摘要

- Explorer `consider_preempt_active_goal()` 在TAG_CH2模式下只发起一次取消请求，并等待可信终态；终态后由`try_send_next_goal()`重新进入统一TAG_CH2请求路径，不调用Native MRTSP抢占策略。取消拒绝/异常保留活动Goal安全状态。
- `dispatch_goal_request()`已有的统一目标构造继续用于TAG_CH2，但本轮补齐了抢占门禁的状态保持，确保新目标仍为`tag_ch2_refinement`并携带Session/Batch/Decision/Opportunity/Attempt及Source/Sequence索引。
- `FrontierExplorerNode`保存当前冻结请求的`source_indices`，接收结果时验证`selected_sequence_index -> source_indices -> selected_source_index`，失配直接取消决策且不派发Goal。
- 三模式活动配置统一采用Benchmark生命周期/几何参数；策略选择和TAG查询预算仍由各模式专属配置控制。Legacy诊断配置未改动。

## 配置

`config/tag_ch2_online_explorer.yaml`、`scripts/e2/config/original_mrtsp_explorer.yaml`和`scripts/e2/config/tag_ch2_online_explorer.yaml`的共同值为：`escape_enabled=true`、`goal_preemption_enabled=true`、`post_goal_settle_enabled=false`、`return_to_start_on_complete=false`、最小距离`0.8 m`、visit tolerance`0.40 m`、`occ_threshold=65`、`dp_planning_horizon=8`。实际安装文件与Explorer源码配置逐字节一致。原始三模式运行仍需真实Launch确认，故部署资格为`PREFLIGHT_PENDING`。

## 验证矩阵

| 项目 | 命令/证据 | 结果 |
|---|---|---|
| T1 TAG抢占闭环 | `ctest .../frontier_exploration_ros2`，`test_preemption_flow`及`test_control_service_and_idle` | PASS |
| T2 策略隔离 | `test_preemption_flow`、`test_unified_navigation_dispatch` | PASS |
| T3 Source/Sequence映射 | `RejectsTagCh2SourceSequenceMappingMismatch`及统一派发测试 | PASS |
| T4 异步取消/Stop竞争 | `test_control_service_and_idle`全量 | PASS |
| T5 预算/回退 | `tag_ch2_path_refinement` 16项及Explorer回归 | PASS |
| T6 配置一致性 | E2离线合同检查及安装文件`cmp` | PASS（离线） |
| Explorer Debug | `ctest --test-dir /tmp/e2_pilot_build_ws/build_native_async_fix/frontier_exploration_ros2 --output-on-failure` | 10/10 PASS |
| Path refinement Debug | 同上`tag_ch2_path_refinement` | 16/16 PASS |
| ROS adapter Debug | 同上`tag_ch2_ros_adapter` | 24/24 PASS |
| NDEBUG | 三包`compile_commands.json`检索无`-DNDEBUG` | PASS |
| E2合同 | `python3 scripts/e2/test_three_mode_pilot_contract.py --output /tmp/native_preemption_contract_test` | `PILOT_G0_OFFLINE_ACCEPTANCE=PARTIAL`；真实运行项NOT_VERIFIED |

本轮构建使用`autonomous-exploration-benchmark:jazzy-harmonic`持续容器`tagch2-e2-build-20261206`，独立Debug工作区`/tmp/e2_pilot_build_ws`；未启动仿真或真实Action。测试证据类型为`SYNTHETIC_TEST`，真实ROS能力为`NOT_VERIFIED`。

## 证据与Git覆盖

结构化结果见同名JSON。生产依赖包括上述Explorer源码/测试/config、算法E2配置及既有构建入口，均列为本轮显式提交文件；Docker/ROS系统依赖留在外部环境并由`TAG_CH2_BUILD_ENV.md`记录。报告和结果不包含大型日志或构建产物。

Explorer源码基准：`28c69d798f48b9a77842c9125c1a9a8d92f6453a`（本轮待提交修改）。算法源码基准：`b2fd2fb7ad0c69e3321237ccb473d08ef4f463d7`（本轮待提交修改）。

## 未验证边界

真实Launch参数转发、三模式实际运行身份、Nav2 Action终态、在线预算和Preemption在真实ROS executor中的竞争仍待GPT审查后单独授权；本轮不自动进入Bookstore实验。
