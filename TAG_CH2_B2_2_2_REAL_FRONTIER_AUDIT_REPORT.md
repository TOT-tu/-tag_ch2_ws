# TAG_CH2-B2.2.2 真实前沿候选只读获取、接口适配与运行验证报告

## 1. 结论

任务状态：`COMPLETED_WITH_EXPECTED_SOURCE_LIMITATION`。

本阶段在真实 bookstore ROS2 Jazzy 仿真环境中完成了只读验证。独立探针直接复用经审查的探索器 `debug_analyzer.cpp`，取得了完整 `FrontierCandidate` 内部结构，而非从 RViz MarkerArray 反推数据。共采集 3 个观察周期、6 条候选记录；同一冻结输入重复诊断结果一致。探针没有 publisher、service client 或 action client，没有启动主探索器，没有发送 Nav2 目标，也没有触发机器人自主运动。

存在一项预期接口边界：debug analyzer 的候选没有经过主探索器运行时 suppression 流程，也没有与 B2.1 内容版本建立原子绑定。因此候选始终保留 `SuppressionFilterStatus::NOT_VERIFIED`，正式 B2.2.1 候选池正确返回 `SUPPRESSION_NOT_VERIFIED`。这些数据可以用于只读接口审查和 observer-only 诊断，不能宣称为主探索器实际决策候选池。

## 2. 代码基准与保护结果

| 仓库 | 分支 | 执行前 HEAD | 本阶段处理 |
|---|---|---|---|
| `/home/robot/frontier_exploration_ros2` | `tag-ch2-dev` | `f03ff48bf96da70e3032872f759e01c7d506e3f1` | `STATIC_REVIEW`，只读，结束时工作区干净 |
| `/home/robot/tag_ch2_ws` | `main` | `66386c4471060b7fd2e610dd7af8daab1691add1` | 新增可选只读探针、适配契约、测试、证据和本报告 |

探索器 remote 为 `https://github.com/TOT-tu/frontier_exploration_ros2_tagch2.git`，算法工作区 remote 为 `https://github.com/TOT-tu/-tag_ch2_ws.git`。未修改 benchmark、Dockerfile、Nav2、SLAM Toolbox、探索器控制流程、A1—A4、B2.1 或已验收的 B2.2.1 数学行为。

## 3. Docker 与 ROS2 运行环境

证据类型：`REAL_ROS_VERIFIED`。

- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- 临时运行容器：`friendly_golick`，容器 ID 前缀 `a91ad8749409`
- ROS 发行版：Jazzy
- `RMW_IMPLEMENTATION`：未显式设置，使用系统默认值
- `ROS_DOMAIN_ID`：未显式设置，使用默认值
- 编译器：GCC 13.3.0

环境通过 benchmark 已验证的启动入口启动，设置 `BENCHMARK_DOCKER_SKIP_BUILD=1`，未重建镜像。未点击 Start、End、Return Start 或 Map Reset。采集结束后，以 SIGINT 正常停止调试观察器和本次启动的容器，未删除持久开发数据。

运行时存在 `/map`、regular/raw global/local costmap、TF 和 Nav2 服务。关键话题类型为：

| 话题 | 类型 | 本阶段用途 |
|---|---|---|
| `/map` | `nav_msgs/msg/OccupancyGrid` | 前沿提取、地图几何验证 |
| `/global_costmap/costmap` | `nav_msgs/msg/OccupancyGrid` | 原 debug analyzer 输入 |
| `/local_costmap/costmap` | `nav_msgs/msg/OccupancyGrid` | 可选局部阻塞分析输入 |
| `/global_costmap/costmap_raw` | `nav2_msgs/msg/Costmap` | B2.1/A3 风险链路；本探针不替换原 debug 接口 |

`/frontier_explorer` 未运行。`/frontier_debug_observer` 能独立运行，其 `Action Clients:` 为空。探针结束后节点列表中也没有 `tag_ch2_real_frontier_probe`，且实现不创建任何 action client。系统虽然提供 Nav2 action server，本阶段没有请求它们。

## 4. 调试接口静态复核

证据类型：`STATIC_REVIEW`。

### 4.1 独立运行和输入

`frontier_debug.launch.py` 仅启动 `frontier_debug_observer`，可不依赖主探索器独立运行。launch 按 wildcard、`frontier_explorer`、`frontier_debug_observer` 的顺序合并参数。观察器订阅地图、全局 OccupancyGrid costmap 和局部 OccupancyGrid costmap，并读取 `map <- base_footprint` TF；它发布 decision map 和 MarkerArray 可视化，不拥有导航状态，不发送目标。

真实加载的关键参数来源为镜像内已安装探索器的 `config/params.yaml`，与只读开发副本一致：

- `map_topic=/map`
- `costmap_topic=/global_costmap/costmap`
- `local_costmap_topic=/local_costmap/costmap`
- `global_frame=map`，`robot_base_frame=base_footprint`
- `frontier_map_optimization_enabled=true`
- `sigma_s=2.0`，`sigma_r=30.0`，`dilation_kernel_radius_cells=1`
- `occ_threshold=65`，`min_frontier_size_cells=5`
- `frontier_candidate_min_goal_distance_m=0.8`
- `frontier_selection_min_distance=0.8`
- `mrtsp_solver=dp`，`dp_solver_candidate_limit=12`，`dp_planning_horizon=8`
- `frontier_suppression_enabled=false`，`escape_enabled=true`

即使当前参数关闭 suppression，也不能把独立 analyzer 的输出宣称为主探索器等价的“已过滤候选”，因为 analyzer 不携带主探索器 suppression 生命周期、失败记录和候选派发状态。因此适配状态仍为 `NOT_VERIFIED`。

### 4.2 可取得的数据

`FrontierDebugSnapshot` 内含：raw/optimized `FrontierCandidate`、完整候选诊断、MRTSP 顺序、DP 裁剪和顺序、decision-map chunk/重建状态及 active selection mode。`FrontierCandidate` 内含：

- `centroid`
- `center_point` / `center_cell`
- `start_world_point` / `start_cell`
- 可选 `goal_point`
- `size`
- 可选 `visible_reveal_bounds`
- 可选 `robot_center_distance_m`

MarkerArray 只用于可视化，不能提供全部结构字段、稳定 source ID、source generation 或候选—地图版本绑定。本阶段通过独立只读程序直接调用 `analyze_frontier_debug_snapshot()` 取得完整 C++ 结构，没有从 marker 伪造字段。

### 4.3 与主探索器的差异

debug analyzer 独立执行前沿提取、decision-map 优化和分析。它不调用 `filter_frontiers_for_suppression()`，也不包含主探索器的 normal/escape 状态机。因此：

- 候选模式记录为 `DEBUG_OBSERVER`；用于 B2.2.1 输入时仅能映射为 normal 诊断输入，不能代表主运行状态。
- suppression 状态为 `NOT_VERIFIED`。
- source ID 保持缺失，不生成跨周期稳定 ID。
- analyzer 不提供 `FrontierSnapshot` 的 map/decision/costmap generation，source generation 保持缺失。
- observation timestamp 来自实际 ROS clock，但不被冒充为 map generation。

## 5. 新增只读探针与接口适配

### 5.1 设计

`tag_ch2_real_frontier_probe` 是可选构建目标，默认 `TAG_CH2_BUILD_REAL_FRONTIER_PROBE=OFF`。启用时必须显式提供经审查的探索器源码路径；CMake 直接编译原探索器的 `src/debug/debug_analyzer.cpp` 并链接其已安装 core target。未复制或重写第二套前沿提取算法。

探针仅执行：

1. 订阅原调试分析所需的三个 OccupancyGrid 话题；
2. 读取 `map <- base_footprint` TF；
3. 调用原 `analyze_frontier_debug_snapshot()`；
4. 使用 B2.1 地图适配器验证地图消息和几何；
5. 将原 `FrontierCandidate` 无损映射为 B2.2.1 `CandidateInput`；
6. 计算明确标记为 `OBSERVER_ONLY_DIAGNOSTIC` 的现有统一代价；
7. 调用正式 `build_candidate_pool_snapshot()` 验证安全拒绝；
8. 输出小型 CSV/JSON。

程序不创建 publisher、service client、action client，不调用导航或探索器控制接口。

### 5.2 B2.2.1 映射规则

| 原字段/来源 | B2.2.1 字段 | 规则 |
|---|---|---|
| 当前快照顺序 | `source_index` | 原样使用当前观察周期索引 |
| 无稳定身份 | `source_id` | `nullopt`，不伪造 |
| `centroid` | `centroid` | 原样复制 |
| `center_point` | `center_point` | 原样复制 |
| `goal_point` | `goal_point` | 保留有/无状态和坐标 |
| `size` | `frontier_size` | 原样复制 |
| 实际 map frame | `source_frame_id` | `map` |
| debug observer | `source_kind` | `FRONTIER_EXPLORER`，source label 明确为 debug observer |
| 独立 analyzer | `suppression_status` | 强制 `NOT_VERIFIED` |
| ROS observation time | `source_timestamp_ns` | 记录实测时间，不作为 generation |

代表点验证使用 B2.2.1 相同的完整旋转地图几何边界规则：有效 `goal_point` 优先；缺失或无效时检查 `center_point`；两者都无效则拒绝。位置有效只得到 `POSITION_VALID_PATH_NOT_VERIFIED`，不会提升为导航可达。

正式构建函数必须返回 `SUPPRESSION_NOT_VERIFIED` 且不产生 snapshot；若行为改变，适配器抛出 `logic_error`，避免 observer 数据进入正式候选池。

## 6. 真实 bookstore 观察结果

证据类型：`REAL_ROS_VERIFIED`。机器可读证据：

- `TAG_CH2_B2_2_2_EVIDENCE/TAG_CH2_B2_2_2_REAL_CANDIDATES.csv`
- `TAG_CH2_B2_2_2_EVIDENCE/TAG_CH2_B2_2_2_REAL_SUMMARY.json`

SHA-256：

- CSV：`2dc4b4dda0967c7ad87f84e3c4d1d1c7da95fc6d4b3cd55dc19d1c0b39f6e64d`
- JSON：`13a4fe5014cf18314a519e77eabdd4e4a811bd09c889b251878fcec702a3649c`

CSV 使用 Python `csv.DictReader` 和 JSON parser 复核：6 行、57 列，全部记录列数一致。

### 6.1 地图和机器人状态

- 地图：203 × 138，resolution `0.05000000074505806 m/cell`
- 地图原点：`(-1.2052413801582986, -1.2533624905871252)`，yaw `0`
- frame：`map`
- 首周期机器人 TF：约 `(-0.0456714672, 1.82e-9)`，yaw 约 `-3.99e-8`
- 三周期机器人 XY span：`0.000129845 m`，与静止场景的数值抖动相符

| 周期 | sim time ns | map stamp ns | costmap stamp ns | raw | optimized | decision map output changed |
|---:|---:|---:|---:|---:|---:|---|
| 1 | 706930000000 | 706500000000 | 706240000000 | 1 | 2 | true |
| 2 | 707870000000 | 707700000000 | 707580000000 | 1 | 2 | false |
| 3 | 708870000000 | 708600000000 | 708240000000 | 1 | 2 | false |

地图和 costmap 时间戳在观察期间更新；首周期 decision map 完成构建，后两周期输出复用。没有把不同消息周期伪装成单一 B2.1 联合内容版本。

### 6.2 候选字段和代表点

每周期取得两个完整 optimized `FrontierCandidate`：规模分别为 170 和 5；均有 centroid、center/start world/cell、goal、可见边界和 robot-center distance。典型首周期数据如下：

| source_index | size | centroid | center | goal | start world | center cell | start cell |
|---:|---:|---|---|---|---|---|---|
| 0 | 170 | (2.187700, 1.088990) | (2.269759, 1.271638) | (2.219759, 1.221638) | (1.169759, 1.321638) | (69, 50) | (47, 51) |
| 1 | 5 | (2.579759, -0.148362) | (2.569759, -0.128362) | (2.519759, -0.178362) | (2.519759, -0.128362) | (75, 22) | (74, 22) |

聚合统计：

- 候选记录：6
- `goal_point` 存在：6；缺失：0
- `GOAL_POINT`：6；`CENTER_FALLBACK`：0；`INVALID_POSITION`：0
- frame/non-finite/outside-map 拒绝：均为 0
- source ID：全部缺失，未伪造
- source generation：不可获得
- 正式候选池：3/3 周期均为 `SUPPRESSION_NOT_VERIFIED`
- 同一冻结输入重复诊断：3/3 周期一致

本次真实样本覆盖了 goal 优先路径，没有自然出现 goal 缺失或无效，因此 center fallback/invalid 分支仅由合成单元测试覆盖，不能标记为真实场景命中。

## 7. 代表点与 top-M 验证边界

### 7.1 代表点

- `REAL_ROS_VERIFIED`：真实样本中的 6 个 goal 均通过 frame、有限性和地图范围校验，均选用 `GOAL_POINT`。
- `SYNTHETIC_TEST`：覆盖 goal 缺失、goal 非有限、goal/map 外、center fallback、两点均无效和旋转地图。
- `NOT_VERIFIED`：真实 bookstore 样本未自然覆盖 center fallback 或 invalid 分支。

`start_world_point` 仅作为原候选字段保存，没有当作机器人位置；机器人位置来自 TF。centroid 没有替代可导航代表点。

### 7.2 top-M

原 debug snapshot 包含 MRTSP/DP 分析信息，CSV 中也可记录现有统一代价用于观察。但由于 suppression 和地图绑定未验证，本阶段没有构造正式 top-M，不另写第二套排序算法。所有代价值均为 `OBSERVER_ONLY_DIAGNOSTIC`，不能用于正式决策。

## 8. 最终派发目标规则审查

证据类型：`STATIC_REVIEW` + `SYNTHETIC_TEST`；实际导航派发为 `NOT_RUNTIME_VERIFIED`。

1. `frontier_position()` 返回 `goal_point.value_or(center_point)`。
2. `build_goal_pose()` 直接以代表位置构造 map-frame 目标；距离大于 0.05 m 时航向朝向目标。
3. `build_dispatch_goal_pose()` 在 bypass、最小距离不大于零、地图缺失或代表点已距机器人足够远时直接返回代表位置。
4. 若代表点离机器人过近，它围绕代表点逐环搜索实际地图栅格。替代栅格必须为空闲，且同时距机器人和原代表点至少达到最小距离，并且局部/全局 costmap 未达到阻塞阈值。首个有可用栅格的环内选择距原代表点最近者。
5. 若代表点不能映射到地图或找不到替代点，则回退到原代表位置，不会伪造新目标。
6. `send_frontier_goal()` 在 `goal_skip_on_blocked_goal` 启用时依序跳过阻塞候选；全部阻塞则不派发。
7. escape 模式在正常最小距离过滤没有候选时以 0 距离重新提取，并在派发时 bypass 距离调整；仍经过 suppression 过滤。

探索器既有 `test_preemption_flow` 覆盖了：阻塞候选跳过、近目标调整到 `(7.5, 5.5)`、排除仍离原目标过近的替代点、escape bypass。探索器 7 项 CTest 全部通过。由于本阶段禁止发送导航目标，上述规则没有被标记为真实派发验证。

## 9. 构建与测试

### 9.1 可选探针构建

在 Jazzy 容器临时工作区中执行：

```bash
colcon build \
  --packages-select tag_ch2_path_refinement tag_ch2_ros_adapter \
  --cmake-args -DBUILD_TESTING=ON \
    -DTAG_CH2_BUILD_REAL_FRONTIER_PROBE=ON \
    -DTAG_CH2_FRONTIER_EXPLORATION_SOURCE_DIR=/opt/benchmark_ws/exploration_packages/frontier_exploration_ros2 \
  --event-handlers console_direct+
```

最终构建成功。开发过程中 GCC 13 首次发现 ROS integer parameter 与字面量 `int` 的 `std::max` 类型不匹配；修复为显式 `std::int64_t` 后重新构建通过。未修改算法公式。

### 9.2 CTest 结果

| 测试组 | 结果 | 证据类型 |
|---|---:|---|
| `tag_ch2_path_refinement` | 11/11 通过，10.53 s | `SYNTHETIC_TEST` / 回归 |
| `tag_ch2_ros_adapter` | 2/2 通过，0.01 s | `SYNTHETIC_TEST` / B2.1+B2.2.2 |
| `frontier_exploration_ros2` | 7/7 通过，3.49 s | `SYNTHETIC_TEST` / 只读基准回归 |

新增 `test_tag_ch2_frontier_probe_contract` 验证：原字段映射、source ID 不伪造、goal 优先、center fallback、非有限/地图外拒绝、旋转地图、位置有效不等于路径可达、重复确定性、负时间戳拒绝，以及正式池的 suppression 安全拒绝。

### 9.3 真实探针命令与结果

```bash
ros2 launch tag_ch2_ros_adapter tag_ch2_real_frontier_probe.launch.py \
  explorer_params_file:=/opt/benchmark_ws/install/frontier_exploration_ros2/share/frontier_exploration_ros2/config/params.yaml \
  observation_count:=3 \
  probe_timeout_s:=30.0 \
  output_directory:=/tmp/tag_ch2_b2_2_2_evidence_final
```

结果：`passed=true`，3 个周期，6 条候选，3 次正式 suppression 拒绝，0 个导航 action client。CSV/JSON 的 parse、行列一致性和聚合统计均通过。

## 10. 证据等级汇总

| 结论 | 等级 |
|---|---|
| Jazzy bookstore 的地图、regular costmap、TF 可用 | `REAL_ROS_VERIFIED` |
| debug observer 可独立安全运行并生成候选 | `REAL_ROS_VERIFIED` |
| 可通过原 analyzer 取得完整 `FrontierCandidate` | `REAL_ROS_VERIFIED` |
| 真实 goal 代表点通过 B2.2.1 几何检查 | `REAL_ROS_VERIFIED` |
| 无导航 action client、无主探索器节点 | `REAL_ROS_VERIFIED` |
| goal 缺失/无效时的 fallback 和拒绝 | `SYNTHETIC_TEST` |
| 主探索器派发调整、阻塞跳过、escape 规则 | `STATIC_REVIEW` + `SYNTHETIC_TEST` |
| debug 候选等价于主探索器 suppression 后候选 | `NOT_VERIFIED` |
| candidate 与 B2.1 双地图内容版本原子绑定 | `NOT_VERIFIED` |
| source generation / 跨周期稳定 source ID | `NOT_VERIFIED`，字段保持缺失 |
| 真实 Nav2 派发和路径可达性 | `NOT_RUNTIME_VERIFIED` |

## 11. 新增和修改文件

- `src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_frontier_probe_contract.hpp`
- `src/tag_ch2_ros_adapter/src/tag_ch2_frontier_probe_contract.cpp`
- `src/tag_ch2_ros_adapter/src/tag_ch2_real_frontier_probe.cpp`
- `src/tag_ch2_ros_adapter/test/test_tag_ch2_frontier_probe_contract.cpp`
- `src/tag_ch2_ros_adapter/launch/tag_ch2_real_frontier_probe.launch.py`
- `src/tag_ch2_ros_adapter/CMakeLists.txt`
- `src/tag_ch2_ros_adapter/package.xml`
- `src/tag_ch2_ros_adapter/tag_ch2_adapter_usage.md`
- `TAG_CH2_B2_2_2_EVIDENCE/TAG_CH2_B2_2_2_REAL_CANDIDATES.csv`
- `TAG_CH2_B2_2_2_EVIDENCE/TAG_CH2_B2_2_2_REAL_SUMMARY.json`
- `TAG_CH2_B2_2_2_REAL_FRONTIER_AUDIT_REPORT.md`

核心 A1—A4、B2.1、B2.2.1 文件及探索器仓库未修改。

## 12. 尚未解决的接口问题

1. 主探索器没有只读发布 suppression 后完整候选集合的结构化接口。
2. debug snapshot 不暴露主 `FrontierSnapshot` 的 map/decision/costmap generation。
3. 候选没有跨周期稳定 source ID；本阶段正确地只使用快照内 source index。
4. 候选采集和 B2.1 双地图快照没有同一 epoch/content-version 的原子关联。
5. 实际派发点可能经最小距离和阻塞逻辑调整；当前只读候选接口不报告“最终派发点及调整原因”。
6. normal 与 escape 的真实运行候选来源没有结构化标记。

## 13. B2.2.3 最小接口建议

进入 B2.2.3 前，建议在获得明确授权后为主探索器增加一个最小只读导出边界，而不是复制控制逻辑：

1. 在 suppression 过滤完成、选择前导出不可变候选批次；包含完整 `FrontierCandidate`、snapshot 内 source index、normal/escape、suppression 已确认状态。
2. 携带主探索器已有的 map/decision/costmap/local-costmap generation、robot map cell、提取参数版本、frame 和 ROS timestamp。
3. 同批次携带实际机器人位姿及时间，并与 B2.1 occupancy/raw-costmap content version 和 epoch 建立显式关联；不能把到达时间相近当作原子绑定。
4. 若需要审计最终目标，额外只读记录代表点、派发调整后的点、调整/跳过原因；不改变派发控制。
5. 不强行发明永久 source ID。若上游没有稳定标识，继续使用 `(candidate_snapshot_id, source_index)` 的批次局部身份。
6. 接口必须是观测型，不调用 Nav2、不改变 suppression、escape 或目标选择状态。

## 14. 进入 B2.2.3 的条件判断

具备进入 B2.2.3“最小只读正式候选接口设计与实现”的条件：

- 完整候选结构和 B2.2.1 映射已验证；
- 安全拒绝未确认 suppression 的行为已验证；
- 真实地图、costmap、TF 和参数通路已验证；
- 需要新增的最小接口边界已经明确。

尚不具备把本次 debug 候选直接用于正式在线决策、Nav2 路径查询或探索接管的条件。本阶段到此停止，不开展 B2.2.3、B3、D-Fix 或在线探索。
