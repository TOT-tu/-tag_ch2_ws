# TAG_CH2-B3-CLOSEOUT-2 报告

## 结论

本阶段完成真实 bookstore 动态地图诊断，未修改任何 currency、STALE、统一代价、查询生命周期或地图版本规则。
诊断源码提交为 `2b18a3ede8c35f8645b2d588f54580faa83892a9`，从该提交重建的查询二进制 SHA-256 为
`be6841a6e3c7ce3acd4b5d52798ecfb47d30974db06ccaa0ee403ee3272c414d`。

动态组获得 3 个独立正式候选批次；每批实际提交 1 条查询后均因严格版本检查变为 `STALE`，没有同一冻结快照下的两条
`CURRENT` 精化。三次查询窗口均观察到 occupancy 内容变化；其中一次同时观察到 raw Costmap 变化。立即 Stop 后无法继续取得
合法正式候选，因此稳定条件对照标记为 `CONTROLLED_STABLE_COMPARISON_NOT_AVAILABLE`，没有用无效输入冒充静态地图实验。

这支持以下运行诊断：在当前动态 bookstore 条件和严格版本门控下，规划结果通常在一次查询窗口内失去当前资格；但样本不能证明
occupancy 是路径代价变化的唯一原因，也不能据此放宽版本判据或建立局部失效规则。该问题交由 D0 讨论。

## 代码与证据修改

新增/修改：

- `src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_query_diagnostics.hpp`
- `src/tag_ch2_ros_adapter/src/tag_ch2_query_diagnostics.cpp`
- `src/tag_ch2_ros_adapter/src/tag_ch2_single_edge_query.cpp`
- `src/tag_ch2_ros_adapter/launch/tag_ch2_bounded_edge_query.launch.py`
- `src/tag_ch2_ros_adapter/test/test_tag_ch2_query_diagnostics.cpp`
- `src/tag_ch2_ros_adapter/CMakeLists.txt`
- `TAG_CH2_B3_CLOSEOUT_2_EVIDENCE/` 下 4 个小型 CSV/JSON 证据文件
- `TAG_CH2_OPEN_ISSUES.md`

诊断逻辑复用 `MapSnapshotStore` 的 receive/content version。只有 store 的 content version 增加时才生成事件；相同内容的新消息不生成
内容变化事件。事件记录墙钟单调时间、ROS 时间、header 时间、epoch、接收/内容版本、变化栅格数、比例和包围盒。查询记录保存提交和
终态墙钟边界，并按 `[submit, terminal]` 关联事件；若地图几何发生变化，不进行索引空间比较。走廊重叠统计仅作诊断，不参与 currency。

`local_parameter_version` 与其他 64 位身份在新增 JSON 中按十进制字符串保存；FNV-1a 算法和内部 `uint64_t` 身份未修改。

## 实验环境与版本

- Docker：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- ROS：Jazzy；`nav2_msgs` `1.3.13`
- planner Action：`/compute_path_to_pose`
- planner：`GridBased`，`planner_server` active
- 探索器 revision：`43c2d60b926190d615670d38f7d765124f42b037`
- 查询二进制：`be6841a6e3c7ce3acd4b5d52798ecfb47d30974db06ccaa0ee403ee3272c414d`
- 探索器二进制：`7f1fea49ba880948b80e1c90b87e2493d3635e129b9329c4671828b952ef1a5b`
- 冻结诊断配置：`w_d=1.0, r_s=0.5, gamma=0.5`，走廊半宽 `0.5`，本地参数版本字符串
  `11561791086751714418`

三次动态运行都使用同一运行 session，但使用不同 `run_id` 和不同正式 `batch_id`（4、6、11）。由于每次独立节点启动都会从
`joint_snapshot_id=1`开始，统计同时使用 `run_id + session_id + batch_id + map_epoch + content versions + local_parameter_version`，
没有按 snapshot ID 跨运行合并。

## 动态组结果

证据文件：[`BATCH_SUMMARY.csv`](TAG_CH2_B3_CLOSEOUT_2_EVIDENCE/BATCH_SUMMARY.csv)、
[`QUERY_WINDOWS.csv`](TAG_CH2_B3_CLOSEOUT_2_EVIDENCE/QUERY_WINDOWS.csv)、
[`MAP_UPDATE_EVENTS.csv`](TAG_CH2_B3_CLOSEOUT_2_EVIDENCE/MAP_UPDATE_EVENTS.csv)。

| 批次 | batch_id | 提交 | Nav2成功 | 当前精化 | STALE | 终止原因 |
|---|---:|---:|---:|---:|---:|---|
| dynamic-1 | 4 | 1 | 0 | 0 | 1 | POST_QUERY_SNAPSHOT_STALE |
| dynamic-2 | 6 | 1 | 0 | 0 | 1 | POST_QUERY_SNAPSHOT_STALE |
| dynamic-3 | 11 | 1 | 0 | 0 | 1 | POST_QUERY_SNAPSHOT_STALE |

Q1：3 个正式候选批次，每批提交 1 条查询，共 3 条。

Q2：没有出现同一冻结快照连续两条 `CURRENT` 有效精化；`max_b refined_current=0`。

查询窗口具体结果：

- dynamic-1：occupancy 2 个事件、Costmap 1 个事件，变化事件 ID `4;5;6`，post currency 为
  `OCCUPANCY_CONTENT_CHANGED`。
- dynamic-2：occupancy 2 个、Costmap 1 个，事件 ID `14;15;16`，post currency 为
  `OCCUPANCY_CONTENT_CHANGED`；走廊内变化计数分别为 occupancy 128、Costmap 348。
- dynamic-3：occupancy 1 个、Costmap 0 个，事件 ID `6`，occupancy 走廊内变化 1 个、走廊外 62 个。

因此，实际窗口更新率为：occupancy `3/3=1.0`，raw Costmap `1/3≈0.3333`；实际提交查询的 STALE 比例为 `3/3=1.0`。
三个查询均在 Nav2 成功返回后保留诊断路径代价，但不产生当前有效精化代价。

## 地图内容更新时间与变化范围

Q3：内容变化事件的墙钟间隔来自事件接收 `steady_time_ns`，不使用 header 时间。各运行的非初始事件间隔为：

- dynamic-1：occupancy 1.399844 s、0.003550 s；Costmap 0.819117 s。
- dynamic-2：occupancy 中位数约 0.453099 s（最小 0.006650 s，最大 0.972012 s）；Costmap 中位数约 1.001904 s
  （最小 0.715847 s，最大 1.027266 s）。
- dynamic-3：occupancy 中位数 0.571774 s（最小 0.513478 s，最大 0.631932 s）；Costmap 0.531292 s。

初始内容建立事件单独保留在 CSV 中，不被误解为运行中更新频率。样本量小，未进行显著性检验。

Q4：查询窗口更新率为 occupancy 100%、Costmap 33.33%；STALE 率为 100%。这只是本次 3 个查询窗口的描述统计。

Q5：三个 post currency 均明确为 `OCCUPANCY_CONTENT_CHANGED`，所以严格失效判据首先观察到的是 occupancy 内容版本变化。dynamic-2
窗口中还发生了 Costmap 变化，但不能从该样本断言 Costmap 对规划代价没有影响。

Q6：dynamic-2 的变化范围可进行同几何栅格比较：occupancy 变化 344 个，其中走廊内 128、走廊外 216；Costmap 变化 2965 个，
其中走廊内 348、走廊外 2617。dynamic-3 occupancy 变化 63 个，其中走廊内 1、走廊外 62。dynamic-1 的窗口事件包含几何变化，
因此按照契约不计算索引空间重叠；包围盒及 `geometry_changed=1` 已保留。走廊外变化不等于规划路径不受影响，本阶段没有据此改变失效判据。

## 稳定条件对照

动态组完成后使用正式立即 Stop，响应为 `accepted=true, scheduled=false`。随后启动 `stable-1` 查询节点；探索器停止后正式候选流
无法提供满足当前准备契约的批次，节点在有界准备时间后以
`PREPARATION_TIMEOUT: waiting for a valid formal candidate batch` 结束，提交数为 0。

Q7：稳定组无法构造可比较的真实正式候选与双地图输入，标记为
`CONTROLLED_STABLE_COMPARISON_NOT_AVAILABLE`。不能据此声称静止机器人会改善连续查询能力。

## 诊断结论与边界

Q8：在当前动态条件下，严格版本判据确实限制了连续在线精化的可见数量：3/3 查询窗口跨越 occupancy 版本变化，均被隔离为 STALE。
证据来自同一查询程序记录的提交/终态墙钟、MapSnapshotStore content version 和 post currency；不是根据消息接收频率推测。
但仍未证明 occupancy 是唯一规划路径变化来源，也未证明放宽判据或局部失效会安全。严格地图同源 OI-02 仍 OPEN，Nav2 内部 costmap 冻结也
仍为 `NOT_VERIFIED`。

本阶段未启动 NavigateToPose 查询，不修改探索器或目标派发；立即 Stop 后没有继续运行第二个探索器。大型原始日志、地图和临时 Docker
证据保留在本地临时目录，未提交 GitHub。

## 测试

### SYNTHETIC_TEST

从源码提交 `2b18a3ede8c35f8645b2d588f54580faa83892a9` 重建后运行：

```bash
ctest --test-dir build/tag_ch2_b3_closeout_2/tag_ch2_ros_adapter \
  -R 'test_tag_ch2_(query_diagnostics|map_snapshot|joint_snapshot|planner_query_contract)' \
  --output-on-failure
ctest --test-dir build/tag_ch2_b3_closeout_2/tag_ch2_path_refinement \
  -R test_tag_ch2_cost_model --output-on-failure
```

结果：ROS 适配 4/4、统一代价 1/1 全部通过。新增诊断测试覆盖内容变化、无变化、几何变化不作索引比较，以及
`11561791086751714418` 的 JSON 字符串无损恢复。构建仅保留既有测试告警。

### REAL_ROS_VERIFIED

动态组三个正式批次、地图事件、查询窗口、失败终态和停止后稳定组准备失败均来自同一次 bookstore 容器运行的实际消息流。
完整运行日志和 benchmark 输出保留在本地临时证据目录；提交的小型 CSV/JSON 摘要可复核上述统计。

## 台账更新

- OI-09 继续 `OPEN`：已完成 3 个动态正式批次，但没有同冻结快照下两条当前有效精化；稳定对照不可用；后续交由 D0 决定是否需要固定地图回放或其他实验设计。
- OI-02 保持 `OPEN`：地图更新统计不等于严格来源认证。
- OI-04 保持 `RESOLVED`；OI-05、OI-08 保持 `OPEN`。

阶段完成后停止，不进入 D0、D-Fix、C、D 或 E。
