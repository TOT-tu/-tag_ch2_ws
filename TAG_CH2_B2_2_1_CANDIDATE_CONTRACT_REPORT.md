# TAG_CH2-B2.2.1 候选前沿契约、确定性候选池与访问关系报告

## 1. 验收结论与证据边界

结论：B2.2.1 的纯 C++ 候选数据契约、代表位置规范化、统一代价 top-M、冻结快照及有向访问关系已经实现并通过普通回归和 ASan/UBSan。现阶段具备进入 B2.2.2 真实探索器适配开发的条件，但尚未完成真实候选运行接入、Nav2 可达性验证、最终派发端点绑定或候选与 B2.1 地图快照的严格同源证明。

本报告使用以下证据标签：

- `STATIC_REVIEW`：读取实际探索器或算法源码得到的结论。
- `SYNTHETIC_TEST`：本阶段纯 C++ 合成输入单元测试得到的结论。
- `REAL_ROS_VERIFIED`：真实 ROS2 运行验证；本阶段没有此类证据。
- `NOT_VERIFIED`：接口已保留，但仍需后续运行时验证或绑定。

仓库基准：

- 算法仓库执行前为 `main@52595b1941e5e9709bf922966b9059fd6c6999f6`。
- 探索器只读仓库为 `tag-ch2-dev@f03ff48bf96da70e3032872f759e01c7d506e3f1`；本阶段未修改。

## 2. 实际探索器接口核查（STATIC_REVIEW）

### 2.1 候选字段与位置语义

`include/frontier_exploration_ros2/frontier_types.hpp` 中的 `FrontierCandidate` 实际包含：

- `centroid`、`center_point`；
- `center_cell`、`start_cell`、`start_world_point`；
- 可选 `goal_point`；
- `size`；
- 可选 `visible_reveal_bounds`、`robot_center_distance_m`。

它没有天然的跨周期永久候选 ID。`FrontierSnapshot` 保存候选序列、量化签名、`map_generation`、`decision_map_generation`、全局/局部 costmap generation、机器人地图栅格和最小目标距离。

`src/frontier_policy.cpp` 中原 `frontier_position()` 的规则是 `goal_point.value_or(center_point)`，`frontier_reference_point()` 返回 `centroid`。本模块在有效输入上保持相同优先级，但增加了原函数没有提供的有限性、frame 和旋转地图覆盖检查；存在但无效的 goal 可明确回退到有效 center，并记录 `CENTER_FALLBACK` 及 goal 的失败原因。这一安全回退不能描述为原探索器已有行为。

`src/frontier_search.cpp` 中 goal 来自前沿栅格周围“自由且未被全局代价阻塞”的邻接栅格，优先满足最小机器人距离且最接近 centroid 的点，否则使用任意合格点；完全找不到合格邻接点时，该前沿不形成候选。该检查仍不等价于 Nav2 对任意有向访问关系的路径可行性。

### 2.2 抑制、escape 与原 MRTSP

`src/frontier_explorer_core_dispatch.cpp` 的正常流程先取得 `FrontierSnapshot`，再调用 `filter_frontiers_for_suppression()`；正常 B2.2 输入因此必须由适配层明确证明已经完成该阶段。抑制未启用或尚未激活时，`src/frontier_explorer_core_suppression.cpp` 会原样返回候选，这仍属于已执行过明确策略分支，不应由 B2.2.1 猜测。

正常候选为空且 escape 条件满足时，探索器以最小距离 0 重新提取、重新过滤并设置 escape 模式。B2.2.1 对 `ESCAPE` 明确返回 `ESCAPE_MODE_REJECTED`，不会静默混入正常候选池；抑制证据为 `NOT_VERIFIED` 时返回 `SUPPRESSION_NOT_VERIFIED`。

原 MRTSP 在 `src/mrtsp_solver.cpp` 中使用 `compute_mrtsp_start_cost()` 裁剪，并采用浮点 tie epsilon、前沿规模和提取顺序破同分。`src/mrtsp_ordering.cpp` 的起点代价还包含 `start_world_point` 路径项，以及平移/航向运动时间项。它与论文新统一代价不同，本实现完全未复用该函数，也未把 `start_world_point` 当作机器人当前位置。

### 2.3 实际派发和地图来源差异

`build_dispatch_goal_pose()` 在候选点距机器人过近时，可能搜索另一个自由且满足距离/代价约束的地图栅格作为实际派发点；`send_frontier_goal()` 还可能在派发前跳过已阻塞候选。因此冻结的候选代表位置不一定自动等于最终 NavigateToPose 端点，B2.2.2/B3 必须检测这一变化并使相应访问代价失效或重新绑定。

`get_frontier_snapshot()` 使用 `decision_map` 做前沿搜索。该图由探索器的 decision-map 构建流程生成，可包含滤波、膨胀等优化，不等同于 B2.1 保存的原始 OccupancyGrid 快照。相同 frame、尺寸或相近时间不足以证明同源；严格联合快照仍属于 B2.2.3。

## 3. 新增纯 C++ 数据契约

新增 `tag_ch2_candidate_contract.hpp/.cpp`，不包含探索器头文件，也不引入 ROS 消息类型。`CandidateInput` 保存：

- 当前输入列表的 `source_index`；
- 可选上游 `source_id`，缺失时保持 `nullopt`，不伪造身份；
- centroid、center、可选 goal、前沿栅格数；
- frame、来源类型、处理模式、抑制状态；
- 可获得的候选集/地图 generation/costmap generation/时间戳元数据。

三类编号的含义严格分开：

1. `source_index`：当前上游输入列表内的来源位置/映射，只在该输入集合中有意义；
2. `source_id`：上游明确提供时才存在，本模块不宣称它跨周期稳定；
3. `candidate_id` / `source_node_id` / `target_node_id`：冻结快照内的 `v1..vm` 和 `v0`，与上游 `source_id` 无关。

身份状态区分无候选、全部来源 ID 唯一、来源 ID 缺失及来源 ID 重复。来源版本状态区分 `PRESENT_AND_CONSISTENT` 与 `VERSION_METADATA_MISSING`；候选与 batch 中同时存在但冲突的版本字段会被拒绝。

## 4. 代表位置、拒绝条件与机器人起点

位置验证复用 `GridGeometry` 和 `continuous_corridor_status(point, point, 0)`，因此使用完整世界/局部旋转变换及 A2.1-Fix 的边界数值规则。

选择顺序为：

1. goal 坐标有限、frame 明确且匹配、位于地图闭覆盖范围内：使用 goal，标记 `GOAL_POINT`；
2. goal 缺失或无效而 center 有效：使用 center，标记 `CENTER_FALLBACK`，同时保存原始 goal 和具体失败状态；
3. 两者均无效：拒绝并保存诊断。

非有限 centroid、非正 frontier size、空白显式 source ID、非有限评分也会被拒绝。地图内合法点仅标记 `POSITION_VALID_PATH_NOT_VERIFIED`，不宣称 Nav2 可达。

机器人 `v0` 从显式输入深复制 x、y、yaw、frame、时间戳、来源和可选版本。坐标、yaw、frame、地图覆盖和时间戳均校验；规划请求的起止航向策略保留为 `NOT_DETERMINED`，留到 B3。

## 5. 统一代价 top-M 与确定性排序

每个有效候选直接调用：

```text
d_0i = euclidean_distance(frozen_robot, representative_position)
C_0i = transform_path_length(d_0i, frontier_size, UnifiedCostConfig)
```

没有构造虚假规划路径，没有调用 `compute_unified_edge_cost()`，也没有调用探索器旧 `compute_mrtsp_start_cost()`。完整 `UnifiedCostConfig` 和 `M_max` 被复制进快照；所有 double 配置必须有限且非负，endpoint policy 必须是已定义枚举，评分必须有限。

严格弱序依次使用：

1. 有限统一启发式代价的精确升序比较；
2. 有 source ID 的候选优先，随后按 source ID；
3. 只由有限、已验证字段组成的代表位置/centroid/规模/位置状态几何键；
4. 来源类型；
5. `source_index`。

比较器不使用 epsilon。无效 goal/center 的 NaN 不进入排序键。排序后取 `min(M_max, valid_count)` 并分配连续 `candidate_id=1..m`；位置相同但来源不同的候选不会合并。若后续 exact-K 的 `K>m`，仍由规划阶段处理，本模块不修改 K。

## 6. 有向关系与不可变快照

关系集合包括：

- `v0 -> vj`，共 m 条；
- `vi -> vj, i != j`，共 `m(m-1)` 条；
- 总计 `m²`，不含自环和返回 v0 的边。

关系端点从已冻结 pool 位置复制，保存快照 ID、参数版本、地图关联和来源 trace。两个方向均保留，但本模块没有假定后续 Nav2 路径代价方向对称。

`CandidatePoolSnapshot` 使用私有构造器、私有 `const` 数据成员、深复制容器和 `shared_ptr<const CandidatePoolSnapshot>` 返回。公开 getter 只返回值或 const 引用；调用方后续修改候选数组、机器人输入、参数或地图关联对象均不会改变旧快照。

## 7. 与 B2.1 地图快照的关联范围

`MapSnapshotAssociation` 保存状态、map snapshot ID、占据/代价内容版本、epoch、frame 和证据文本：

- `VERIFIED`：必须同时提供所有版本、匹配 frame 和非空明确证据；
- `NOT_VERIFIED`：允许构建，但原样保留，不能被解释为严格同源；
- `MISMATCH`：保留诊断快照并返回 `SOURCE_ASSOCIATION_MISMATCH`，不能进入正常计算链。

这些字段只是 B2.2.3 所需的数据契约。本阶段没有修改 B2.1 `MapSnapshotStore`，也没有仅凭尺寸/frame/时间接近伪造 `VERIFIED`。

## 8. 测试结果（SYNTHETIC_TEST）

新增测试覆盖任务列出的 40 类要求：goal/center 规范化、旋转地图、frame、导航状态边界、统一评分、top-M、稳定/缺失/重复来源 ID、严格排序、非法输入、零代价、`m=12 -> 144` 条关系、端点与 trace、深复制不可变性、地图/来源版本状态、escape 和抑制状态。

固定种子 `0xB221C0DE` 的 1000 组随机案例使用独立公式和独立参考排序核对：

- top-M 身份与顺序；
- 连续 candidate ID；
- `m²` 关系数量；
- 无自环、无返回 v0；
- 来源映射；
- 冻结端点一致性。

实际新增测试输出：

```text
test_tag_ch2_candidate_contract: PASS (40 deterministic requirements, 1000 randomized reference cases)
```

没有出现随机差异或待保存的失败复现输入。

普通构建命令：

```bash
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_b2_2_1 \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTING=ON
cmake --build build/tag_ch2_b2_2_1 -j2
ctest --test-dir build/tag_ch2_b2_2_1 --output-on-failure
```

结果：11/11 通过，0 失败；最终重跑总测试时间 1.14 s。包含原有 cost model、competition、refinement、geometry、grid geometry、fast corridor、occupancy/cost/risk features、integration，以及新增 candidate contract。

Sanitizer 命令：

```bash
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_b2_2_1_sanitize \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build build/tag_ch2_b2_2_1_sanitize -j2
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
ctest --test-dir build/tag_ch2_b2_2_1_sanitize --output-on-failure
```

结果：11/11 通过，0 失败；最终重跑总测试时间 25.68 s；无 ASan、UBSan 或 LeakSanitizer 报告。编译器为 GCC 11.4.0，CMake 3.22.1。

## 9. 文件变更

- `src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_candidate_contract.hpp`：纯 C++ 输入、状态、冻结快照与关系数据契约。
- `src/tag_ch2_path_refinement/src/tag_ch2_candidate_contract.cpp`：验证、规范化、统一评分、严格排序、top-M、关系和深复制构建。
- `src/tag_ch2_path_refinement/test/test_tag_ch2_candidate_contract.cpp`：40 类定向要求和 1000 组独立随机参考测试。
- `src/tag_ch2_path_refinement/CMakeLists.txt`：把实现加入核心库并注册新测试。
- `TAG_CH2_B2_2_1_CANDIDATE_CONTRACT_REPORT.md`：本报告。

A1—A4、B2.1、统一代价函数、DP、查询排序、探索器源码、Nav2、SLAM Toolbox 和 Docker 均未修改。

## 10. B2.2.2 必须验证的真实行为

以下均为 `NOT_VERIFIED`，不得由本阶段合成测试外推为真实 ROS 结论：

1. 在探索器正常流程的 suppression 过滤之后提取候选，并显式携带 normal/escape 状态；
2. 把无永久 ID 的事实保留为缺失 source ID，同时建立每轮准确 source index 映射；
3. 提供当前 global frame、真实冻结机器人 TF 位姿及时间/来源版本；
4. 转换 centroid、center、goal、size 和各 generation，确认其与静态审查一致；
5. 观察 `build_dispatch_goal_pose()` 的目标调整和 blocked-goal skip，保证最终派发端点变化会触发重新验证；
6. 证明适配层没有使用 `start_world_point` 代替机器人位姿，也没有回退到旧 MRTSP 裁剪；
7. 通过真实候选日志验证确定性 top-M 和来源 trace，不启动本阶段禁止的规划查询或控制接管。

B2.2.3 仍需负责候选来源 generation 与 B2.1 原始双地图内容版本的联合快照/过期判断。B3 仍需定义各有向关系的起止 yaw、PoseStamped、ComputePathToPose 可达性和最终端点一致性。

## 11. 最终阶段判断

- `STATIC_REVIEW`：完成；确认现有字段、目标回退、抑制/escape、旧 MRTSP、decision map 和派发调整行为。
- `SYNTHETIC_TEST`：完成；定向与 1000 组随机测试全部通过。
- `REAL_ROS_VERIFIED`：本任务按边界未执行。
- `NOT_VERIFIED`：真实探索器候选适配、候选—B2.1 严格同源、Nav2 可达性、最终派发端点和航向策略。

因此 B2.2.1 通过纯 C++ 阶段验收，并具备进入 B2.2.2 的条件；没有自动开始 B2.2.2、B2.2.3、B3 或在线探索。
