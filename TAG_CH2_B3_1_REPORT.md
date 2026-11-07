# TAG_CH2-B3.1：规划查询契约与统一代价适配报告

## 结论

已完成纯 C++ 的冻结规划查询契约。输入只能是 `JointDecisionSnapshot` 内已存在的有向访问关系，
输出保留快照、地图、候选批次和参数身份；规划路径适配直接调用既有
`compute_unified_edge_cost()`。本阶段没有 Nav2 Action 客户端、ROS 运行、bookstore 仿真、
探索器修改或风险驱动排序。

## 新增接口

- `tag_ch2_planner_query_contract.hpp/.cpp`
  - `build_planner_query_request()`：按 `(source_node_id,target_node_id)` 从冻结关系表查询，拒绝
    自环、未知关系和外部端点冒充。
  - `adapt_planner_execution_result()`：把已完成的合成规划响应适配为统一路径代价；无 ROS 通信。
  - 明确 `SUCCESS`、`INVALID_REQUEST`、`INVALID_ENDPOINT`、`NO_VALID_PATH`、`TIMEOUT`、
    `SERVER_UNAVAILABLE`、`PLANNER_FAILURE`、`CANCELED`、`INVALID_RESULT`、`STALE` 状态。
    B3.1 不产生 `STALE`，该状态保留给 B3.3 currency 检查。
- `test_tag_ch2_planner_query_contract.cpp`：专项合成测试。

请求固定为 `/compute_path_to_pose`、`planner_id=GridBased`、`use_start=true` 的契约数据；B3.2
必须重新在实际 ROS graph 核对这些运行值并使用发送时刻的 ROS 时钟写 `PoseStamped` header。

## 端点、航向与版本身份

机器人节点 `v0` 取冻结机器人位置/实际 yaw；前沿节点取候选池的规范化代表位置。不会重新使用
centroid 或 `start_world_point`。非重合关系采用 `atan2(dy, dx)`：`e0j` 保留机器人起始 yaw、
终点采用方向 yaw，`eij` 两端均采用方向 yaw。重合时 `e0j` 两端为机器人 yaw，`eij` 两端为
0 rad。

请求持有 `shared_ptr<const JointDecisionSnapshot>`，并携带 joint/candidate-pool/map snapshot ID、
epoch、occupancy/cost content version、session/batch、source revision、参数指纹、local parameter
version 与关系节点 ID。不同批次或版本的关系不会共享请求身份。

## 统一代价和失败隔离

仅接受 `EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED`，目标信息收益严格取目标候选 `j` 的
`frontier_size`。成功时保存请求端点、实际路径端点、折线长度、端点偏差、调整后长度、启发式
代价、精化代价和 `lower_bound_verified`。端点补偿仅是论文定义的几何计价，未被当作可通行段。

只有规划器报告成功、frame 一致、路径有限、非重合请求存在非退化 polyline、统一代价有限且下界
验证通过时才产生 `refined_cost`。空路径、非有限点、frame 不一致、非重合单点/零长度路径均为
`INVALID_RESULT`；超时、取消、服务器不可用和其他失败均不推断为不可达，也不携带精化代价。
重合请求允许一个与冻结位置在 epsilon 内一致的有限路径点。

## SYNTHETIC_TEST

在临时 ROS 2 Jazzy 构建容器中构建 `tag_ch2_path_refinement` 与 `tag_ch2_ros_adapter`，执行：

```bash
ctest --test-dir /tmp/tag_ch2_alg_ws/build/tag_ch2_ros_adapter \
  -R 'test_tag_ch2_(planner_query_contract|map_snapshot|joint_snapshot)' --output-on-failure
ctest --test-dir /tmp/tag_ch2_alg_ws/build/tag_ch2_path_refinement \
  -R 'test_tag_ch2_(cost_model|candidate_contract)' --output-on-failure
```

专项测试覆盖 `e0j`/`eij`/反向/重合 yaw、冻结关系查找、绕行与端点偏差、目标收益、下界、空/
非有限/frame 错误/单点路径、全部传输失败状态及跨批次冻结身份。受影响回归均通过。

## NOT_VERIFIED 与下一步

本阶段的规划契约允许独立的路径代价诊断，但不会改变 B2 的严格地图关联边界；OI-02 仍为 OPEN，
不得据此生成 `decision_risk_score`。B3.2 仅负责真实 Nav2 Action 适配与运行接口核对；B3.3 才能
在实际查询前后调用 `check_joint_snapshot_currency()` 并隔离过期结果。最终派发端点仍由 OI-06 的
真实集成验证覆盖。
