# TAG_CH2-B2-CLOSEOUT-1 报告

## 完成状态

已完成三项B3前独立修复及统一遗留问题台账。本阶段没有启动真实ROS联合运行、没有修改论文数学模型、没有修改探索器仓库。

代码修复提交：`4bbdf67cc39b79f17eac6bc29f20f67e48f617ae`（`main`）。

## 1. 独立候选池严格关联认证

`build_candidate_pool_snapshot()`不再接受调用方用版本号和说明字符串自填的`MapSnapshotAssociation::VERIFIED`。新增明确状态：

`STRICT_MAP_ASSOCIATION_VERIFICATION_UNAVAILABLE`

完整的自填`VERIFIED`请求返回该状态且不产生候选池快照；`NOT_VERIFIED`仍可正常构建；`MISMATCH`仍保留既有的带诊断快照与`SOURCE_ASSOCIATION_MISMATCH`语义。候选来源版本冲突检查先于严格认证拒绝执行，因此已知冲突不会被掩盖。

尚未实现可信跨模块内容验证器；该限制在台账OI-02持续跟踪。

## 2. 正式候选批次参数指纹

`adapt_frontier_batch()`现在重算消息`parameters`的FNV-1a指纹，并要求它与`fingerprint_fnv1a64`完全相等。实现严格复制探索器审计版本`frontier_candidate_export.cpp`的：

- 字段顺序；
- `std::locale::classic()`；
- `std::boolalpha`和`max_digits10`浮点格式；
- 字符串的`长度:内容`编码与`|`分隔；
- 64位FNV-1a offset basis及prime。

探索器库不是算法包的直接链接依赖，因此没有引入跨仓库二进制耦合；复制实现以探索器源码为唯一规范。测试遍历所有可接受schema-1参数字段：内容改变但保持旧指纹必被拒绝，更新为重算指纹后通过。schema版本本身仍先按既有契约拒绝为`INVALID_SCHEMA`。

## 3. A4查询优先级严格弱序

`sort_query_priorities()`不再用两两epsilon比较。对有限数采用精确、传递的固定键：

`tier`升序 → `primary_score`降序 → `risk`降序 → `state_order()`升序 → `edge`既有确定性顺序。

非有限`primary_score`或`risk`现在明确抛出`invalid_argument`。函数保留`epsilon`参数以保持调用接口；epsilon仍用于敏感性等数值判定，但不参与排序关系。

测试覆盖A4的A/B/C反例、输入置换一致性、成对输入反向的一致结果及非有限值拒绝。未修改查询范围、缺失风险策略、`attempted`/`refined`语义、DP或预算控制；这些仍是OI-05。

## 4. 测试证据

### SYNTHETIC_TEST

在`autonomous-exploration-benchmark:jazzy-harmonic`（ROS2 Jazzy）容器中，将探索器源码只读构建为依赖，然后重新构建算法的两个相关包。

```bash
ctest --test-dir /audit_out/tag-build/tag_ch2_path_refinement --output-on-failure
ctest --test-dir /audit_out/tag-build/tag_ch2_ros_adapter --output-on-failure
```

结果：

- `tag_ch2_path_refinement`：11/11通过；
- `tag_ch2_ros_adapter`：2/2通过；
- 覆盖候选池、查询排序、双地图快照、正式批次适配与联合快照。

完整本地日志：`/tmp/tag_ch2_b2_closeout_1.Rjz1M6/full_related_ctest.log`；定向重跑日志：`/tmp/tag_ch2_b2_closeout_1.Rjz1M6/targeted_tests_rerun.log`。

### STATIC_REVIEW

逐字段比对探索器`frontier_candidate_export.cpp`与适配器的参数规范化和FNV-1a实现；审查了候选池、联合快照与A4审计反例的状态传播。

### NOT_VERIFIED

未执行真实ROS联合快照、可信地图同源认证、Nav2规划查询或在线探索。未重复执行完整Sanitizer；本次修改不涉及裸内存或所有权变更。

构建时出现两类既有测试警告：候选合同测试中的临时引用告警，以及未配置真实CSV时的`split_csv`未使用告警；它们不由本阶段修改引入，未超范围处理。

## 5. 修改文件

- `src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_candidate_contract.hpp`
- `src/tag_ch2_path_refinement/src/tag_ch2_candidate_contract.cpp`
- `src/tag_ch2_path_refinement/src/tag_ch2_refinement.cpp`
- `src/tag_ch2_path_refinement/test/test_tag_ch2_candidate_contract.cpp`
- `src/tag_ch2_path_refinement/test/test_tag_ch2_refinement.cpp`
- `src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_frontier_batch_adapter.hpp`
- `src/tag_ch2_ros_adapter/src/tag_ch2_frontier_batch_adapter.cpp`
- `src/tag_ch2_ros_adapter/test/test_tag_ch2_joint_snapshot.cpp`
- `TAG_CH2_OPEN_ISSUES.md`

## 6. 下一阶段条件

本阶段代码问题已由离线测试覆盖，具备等待审查的条件。进入B3前仍必须以台账OI-01至OI-08为约束；特别是，不得把`NOT_VERIFIED`地图关联、合成测试或本次Git提交称为真实ROS同源验证或论文实验结论。
