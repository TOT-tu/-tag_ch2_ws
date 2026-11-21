# TAG_CH2-C3-3-C

正式状态：`C3_L3_REFERENCE_DATA_VALID` / `COMPLETE（正式交付，等待审查）`

本阶段未启动 ROS、Nav2、Gazebo，未发送规划 Action；原始 C1、Context、Batch、Attempt、候选矩阵均保持只读。

## 身份与资格

- Problem ID：`2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`
- Context ID：`0920e0f836a0fe42e225b65ffbe6a8a1984b2bf114b56241d0043fb5b6f84b9c`
- Batch ID：`d77dd6dc-a5e3-4039-9ef8-f6d40c31f076`
- `reference_matrix_id`：`cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae`
- 执行源码：`b5652490787fffc110811031a4e97b86069ad2e6`
- 候选生成源码：`7c6450e1d87b573d02a5cfce95c56197a5460f56`
- 验证器源码：`ec3dbbabba82c9d7e86c958a5f4624c5d787aff5`
- Python：`3.10.12`；跨版本状态：`DIFF_DETECTED`，未采用 Python 3.12 矩阵。

C1、Controlled Context、Batch 完成状态、四个真实 Attempt/Execution Proof、Action/L2 及 H0 恢复均通过独立来源验证。四条关系的 `relation_accounting_complete`、`query_coverage_complete`、`all_reference_costs_valid` 均由来源重新计算为 `true`。

## 四条关系

| 关系 | 独立参考代价 | 发布代价 | binary64 | 来源绑定 |
|---|---:|---:|---|---|
| 0→1 | 2.9872943066643423 | 2.9872943066643423 | PASS | PASS |
| 0→2 | 5.353847585208585 | 5.353847585208585 | PASS | PASS |
| 1→2 | 1.0810820105672772 | 1.0810820105672772 | PASS | PASS |
| 2→1 | 1.0127633952712003 | 1.0127633952712003 | PASS | PASS |

独立复算使用原始请求、Audit 路径和冻结配置，不使用候选代价作为输入；主边表身份字段、路径点数、折线长度、端点偏差、精化长度、统一代价、Attempt SHA 均逐项匹配。3×3 数值矩阵、状态矩阵、方向和 identity payload 重建一致。

## C0 与测试

C0 修复了严格 `schema_version == "1"` 检查及 `relation_index == expected_relation_index[edge]` 绑定。隔离副本中的 schema 与索引篡改在同步刷新 Manifest SHA 后仍被拒绝。

T1—T11 全部实际通过，日志：`/tmp/tag_ch2_c3_3_c_t1_t11.log`。T11 包含必要的 C3-1/C3-3-A/C3-3-B 离线回归；C3-3-B 回归日志：`/tmp/tag_ch2_c3_3_c_c3b.log`。

候选六文件 SHA 未改变：

```text
edge_reference_costs.csv       c0bb4035adba9e775b5dabd1a2c431af2f06592892fc099c8d150c9d2eb24025
reference_matrix.csv           574adb66d259cba15489202a559d617c82375e3f393fdd798d4035da44a43e1b
reference_status_matrix.csv    d93d8cd404eed9f3fb68541d5fb163213c0cc0e32f2e3773e3c39414a4c9fe48
reference_manifest.json        e49318adf664b8ed36f2a8b0973a4a321817717b83df36c0377b04222e859df6
provenance.json                8720d9ce68ccbfc937599e06acb0a8625342d2c2fd1ce1ae967d5b7dacb17936
validation_report.json         4c5f0c52b9caf8fd1af6d0146b892388623d95fc98381ab57cf2ea7a7ebdb222
```

## 资格证明包

外部目录：`/home/robot/TAG_CH2_C3_3_C_VERIFY_20261121_R2/l3_qualification_cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae`

```text
l3_qualification.json  499c6c7d6d38824061a0549ba63625444d1d96ec55bbbd6d995c7cbff4b40e4e
evidence_index.json    7e4b73173bca3eb6cf5f546983b34276f366f50ab72ea8827d9804e688dda4e7
verification_report.json efd8e82d98dc3ff45b8f662d8c43ceb3c0d1fd991d9e01214a73bff83019d60e
```

资格包采用暂存、不可覆盖原子发布并在发布后由独立验证器复验通过。`qualification_status=REFERENCE_DATA_VALID`，`verification_level=FULL_EVIDENCE_VERIFIED`。候选数据本身仍保持 `FORMAL_C3_BATCH_PENDING_L3` / `NOT_GRANTED_PENDING_C3_3_C`，未被改写。

## 边界与交付

`L3` 仅证明指定 C1 问题、Controlled Context、已记录真实查询证据及参考矩阵满足合同；不证明严格地图同源、全局最优、风险模型有效或查询策略优越。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。正式验证器、测试和格式说明均已纳入 Git；真实 ROS 原始证据、候选矩阵和资格包保留在仓库外并由 SHA/路径记录。

本报告及结构化结果为第二次交付提交；算法仓库与探索器仓库状态见最终交付回复。完成后停止，不自动进入后续阶段。
