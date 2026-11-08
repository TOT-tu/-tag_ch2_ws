# TAG_CH2-B3.2 报告

## REAL_ROS_VERIFIED

在 bookstore、ROS2 Jazzy 开发 overlay 中运行 revision `43c2d60b926190d615670d38f7d765124f42b037` 的唯一探索器，算法仓库基于 `4623a0d` 后的未提交 B3.2 源码构建。实际 Action 为 `/compute_path_to_pose`，请求固定 `planner_id=GridBased`、`use_start=true`；未发送 `NavigateToPose`。

| 关系 | 结果 | 请求/路径代价 |
|---|---|---|
| e0j: 0→1 | SUCCESS, error=0 | heuristic 2.86429, refined 3.30942, path 3.29917, lower bound true |
| eij: 1→2 | SUCCESS, error=0 | heuristic 2.58118, refined 2.84643, path 2.81107, lower bound true |

两次结果均来自正式候选、`/map`、`/global_costmap/costmap_raw` 构成的同次联合快照；完整冻结端点、yaw、版本、路径端点、耗时及代价见 `TAG_CH2_B3_2_EVIDENCE/`。两次均满足 `hat C <= C^p`。Nav2 `planning_time` 返回 0，客户端墙钟耗时已单独记录。查询期间地图内容可能更新；本阶段未声称 Nav2 内部地图被冻结，也未做 B3.3 currency 认证。

## SYNTHETIC_TEST

`test_tag_ch2_map_snapshot`、`test_tag_ch2_joint_snapshot`、`test_tag_ch2_planner_query_contract`：3/3 通过。专项覆盖 203—206 INVALID_ENDPOINT、207 TIMEOUT、208 NO_VALID_PATH、一般中止/拒绝、非零错误码成功矛盾和失败结果不产生 refined cost。

## NOT_VERIFIED

严格地图同源性 OI-02 仍 OPEN；最终派发端点一致性 OI-06 仍 OPEN。B3.3 必须实现查询前后 currency 检查、迟到结果隔离的完整回归和多边预算；本阶段仅允许单在途查询。
