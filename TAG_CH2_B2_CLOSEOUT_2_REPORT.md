# TAG_CH2-B2-CLOSEOUT-2：真实联合验证报告

## 结论

阶段完成：在同一次 bookstore 仿真中，以只读节点接收正式候选、`/map` 与
`/global_costmap/costmap_raw`，构建了非空不可变联合快照并计算 A3.3 原始风险诊断。
严格地图内容同源性仍为 **NOT_VERIFIED**；没有生成任何可用于决策的
`decision_risk_score`。本阶段没有调用 Nav2 规划 Action，也没有发布导航目标。

## 修改文件

- `src/tag_ch2_ros_adapter/src/tag_ch2_joint_snapshot_validator.cpp`：新增只读联合验证节点。
- `src/tag_ch2_ros_adapter/launch/tag_ch2_joint_snapshot_validator.launch.py`：参数化启动入口。
- `src/tag_ch2_ros_adapter/CMakeLists.txt`：安装验证可执行文件。
- `TAG_CH2_B2_CLOSEOUT_2_EVIDENCE/`：本次真实运行的小型 JSON、CSV 与控制响应。
- `TAG_CH2_OPEN_ISSUES.md`：更新 OI-01、OI-02、OI-03、OI-07。

节点仅创建三个订阅者和一个本地 wall timer；不包含 publisher、service/action client 或探索器
控制接口。它复用 `MapSnapshotStore`、`FrontierBatchStore`、`adapt_frontier_batch()`、
`build_joint_decision_snapshot()` 与 `check_joint_snapshot_currency()`。候选或地图尚未满足
契约时记录拒绝原因并有界重试；未更改 2 s 地图/候选时间上限。

## REAL_ROS_VERIFIED

环境为 Docker 镜像 `autonomous-exploration-benchmark:jazzy-harmonic`
(`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`) 内的 bookstore。
首次未挂载 X11 socket 的启动因 Qt 无法连接显示而失败，日志仅保留在本地；随后按 benchmark
的 X11 挂载方式重新启动，Nav2 生命周期进入 active。

开发 overlay 未改写 `/opt/benchmark_ws/install`：

- 探索器实际二进制：`/tmp/tag_ch2_dev_ws/install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_explorer`
- 实际 explorer 二进制 SHA-256：`a5b5d6b3ee078ada5b1dce4fff020da3bdbf38cf2775ceb1cb2ee5c04a7e4d8c`
- 候选启动日志及实际消息均为 revision
  `43c2d60b926190d615670d38f7d765124f42b037`。
- ROS graph 中只有一个 `/frontier_explorer`；其候选发布端是开发 overlay。
- `/map`：`nav_msgs/msg/OccupancyGrid`，Reliable/Transient Local。
- `/global_costmap/costmap_raw`：`nav2_msgs/msg/Costmap`，Reliable/Transient Local，未用重编码的
  `/global_costmap/costmap` 替代。
- `/explore/tag_ch2/frontier_batch`：`frontier_exploration_ros2/msg/TagCh2FrontierBatch`，
  Reliable/Volatile；验证节点使用同一 QoS。

验证节点先启动，随后通过既有 `frontier_exploration_ctl start` 启动探索。38 s 采集期内：

| 项目 | 实际结果 |
|---|---:|
| OccupancyGrid 接收数 | 108 |
| raw Costmap 接收数 | 37 |
| 正式候选批次接收/接受数 | 7 / 7 |
| 地图接收拒绝 | 0 |
| 非空 `VALID_MAP_ASSOCIATION_NOT_VERIFIED` 联合快照 | 32 |
| 时间不匹配拒绝 | 13 |
| 关系风险诊断行 | 4355 |
| `MAP_ASSOCIATION_NOT_VERIFIED` 关系 | 4355 |
| 原始 A3.3 风险特征 `VALID` | 4355 |
| `decision_risk_score` | 全部缺失 |

各快照均验证 `relation_count = m²`：例如 `m=2/4/7/12` 对应 `4/16/49/144` 条关系。
快照 currency 记录到 `CURRENT` 和 `OCCUPANCY_CONTENT_CHANGED`，证明后续地图内容更新不会把旧
快照误报为当前。实际接收的最终占据图/raw Costmap payload FNV-1a 摘要分别为
`12483553008943926980` 与 `9152195533357461032`；这只是接收内容诊断摘要，**不是**严格来源证明。

证据见 [summary](TAG_CH2_B2_CLOSEOUT_2_EVIDENCE/TAG_CH2_B2_CLOSEOUT_2_SUMMARY.json) 和
[relations](TAG_CH2_B2_CLOSEOUT_2_EVIDENCE/TAG_CH2_B2_CLOSEOUT_2_RELATIONS.csv)。完整容器日志保留在
`/tmp/tag_ch2_b2_closeout_2_attempts/`，不纳入 Git。

立即 Stop 使用无 `-t` 的 `frontier_exploration_ctl stop`，响应为
`state=stopping, accepted=true, scheduled=false`；等待后再次调用为
`state=idle, accepted=true, scheduled=false`。Stop 后 12 s 观察窗口中 explorer 日志的
`Sending frontier goal` 总数保持为 13，未出现新的目标派发。这验证了本次正常立即 Stop 路径的
STOP-Fix 部署；不覆盖取消拒绝或 Nav2 服务异常边界。

## SYNTHETIC_TEST

在同一 Jazzy overlay 中构建当前 `tag_ch2_path_refinement` 与 `tag_ch2_ros_adapter` 后执行：

```bash
ctest --test-dir /tmp/tag_ch2_alg_ws/build/tag_ch2_ros_adapter \
  -R 'test_tag_ch2_(map_snapshot|joint_snapshot)' --output-on-failure
```

结果：2/2 通过。该测试验证地图快照、适配、联合快照/货币状态的合成契约；不替代上述真实 ROS 证据。

## NOT_VERIFIED 与后续最小条件

探索器 generation、候选时间、frame 一致和 B2.1 content version 不具有相同语义，不能证明候选
生成状态来自同一份地图内容。因此联合快照按设计保持
`VALID_MAP_ASSOCIATION_NOT_VERIFIED`，原始风险特征仅用于诊断。要获得严格认证，后续需要一个可信的
跨模块内容绑定：候选导出时的不可伪造地图内容标识/版本来源、B2.1 接收端对同一标识的验证，以及
对地图更新与候选批次时序的绑定；本阶段未实现该认证器。

OI-01、OI-02 继续开放；OI-03 因开发 overlay 的正常立即 Stop 已真实验证而关闭；OI-07 仍保留
异常取消、服务异常和进程退出的在线收敛边界。当前具备等待 GPT 审查和再定义可信认证/后续 B3 契约的
条件，但不具备将风险分数送入决策的严格同源条件。
