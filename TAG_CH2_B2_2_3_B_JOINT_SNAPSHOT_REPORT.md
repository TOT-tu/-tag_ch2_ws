# TAG_CH2-B2.2.3-B 正式候选接入与联合决策快照报告

## 1. 基线与范围

- 算法仓库：`/home/robot/tag_ch2_ws`，执行前 `main` HEAD 为 `9861d51c8b46c09f171269c1139937aa847a5baa`，与任务参考提交一致，工作区干净。
- 探索器仓库：`/home/robot/frontier_exploration_ros2`，执行前 HEAD 为 `d63911d825c30f7c6a74c9b28b2d86f297e6af20`；B2.2.3-A 消息所记录运行源码为 `9e0f97e59d7f6430b7b4f6de70ec4df13d8a746f`。
- 探索器仓库全程只读，未产生修改或提交。本阶段未启动 Gazebo、ROS graph、自主探索或 Nav2 查询，也未接管目标选择。
- Jazzy 验证使用现有镜像 `autonomous-exploration-benchmark:jazzy-harmonic`（镜像 ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`）中的独立构建容器；环境为 ROS 2 Jazzy、GCC 13.3.0、CMake 3.28.3。

## 2. 文件清单

新增：

- `src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_frontier_batch_adapter.hpp`
- `src/tag_ch2_ros_adapter/src/tag_ch2_frontier_batch_adapter.cpp`
- `src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_joint_snapshot.hpp`
- `src/tag_ch2_ros_adapter/src/tag_ch2_joint_snapshot.cpp`
- `src/tag_ch2_ros_adapter/test/test_tag_ch2_joint_snapshot.cpp`
- `TAG_CH2_B2_2_3_B_JOINT_SNAPSHOT_REPORT.md`

局部修改：

- `tag_ch2_candidate_contract.hpp/.cpp`：保存正式批次来源字段和 `pre_suppression_source_index`；补充候选间已知版本冲突检查。
- `test_tag_ch2_candidate_contract.cpp`：增加“批次版本缺失、首候选版本也缺失、后续候选 generation 冲突”反例。
- `tag_ch2_map_snapshot.hpp/.cpp`：拒绝同 epoch 旧 header 覆盖；增加地图内容级 currency 检查。
- `test_tag_ch2_map_snapshot.cpp`：增加占据图与代价图乱序回归，并调整 future-cost 用例以符合“旧消息不可覆盖”新约束。
- `tag_ch2_ros_adapter/CMakeLists.txt`：接入正式消息依赖、新实现和测试目标，并提供可选真实候选 CSV 路径。

未修改 A1—A3.3 的数学公式、统一代价公式、top-M 排序规则、DP、敏感性、路径精化或探索器行为。

## 3. 正式候选消息适配

`adapt_frontier_batch()`直接接收 `frontier_exploration_ros2/msg/TagCh2FrontierBatch`，并生成只读 `AdaptedFrontierBatch`。`FrontierBatchStore`提供适合 ROS subscription callback 调用的接收接口，同一 session 内只接受严格递增的 `batch_id`，拒绝重复/倒序批次且不覆盖当前有效批次。

适配层校验：

- batch schema=2、parameter schema=1；
- `source_kind=MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION`；
- 40 位小写十六进制 revision 且位于调用方审计白名单；
- 非空 session、非零 batch、合法 event/outcome；
- normal 批次必须有 `suppression_filter_executed=true`、前后数量一致；
- `source_index=0..N-1`、`pre_suppression_source_index`唯一且属于 suppression 前范围；
- frame、batch/pose timestamp、平面单位四元数、机器人位姿、四类 generation、非零参数指纹和候选几何。

只有已审计主探索器、normal event、suppression 证据完整的批次会得到 `CONFIRMED_FILTERED`。escape 被保留为 `ESCAPE + NOT_VERIFIED`，随后由 B2.2.1 正常候选池明确拒绝。规范化候选不制造 `source_id`；session、batch、revision、来源字符串、event/outcome、参数指纹和 pre-suppression index 均被保留。适配结果还持有 schema-2 原消息的深拷贝只读证据，因此未被规范化字段也不会丢失，且调用方后续修改原消息不会影响已冻结批次。

## 4. 不可变联合决策快照

`build_joint_decision_snapshot()`绑定以下只读数据：

- B2.1 `MapSnapshot`及 snapshot ID、epoch、两张图的 content version；
- 正式候选 session/batch、来源 revision、四类 generation、参数指纹和冻结机器人位姿/时间；
- 本地统一代价配置及显式 `local_parameter_version`；
- B2.2.1 top-M 候选池和全部 `m²` 有向关系；
- 风险配置、地图关联状态/理由及候选/位姿到双地图的最大时间差；
- 每条关系的原始 A3.3 `RiskFeatureResult`、联合可用状态和可选 decision risk。

12 个候选生成 144 条关系。关系风险直接使用候选池冻结的 source/target endpoint 和同一 `MapSnapshot`中的占据图、原始代价图调用 `compute_corridor_risk()`；未复制或重写 A3.3 公式。

## 5. 来源可信性与地图同源性

两类状态严格分离：

1. 正式候选来源可信性由 schema、source kind、revision 白名单和 suppression 证据确定；
2. 地图内容同源性必须由 snapshot ID、epoch、occupancy/cost content version 和外部内容级证据共同确定。

同 frame、时间接近、探索器 generation 存在均不会自动升级为严格同源。没有内容级绑定证据时，联合快照可构建为 `VALID_MAP_ASSOCIATION_NOT_VERIFIED`，各条本来数值有效的风险标记为 `MAP_ASSOCIATION_NOT_VERIFIED`；原始诊断分数可检查，但 `decision_risk_score`保持缺失，不能被决策层当作有效零风险。

已知 frame、epoch、snapshot/content version、source revision 或时间阈值冲突会被明确拒绝。单元测试中的 `VERIFIED`仅使用人工合成、显式精确绑定的地图证据，不代表真实在线系统已经证明同源。

## 6. 两项版本缺陷修复

### 6.1 B2.1 乱序地图

同 epoch 内先完整解析消息，再比较 header timestamp；严格更旧的消息计入 receive counter，但不覆盖当前记录，也不增加 content version。非法消息仍按原契约使对应当前流失效。simulation clock 回跳仍由 `observe_locked()`或显式 reset 建立新 epoch、清空双流，因此新 epoch 可以从较小时间重新开始，不会与同 epoch 乱序混淆。

### 6.2 B2.2.1 候选间 generation 冲突

候选版本字段会按“已知字段聚合”比较。即使 batch 版本全部缺失、首个候选版本也缺失，后续两个候选只要在同一已知字段上取值不同，就返回 `INCONSISTENT_SOURCE_METADATA`。缺失字段本身不会被伪造成冲突。

## 7. 完整有效性检查

`MapSnapshotStore::currency()`在 epoch 之外继续检查当前双流是否存在以及 occupancy/cost content version 是否变化。`check_joint_snapshot_currency()`进一步检查：

- candidate session、batch；
- source revision及所有来源 generation/timestamp；
- explorer parameter fingerprint；
- local unified-cost/risk parameter version。

测试证明：地图内容变化时 `is_current_epoch()`仍可能为真，但完整 currency 会返回 `OCCUPANCY_CONTENT_CHANGED`或`COST_CONTENT_CHANGED`，因此没有把 epoch 检查误当作完整有效性判断。

## 8. 风险状态传播

- 严格绑定且 A3.3 有效：`VALID`并提供 `decision_risk_score`；真实零分保留为有值的 `0.0`。
- 地图内容未验证：保留原始特征结果，但联合状态为 `MAP_ASSOCIATION_NOT_VERIFIED`，decision risk 缺失。
- 胶囊截断：`TRUNCATED`，无 decision risk。
- 无有效导航代价值：`NO_VALID_COST`，无 risk score且无 decision risk。
- 空走廊沿用 A3.3 的 `EMPTY_CORRIDOR`语义。

缺失、截断和未验证状态均未转换为零。

## 9. 真实候选证据离线验证

读取 B2.2.3-A 原始证据：

`/home/robot/frontier_exploration_ros2/TAG_CH2_B2_2_3_A_EVIDENCE/TAG_CH2_B2_2_3_A_REAL_BATCHES.csv`

结果为同一 session 的两个真实批次，共 27 行：batch 1 为 15 个候选，batch 2 为 12 个候选；每批 `source_index`均从 0 连续，schema、source kind、运行 revision 和参数指纹符合正式来源合同。该项证据分类为候选侧 `REAL_ROS_VERIFIED`。

该 CSV 不包含同一次运行的 B2.1 双地图内容，因此没有使用其他运行地图冒充配对数据。真实联合地图内容关联结论保持 `NOT_VERIFIED`，没有宣称真实在线联合风险已经验证。

## 10. 测试结果

### 10.1 宿主纯 C++ 回归

```bash
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_b2_2_3_b_core \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build/tag_ch2_b2_2_3_b_core -j2
ctest --test-dir build/tag_ch2_b2_2_3_b_core --output-on-failure
```

结果：11/11通过。

### 10.2 Jazzy 普通构建与测试

在独立容器工作区中构建 `frontier_exploration_ros2`消息、`tag_ch2_path_refinement`和`tag_ch2_ros_adapter`，并配置真实候选 CSV 路径。结果：

- 核心 CTest：11/11通过，7.91 s；
- ROS适配 CTest：2/2通过，0.01 s；
- B2.1 adapter/snapshot：15组通过；
- B2.2.1 candidate contract：40项确定性要求及1000组随机参考通过；
- B2.2.3-B joint snapshot：7组通过；
- 真实候选离线证据：27行、2批次通过，地图关联输出 `NOT_VERIFIED`。

### 10.3 ASan/UBSan

使用 `-fsanitize=address,undefined -fno-omit-frame-pointer`，并设置 halt-on-error。结果：

- 核心：11/11通过，44.24 s；
- ROS适配：2/2通过，0.29 s；
- 未报告 ASan/UBSan 错误。

首次直接运行 Sanitizer CTest 时未 source ROS/overlay，动态加载器缺少 ROS 生成库，属于测试环境设置错误；补全 `/opt/ros/jazzy`、普通 overlay 和 sanitizer overlay 后重跑全部通过。该过程未通过修改算法规避失败。

GCC 13 对既有 `require_snapshot()`测试辅助函数给出 `-Wdangling-reference`保守告警；辅助函数返回由仍存活 `shared_ptr`持有对象的引用，普通与 Sanitizer 测试均通过。生产库无该告警。

本地完整 CTest 日志（按 `.gitignore`不提交）及 SHA-256：

- `TAG_CH2_B2_2_3_B_EVIDENCE/TAG_CH2_B2_2_3_B_CORE_CTEST.log`：`eb4151bc01c28fe4642b5edc943e294b0002f1fad99ea685c2d4f7c502931bd1`
- `TAG_CH2_B2_2_3_B_EVIDENCE/TAG_CH2_B2_2_3_B_ROS_CTEST.log`：`811d2033a3d3bacf1455f8073771c0789c53152bc8bdfd137afd0e413557c30a`
- `TAG_CH2_B2_2_3_B_EVIDENCE/TAG_CH2_B2_2_3_B_CORE_SANITIZER_CTEST.log`：`4d0a0fc5cc028689baf11ce022941eddc44791d8f67b2d0a94a4d27f9c7f8fd4`
- `TAG_CH2_B2_2_3_B_EVIDENCE/TAG_CH2_B2_2_3_B_ROS_SANITIZER_CTEST.log`：`140655c18945d763a8ef9c357735d717f400b5a5256f89a6ed8ae8f80515c3d7`

## 11. 验证等级与未完成事项

- 正式 schema-2 消息转换：`SYNTHETIC_TEST`，接口使用真实生成消息类型。
- B2.2.3-A 的27条候选来源：`REAL_ROS_VERIFIED`后进行本阶段离线合同验证。
- 联合快照、版本反例和风险传播：`SYNTHETIC_TEST`。
- 同一次运行的正式候选与B2.1双地图内容级绑定：`NOT_VERIFIED`。
- 在线联合风险计算：`NOT_VERIFIED`。

完成真实同步验证的最小步骤是：在同一只读运行中同时记录正式候选批次、B2.1冻结的完整 occupancy/raw costmap、各自 frame/timestamp/content hash及snapshot/epoch绑定记录，然后把该显式内容证据送入 `StrictMapAssociationEvidence`。不需要启动目标接管或Nav2路径查询。

## 12. 阶段结论

B2.2.3-B 数据链路、局部版本修复、不可变联合快照、完整 currency 检查和真实访问关系风险接口已完成，并通过普通与 Sanitizer 回归。当前具备提交给 GPT 进行 GitHub 代码审查的条件；尚不应把真实地图同源或在线联合风险标记为已验证，也不自动进入 B3。
