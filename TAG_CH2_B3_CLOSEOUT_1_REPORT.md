# TAG_CH2-B3-CLOSEOUT-1 报告

## 结论

本阶段完成 B3 查询配置的冻结与可追溯绑定，并从正式源码提交
`fa1fddc3bbf93bb84b7eec284d06fcc9e1c96238` 重建 Jazzy overlay，完成一条
bookstore 最小真实规划查询。该查询使用 `DIAGNOSTIC_NONZERO_CONFIG`
（`w_d=1.0`、`r_s=0.5`、`gamma=0.5`），返回 `SUCCESS`，查询前后 currency
均为 `CURRENT`，且统一代价下界校验通过。

这证明本阶段的参数可从 ROS 启动配置冻结到联合快照、候选池和规划查询；它不构成严格地图同源认证、
连续多边验证或论文实验有效性证明。

## 修改文件

- `src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_query_configuration.hpp`
- `src/tag_ch2_ros_adapter/src/tag_ch2_query_configuration.cpp`
- `src/tag_ch2_ros_adapter/src/tag_ch2_single_edge_query.cpp`
- `src/tag_ch2_ros_adapter/launch/tag_ch2_bounded_edge_query.launch.py`
- `src/tag_ch2_ros_adapter/CMakeLists.txt`
- `src/tag_ch2_ros_adapter/test/test_tag_ch2_joint_snapshot.cpp`
- `src/tag_ch2_ros_adapter/test/test_tag_ch2_planner_query_contract.cpp`
- `TAG_CH2_OPEN_ISSUES.md`
- `TAG_CH2_B3_CLOSEOUT_1_CONFIG.json`
- `TAG_CH2_B3_CLOSEOUT_1_RUNTIME.json`

未修改探索器、A1--A4 数学实现、Nav2、DP 或查询排序策略。

## 参数传递链审计

运行节点只构造一次已校验的 `FrozenQueryConfiguration`。它同时产生
`UnifiedCostConfig`、`JointRiskConfiguration`、`max_candidates`、候选--地图
时间差上限和 `local_parameter_version`，随后一次性写入
`JointSnapshotBuildRequest`。`JointDecisionSnapshot` 将统一代价与版本传给
`CandidatePoolSnapshot`；从该冻结池构造的 `PlannerQueryRequest` 再调用既有
`compute_unified_edge_cost()`。

因此，启发式与规划路径代价共享同一冻结 `UnifiedCostConfig`，都使用目标候选的
`frontier_size` 作为 `I_j`，端点策略固定为 `REQUEST_ENDPOINT_ADJUSTED`；未新增
起点运动时间项，也未采用探索器 MRTSP 参数。A4/DP 可接收同尺度数值矩阵，但尚未接入
真实 B3 查询结果：`NOT_INTEGRATED`。

此前诊断节点将统一代价、风险配置和本地参数版本硬编码（版本恒为 `1`）。现在 12 个
规定 ROS 参数加上原有 `max_candidates=12` 和 2 s 候选--地图上限共同形成单一冻结配置。
默认值仍是历史接口诊断值，不是论文推荐实验参数；非法、非有限、负值、非归一化风险权重或
非 `REQUEST_ENDPOINT_ADJUSTED` 的端点策略会拒绝启动，不会自动归一化。

## 本地参数版本

规范化字符串字段按以下顺序以 `|` 连接：距离权重、传感器范围、收益指数、端点策略、两项端点
容差、代价 epsilon、走廊半宽、占据阈值、三项风险权重、候选上限、时间上限。字符串前缀为
`tag_ch2_local_config_v1`，浮点数使用 classic locale 与 `max_digits10`，随后逐 UTF-8 字节执行
FNV-1a 64（offset `14695981039346656037`，prime `1099511628211`）；零哈希明确拒绝。

这只是本地配置内容标识，不是来源认证或密码学安全证明。完整真实配置和指纹
`11561791086751714418` 见 [配置证据](TAG_CH2_B3_CLOSEOUT_1_CONFIG.json)。专项测试覆盖相同配置
稳定、每个影响字段在测试值下改变版本、联合快照/候选池传播以及非法输入拒绝。

## 测试

### SYNTHETIC_TEST

在 `autonomous-exploration-benchmark:jazzy-harmonic` 的 ROS 2 Jazzy 环境中，从正式源码提交构建：

```bash
colcon build --packages-select frontier_exploration_ros2 tag_ch2_path_refinement tag_ch2_ros_adapter \
  --build-base build/tag_ch2_b3_closeout_1_runtime \
  --install-base install/tag_ch2_b3_closeout_1_runtime \
  --cmake-args -DBUILD_TESTING=ON
ctest --test-dir build/tag_ch2_b3_closeout_1_runtime/tag_ch2_path_refinement \
  -R test_tag_ch2_cost_model --output-on-failure
ctest --test-dir build/tag_ch2_b3_closeout_1_runtime/tag_ch2_ros_adapter \
  -R 'test_tag_ch2_(map_snapshot|joint_snapshot|planner_query_contract)' --output-on-failure
```

结果：`test_tag_ch2_cost_model` 1/1、`test_tag_ch2_map_snapshot` 1/1、
`test_tag_ch2_joint_snapshot` 1/1、`test_tag_ch2_planner_query_contract` 1/1 全部通过。规划生命周期状态机是 B3.3 已验收代码，
本次未修改其源文件；其行为没有在本阶段重复重构或改变。

编译仅出现既有候选池测试的悬空引用告警和既有未使用辅助函数告警；本阶段新增配置源文件无新增
编译告警，构建成功。

### REAL_ROS_VERIFIED

- Docker 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
  (`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`)
- ROS：Jazzy；`nav2_msgs` 版本 `1.3.13`
- planner：`/compute_path_to_pose`，`planner_server=active [3]`，插件 `GridBased`
- 探索器源码 revision：`43c2d60b926190d615670d38f7d765124f42b037`
- 查询程序：`/tmp/tag_ch2_dev_ws/install/tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_single_edge_query`
- 查询二进制 SHA-256：`a3d7b2dbd46219e0a70ec5947d44b986b4552e0a0a346918271a5803e886cbf5`

唯一探索器从 cold idle 通过正式控制服务启动。收到正式候选、`/map` 与 raw Costmap 后，节点冻结
联合快照 `1`（4 条有向关系），预算设为 1，并对 `e0j: 0 -> 1` 发出一条
`ComputePathToPose`。结果为 `SUCCEEDED/error_code=0`：路径长度
`2.5762374800357306 m`，启发式代价 `0.15124984222025073`，规划路径统一代价
`0.15947981465403291`；`hat C <= C^p`。查询前后均为 `CURRENT`，因此当前精化代价非缺失。
完整冻结身份、版本、路径端点和 Stop 记录见
[运行证据](TAG_CH2_B3_CLOSEOUT_1_RUNTIME.json)。

查询后使用不带 `-t` 的立即 Stop，响应为 `accepted=true, scheduled=false`；六秒观察窗口中探索器
目标派发计数保持 `10 -> 10`。B3 节点未发送 `NavigateToPose`。

`strict_map_association=NOT_VERIFIED`、`nav2_internal_costmap_frozen=NOT_VERIFIED` 保持不变；没有因为本次
成功结果将风险缺失置零或授予严格认证。

## 版本关系与交付边界

真实二进制由源码提交 `fa1fddc3bbf93bb84b7eec284d06fcc9e1c96238` 构建，其 SHA-256 如上。此报告、
JSON 证据和台账将在独立的文档提交中交付；该文档提交不改变运行语义。最终文档 HEAD 将在交付记录中
与该源码提交、运行二进制 SHA-256 一并列出，不能以最终 HEAD 替代二进制来源证明。

尚未解决：OI-02 严格地图同源、OI-05 DP 决策集成、OI-06 最终派发端点一致性、OI-07 异常停止边界、
OI-08 论文实验，以及新增 OI-09 动态地图连续有效多边查询。OI-09 的后续边界是
B3-CLOSEOUT-2；本阶段到此停止。
