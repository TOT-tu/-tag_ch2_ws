# TAG_CH2-B2.2.3-B-Fix 严格地图同源性认证缺陷修复报告

## 1. 基线与范围

- 算法仓库基线：`main`，`fabc34e98423abc69d4718a281bec79e4c3d7e5a`。
- 探索器仓库保持只读，HEAD 为 `d63911d825c30f7c6a74c9b28b2d86f297e6af20`，工作区未修改。
- 本次只修改联合快照的严格认证接口、实现和专项测试，没有改动 B2.1 地图接收、B2.2.1 候选池、A1—A4 风险公式、DP、查询策略或探索器行为。
- 未启动 Gazebo、ROS graph、自主探索或 Nav2 查询。

## 2. 原始认证漏洞

原实现使用 `complete_verified_evidence()`检查以下调用方字段：

- `claimed_status=VERIFIED`；
- `map_snapshot_id`、`epoch`；
- occupancy/cost content version；
- 非空 evidence 字符串。

只要这些字段与传入的 B2.1 快照自身一致，代码便把 `MapSnapshotAssociation`升级为 `VERIFIED`，随后对数值有效的 A3.3 结果生成 `decision_risk_score`。

这些字段只能证明“调用方抄写的数值与当前快照相同”，不能证明主探索器候选生成状态来自该双地图内容。不同 `MapSnapshotStore`可以产生相同的本地 snapshot ID、epoch和content version，即使地图内容不同。因此原逻辑存在未经可信来源验证即可自我认证的P1缺陷。

## 3. 最小修复方案

新增构建状态：

`STRICT_MAP_ASSOCIATION_VERIFICATION_UNAVAILABLE`

当前公共接口的处理顺序为：

1. 继续校验 frame、source revision和时间差；
2. 继续比较调用方提供的 snapshot ID、epoch和两个content version；
3. 发现任何已知矛盾时，仍返回 `MAP_ASSOCIATION_CONFLICT`；
4. 字段无冲突但调用方请求 `VERIFIED`时，返回 `STRICT_MAP_ASSOCIATION_VERIFICATION_UNAVAILABLE`且不生成联合快照；
5. `NOT_VERIFIED`请求照常构建联合快照，关联状态固定为 `NOT_VERIFIED`。

公共结构中的版本字段保留为冲突检测线索，但头文件明确说明这些字段不能证明候选与地图内容同源。没有增加 `force_verified`、`trust_caller`或测试后门。

当前公共请求路径无法产生 `VERIFIED`快照，也无法产生可供决策使用的 `decision_risk_score`。`VALID`及相关枚举保留为未来可信验证器接入时的接口扩展位置，但现有调用方字段不能到达该路径。

## 4. 修改文件

- `src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_joint_snapshot.hpp`
  - 标注调用方证据字段的非认证性质；
  - 新增严格验证器不可用状态。
- `src/tag_ch2_ros_adapter/src/tag_ch2_joint_snapshot.cpp`
  - 删除基于字段齐全度授予认证的逻辑；
  - 保留冲突优先拒绝；
  - 拒绝全部未经可信验证器处理的 `VERIFIED`请求；
  - 正常构建路径固定保持 `NOT_VERIFIED`。
- `src/tag_ch2_ros_adapter/test/test_tag_ch2_joint_snapshot.cpp`
  - 删除依赖人工 `VERIFIED`成功的合成测试；
  - 增加伪造认证、完全匹配认证拒绝和既有语义回归。
- `TAG_CH2_B2_2_3_B_FIX_REPORT.md`

## 5. 五项关键测试结果

### 5.1 伪造严格认证

建立两个独立 `MapSnapshotStore`。两张占据图内容不同，但其本地 `snapshot_id`、epoch和content version数值相同。调用方使用地图B自身字段和非空说明请求 `VERIFIED`。

结果：返回 `STRICT_MAP_ASSOCIATION_VERIFICATION_UNAVAILABLE`，snapshot为空，没有decision risk。通过。

### 5.2 版本完全匹配但来源未证明

使用当前快照的全部精确版本字段和非空说明请求 `VERIFIED`。

结果：仍返回 `STRICT_MAP_ASSOCIATION_VERIFICATION_UNAVAILABLE`，没有获得认证。通过。

### 5.3 正常未验证路径

使用默认 `NOT_VERIFIED`构建12候选联合快照。

结果：状态为 `VALID_MAP_ASSOCIATION_NOT_VERIFIED`，生成12个top-M候选、144条有向关系和144项原始风险诊断；数值有效的原始零风险仍为有值的 `0.0`，所有 `decision_risk_score`均缺失。通过。

### 5.4 已知版本冲突

分别提供错误的 snapshot ID、epoch、occupancy content version和cost content version。

结果：全部返回 `MAP_ASSOCIATION_CONFLICT`，没有被降级为普通未验证状态。既有frame、source revision和时间冲突测试也继续通过。

### 5.5 既有风险状态

- 全部导航代价为255：联合快照为未验证状态，关系保留 `NO_VALID_COST`，无risk score和decision risk；
- 超大走廊半宽导致截断：关系保留 `TRUNCATED`，无risk score和decision risk；
- 有效零风险：原始A3.3诊断值保持 `0.0`，但因同源性未验证，不生成decision risk。

以上均通过，缺失状态未被转换为0。

## 6. 实际构建与测试

使用现有 `autonomous-exploration-benchmark:jazzy-harmonic`镜像建立一次性、非仿真的构建容器，环境为ROS 2 Jazzy。构建：

```bash
colcon build --executor sequential --packages-up-to tag_ch2_ros_adapter \
  --cmake-args -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  -DTAG_CH2_REAL_BATCH_EVIDENCE_CSV=<B2.2.3-A CSV>
```

执行：

```bash
ctest --test-dir build/tag_ch2_path_refinement --output-on-failure
ctest --test-dir build/tag_ch2_ros_adapter --output-on-failure
./build/tag_ch2_ros_adapter/test_tag_ch2_joint_snapshot
```

结果：

- 核心必要回归：11/11通过，8.10 s；
- ROS adapter：2/2通过，0.02 s；
- 联合快照专项：9组通过；
- B2.2.3-A 27条候选证据仍完成离线合同验证，地图内容关联仍输出 `NOT_VERIFIED`。

本次未改变内存所有权或生命周期结构，任务也不要求重复完整Sanitizer，因此未重新执行ASan/UBSan。GCC 13对既有测试辅助函数的保守 `-Wdangling-reference`告警与上阶段相同，生产实现未新增编译告警。

本地原始CTest日志按 `.gitignore`保留、不提交：

- `TAG_CH2_B2_2_3_B_FIX_EVIDENCE/TAG_CH2_B2_2_3_B_FIX_CORE_CTEST.log`，SHA-256 `11087fdbab12675d091e355fd414ca5276746e1e683b6238cfffe1468fdf7bdc`
- `TAG_CH2_B2_2_3_B_FIX_EVIDENCE/TAG_CH2_B2_2_3_B_FIX_ROS_CTEST.log`，SHA-256 `12cb9211b1ae311d8e0ad9af3b1482602a5cd29cfdb6d43e2afdaf4147fba4f5`

验证等级：代码与冲突路径为 `SYNTHETIC_TEST`；27条正式候选来源延续 `REAL_ROS_VERIFIED`证据；候选与同次双地图内容严格同源仍为 `NOT_VERIFIED`。

## 7. VERIFIED当前为何不可授予

B2.1版本号由本地快照存储生成，探索器generation由另一数据通路生成；二者没有受信任的内容级绑定。frame一致、时间接近、版本数值相等或说明字符串都不能证明候选使用了当前双地图的确切内容。因此在可信验证器建立前，拒绝认证比由调用方自证更符合当前证据能力。

## 8. 后续可信验证器的最低条件

未来机制至少需要：

1. 由受信任采集/同步组件生成、调用方不能自行伪造的绑定结果；
2. 绑定候选session/batch/source generation与occupancy、raw costmap的内容摘要或等价不可混淆版本；
3. 同时绑定frame、epoch、时间窗口和参数指纹；
4. 检测重放、跨epoch复用、地图内容更新及候选批次变化；
5. 只有验证器成功结果能够进入内部认证路径，普通公共字段只能用于矛盾检测。

本阶段未实现该验证器、同步系统、额外ROS节点或绕过开关。

## 9. 结论

P1自我认证路径已关闭；未验证联合快照、top-M/关系构建、原始A3.3诊断风险、完整currency检查及冲突拒绝保持正常。代码具备提交GitHub等待审查的条件，但不代表真实地图同源性已经验证，也不进入B3或其他后续任务。
