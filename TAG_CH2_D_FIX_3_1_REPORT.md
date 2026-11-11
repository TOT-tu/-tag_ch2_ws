# TAG_CH2 D-Fix-3.1 阶段报告

## 1. 范围与结论

本阶段基于算法仓库 `5f3daca3a0dcd8d3cef23fd2876e4366efcc1af9` 和探索器仓库
`43c2d60b926190d615670d38f7d765124f42b037` 完成：

- D-Fix-3.1-A：B2/D-Fix-1 到 D-Fix-2 的冻结身份、风险资格和多维 currency 适配；
- D-Fix-3.1-B：只订阅真实输入并执行初始 `C_lower` exact-K DP 的 ROS 节点；
- D-Fix-3.1-C：真实 bookstore 环境中的冻结输入和基准 DP 验证。

证据结论为 `REAL_ROS_VERIFIED`，且仅限“真实 ROS 冻结输入与基准 DP”。真实
`ComputePathToPose`、查询结果接纳、两阶段精化和导航目标接管均为 `NOT_VERIFIED`。

## 2. 源码实现

新增 `tag_ch2_decision_ros_bridge.hpp/.cpp`：

- `RosFrozenDecisionBundle` 持有不可变 `JointDecisionSnapshot`，因此原始候选池、双地图、
  有向关系和风险在冻结周期内持续可访问；
- `build_ros_frozen_decision_bundle()` 从联合快照绑定完整 `FrozenSourceIdentity`，并显式转换
  `PlannerConfigurationIdentity` 到 D-Fix-2 `PlannerIdentity`；
- `build_risk_eligibility()` 对每条冻结有向关系调用 D-Fix-1 `admit_risk()`。资格计时采用两类
  地图实际接收 steady 时间中的较早值，不在转换时重新起算；
- `observe_ros_decision_currency()` 调用 `observe_full_currency()`；适配结果保留完整
  `FullCurrencyObservation`，并将 `INDETERMINATE`/版本围栏变化保守映射为不可用，而非
  `CURRENT`；
- `build_frozen_planner_query()` 仅固定 D-Fix-3.2 的“冻结身份 + Edge”请求构造边界，验证身份、
  有向端点和冻结联合快照，不发送 Action；
- `solve_baseline_preview()` 使用既有 `freeze_decision()`、`DecisionContext` 和
  `DpBudgetExecutor::solve_first_target(..., false, ...)`，只计算 `C_lower`，并分别记录冻结和
  DP 耗时及预算计数。

新增 `tag_ch2_readonly_decision_probe` 及 launch 文件。节点订阅 `/map`、
`/global_costmap/costmap_raw`、`/explore/tag_ch2/frontier_batch`，通过既有 Store 和联合快照
构造流程输出 JSONL 审计记录。回调只更新来源状态；定时流程负责构造、currency、风险、冻结和
基准 DP。节点没有 publisher、service client、Action client 或探索器控制调用，所有输出均标记
`BASELINE_PREVIEW_ONLY`。审计记录包含完整冻结版本、currency 原因、风险降级原因、`C_lower`
摘要、exact-K 结果、冻结/DP 耗时和预算计数。

必要构建改动仅位于 `src/tag_ch2_ros_adapter/CMakeLists.txt`。未修改 D-Fix-2 核心算法、B3
Action 生命周期或探索器源码。

## 3. 单元测试与 Debug 构建

使用镜像：

- `autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- `ROS_DISTRO=jazzy`

在容器独立目录 `/tmp/tag_ch2_d_fix_3_1_final_debug_ws` 中以只读源码挂载构建当前探索器、
`tag_ch2_path_refinement` 和 `tag_ch2_ros_adapter`：

```text
-DCMAKE_BUILD_TYPE=Debug
-DBUILD_TESTING=ON
-DCMAKE_EXPORT_COMPILE_COMMANDS=ON
```

两个编译数据库均未出现 `-DNDEBUG` 或 `/DNDEBUG`，测试断言有效。结果：

- 必要核心回归：4/4 通过（competition、online_decision、query_selection、decision_cycle）；
- ROS adapter CTest：6/6 通过；
- 新增 bridge 测试：T1—T11 全部通过。

最终补强 T1 的全部身份及规划器字段断言后，又在独立 Debug 目录
`/tmp/tag_ch2_d_fix_3_1_t1_final_ws` 直接运行最终 bridge 二进制，输出 T1—T11 为 11/11 通过；
编译数据库复核仍无 `NDEBUG`。

T1—T11 分别覆盖：合法联合身份、错误冻结身份拒绝、`NOT_VERIFIED` 不升级、真实
`admit_risk()` 有效映射、超时/身份不一致风险拒绝、occupancy 单变、occupancy 与 Costmap
同变、`INDETERMINATE`/围栏保守处理、`K_eff` 截断、冻结有向 Edge/端点和跨冻结拒绝、查询数
为零的初始 exact-K DP。测试使用抛异常的显式 `require()`，不依赖可能被 Release 消除的
`assert()`。

构建中仅观察到未由本阶段引入的测试源码警告：candidate-contract 测试的 GCC
`-Wdangling-reference` 提示，以及 joint-snapshot 测试未使用的 `split_csv()`；本阶段目标均成功
构建，相关历史测试代码未在本任务范围内修改。

证据等级：`SYNTHETIC_TEST`。

## 4. 真实 bookstore 只读验证

### 4.1 受控环境和输入

最终运行使用上述 Jazzy 镜像。容器独立 overlay 为
`/tmp/tag_ch2_d_fix_3_1_live_final_ws`，从当前未提交算法源码和未修改探索器源码重新构建；实际
包前缀均指向该 overlay，而非镜像中的陈旧接口：

```text
/tmp/tag_ch2_d_fix_3_1_live_final_ws/install/frontier_exploration_ros2
/tmp/tag_ch2_d_fix_3_1_live_final_ws/install/tag_ch2_ros_adapter
```

benchmark 本身未启动探索器节点。确认图中不存在 `/frontier_explorer` 后，只启动一个来自上述
overlay 的探索器进程，沿用仓库参数，仅以命令行启用既有正式候选导出开关；未修改探索器源码、
导航参数或目标派发逻辑。其日志确认 source revision 为
`43c2d60b926190d615670d38f7d765124f42b037`。probe 与 ROS 网络统一使用 simulation time。

最终话题及发布端 QoS：

| 话题 | 类型 | 发布端 QoS |
|---|---|---|
| `/map` | `nav_msgs/msg/OccupancyGrid` | reliable / transient-local |
| `/global_costmap/costmap_raw` | `nav2_msgs/msg/Costmap` | reliable / transient-local |
| `/explore/tag_ch2/frontier_batch` | `frontier_exploration_ros2/msg/TagCh2FrontierBatch` | reliable / volatile |

### 4.2 实际结果

probe 持续 30 秒，`run_id=3101`、`K_config=3`：

- 接收 occupancy 97 条、raw Costmap 44 条、正式候选 batch 10 条；
- 得到 37 条有效冻结与 exact-K 基准 DP 记录；map/candidate/freeze/preview 拒绝均为 0；
- 动态候选数 `M` 为 9、10、11，全部 `K_eff=3`；
- 31 次联合快照尝试因候选 batch/机器人位姿与冻结地图时间差超过既定容差而保守拒绝；没有放宽
  时间容差；
- 37 条记录全部为 `VALID`、`CURRENT` 和 `BASELINE_PREVIEW_ONLY`；预算计数恒为
  `submitted_q=0`、`dp_solver_count=0`、`baseline_dp_count=1`；
- 初始首目标实际为 1 或 2；目标值范围 `[4.844684767993223, 9.65817858546724]`；
- `C_lower` 有限边数随 M 为 81、100、121，最小值范围
  `[0.10000000149011612, 1.3200378979145058]`，最大值范围
  `[10.443299442719997, 14.213072916950363]`；
- 冻结耗时范围 120900—329705 ns；DP 耗时范围 133884—302003 ns；
- 风险资格实际出现 `(valid, unavailable)`：`(0,81)`、`(0,100)`、`(0,121)`、
  `(81,0)`、`(81,19)`、`(100,0)`；降级状态为 `EXPIRED` 或 `INVALID`，实际原因为
  `age_expired` 或 `risk_invalid`，没有把缺失/过期风险改成零风险。

首条有效记录的关键身份与结果：

```text
session_id=frontier-explorer-1794399593783823790-1
batch_id=6
joint_snapshot_id=1
candidate_pool_snapshot_id=1
map_snapshot_id=1
map_epoch=0
occupancy_content_version=8
cost_content_version=4
M=11, K_config=3, K_eff=3
C_lower: finite=121, min=1.106797197551496, max=14.117453946787906
selected_first=1
selected_sequence=[1,3,6]
objective=8.079069114296885
risk_valid=0, risk_unavailable=121 (age_expired)
freeze_duration_ns=190541, dp_duration_ns=219126
```

最后一条记录为 `M=9`、序列 `[1,3,4]`、目标值 `7.889608130891432`，风险 81/0，说明运行
窗口内既真实观察到风险降级，也观察到有效在线风险。

成功冻结后的持续 currency 观察记录了 69 次硬失效观察；最终冻结因后续正式候选/地图更新为
`STALE`。这是只读冻结失效观察，不跨冻结复用旧身份；新的合法输入会创建新的预览记录。

节点摘要明确记录 `read_only=true`、`publishers=0`、`action_clients=0`。benchmark 中原有探索器
继续按其既有逻辑运行，但本阶段新增节点没有执行 `ComputePathToPose`、没有创建
`NavigateToPose` 客户端，也没有发布或接管导航目标。

仓库外最小运行证据保存在：

```text
/tmp/tag_ch2_d_fix_3_1_runtime_evidence_final_20261111
```

其中 JSONL、summary、probe 日志的 SHA-256 分别为：

```text
938d50e2005c229fea0762e3b0161dca775f09735fd07d8516651ce764ac905d
bb4f6bfa31004c5167460a164cc020d4eeaa95bef729d7683d4d7c64a8f01beb
6be16e079440ace5582a5f689d7b81a9d20b2b5df3792c54dcb3afd1b6b3e966
```

证据等级：`REAL_ROS_VERIFIED`，仅限真实 ROS 冻结输入与基准 DP。

## 5. 未验证边界与开放问题

- `OI-02` 保持 `OPEN`：正式候选、双地图与 Nav2 内部地图仍无严格同源认证；全部真实预览均明确
  为 `strict_map_association=NOT_VERIFIED`。
- `OI-05` 保持 `OPEN`：本阶段完成真实冻结输入与只读基准 DP，但没有把 B3 真实查询结果接入
  D-Fix-2 两阶段矩阵。
- `OI-06` 保持 `OPEN`：冻结规划请求端点与最终探索器 `NavigateToPose` 端点的一致性尚未完成集成
  证明。
- `OI-09` 保持 `OPEN`：本阶段没有执行真实规划查询，不能补足动态 `CURRENT` 查询样本。

因此以下能力仍为 `NOT_VERIFIED`：Nav2 内部配置严格身份、真实规划 Action、D-Fix-1 规划代价
接纳、两阶段在线精化、最终目标派发一致性及论文实验有效性。
