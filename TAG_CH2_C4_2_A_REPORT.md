# TAG_CH2-C4-2-A：风险输入来源核查与数据绑定

## 状态与范围

`COMPLETE（来源预检交付，不授予 C4_RISK_READY_A/B）`

- 开发基线：`521889e071d721f1328924495083ce4dff8c929c`
- 仅新增离线来源预检、专项测试和小型结构化结果。
- 未启动 ROS、Docker、Nav2 或 Explorer，Action 提交数为 0。
- 未计算风险评分，未生成 `risk_features_A/B.csv`，未修改 C++ 风险算法。

## 正式来源

- C1 Problem：`/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02/problem_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`
- C2 Context：`/home/robot/TAG_CH2_C3_2_2_C3_VERIFY_20261121_REAL_01/run/environment/contexts/reference_context_0920e0f836a0fe42e225b65ffbe6a8a1984b2bf114b56241d0043fb5b6f84b9c`
- C3参考数据：`/home/robot/TAG_CH2_C3_3_B_VERIFY_20261121_FINAL/candidates/reference_dataset_cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae`
- L3资格包：`/home/robot/TAG_CH2_C3_3_C_CLOSEOUT_1_VERIFY_20261121_R3_FINAL/l3_qualification_cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae`

严格Loader和既有验证器确认：Problem、Context、Matrix和Batch身份分别为指令指定值；M=2、K=2、合法关系数4，关系顺序为`0→1, 0→2, 1→2, 2→1`，关系身份与C3矩阵逐项一致。

## A/B地图绑定

### A：ORIGINAL_FROZEN_INPUT

- Occupancy：C1 `occupancy_grid.bin`
- Costmap：C1 `raw_costmap.bin`
- occupancy content ID：`9021a0f6b35df09293329f5ec0bedad8244859774d18b373e45d81b44822bddd`
- costmap content ID：`1e60ffe73c754780df242cdb560e91d760f1bdfc4aba4354c3332e10871c9dc0`
- raw SHA：Occupancy `c2710cac7c3e472a641c7bcd6070a77da38c52413abbf8d57d0803aa611b2c0a`；Costmap `69719089546108aa636193999bcde08872c3800fbe5049e8a9ce26f17291568b`
- 状态：`PASS`

### B：CONTROLLED_INPUT_VARIANT

- Occupancy：由已验证Context身份绑定的受控OccupancyGrid（字节来源为绑定的C1 `occupancy_grid.bin`）
- Costmap：C2 `controlled_costmap.bin`
- occupancy content ID：`9021a0f6b35df09293329f5ec0bedad8244859774d18b373e45d81b44822bddd`
- costmap content ID：`a1addd59b96da5ccecdf3303a7308f0009771817fb8f350b505bbf177c0f0cb5`
- raw SHA：Occupancy `c2710cac7c3e472a641c7bcd6070a77da38c52413abbf8d57d0803aa611b2c0a`；Costmap `3d890a225af79a9725679056f1c6e43e5578d910154b848bdb35238d5196b069`
- 状态：`PASS`

两口径均为203×138、0.05000000074505806 m、frame `map`；A/B Costmap内容ID不同，预检没有替换、重采样或声明等价。

## 端点与风险配置

四条关系的来源端点与冻结请求端点差值均为0，满足冻结容差（本样本start/goal tolerance均为0）。

C1冻结风险配置：

- `corridor_half_width_m=0.5`
- `occupied_threshold=65`
- `risk_weight_occupied=0.4`
- `risk_weight_unknown=0.2`
- `risk_weight_navigation_cost=0.4`
- 权重和：1.0

参数有效。当前合同尚无已实现的C4风险配置正式ID算法，因此记录为`NOT_DEFINED_PENDING_C4_2_B`，未自行创造正式ID。

## L3复核级别

既有结构验证器确认资格包为`REFERENCE_DATA_VALID / STRUCTURE_VERIFIED`。本次也尝试full模式，但历史Batch的`batch_manifest.json`对当前用户返回`Permission denied`，因此：

```text
L3_RECHECK_LEVEL=STRUCTURE_VERIFIED
FULL_EVIDENCE_STATUS=FULL_EVIDENCE_RECHECK_NOT_PERFORMED
```

这不否定历史C3-3-C的完整认证，但本阶段不声称重新完成full证据认证。

## T1—T6

执行：

```bash
python3 -m py_compile scripts/c4/c4_2_risk_source_preflight.py \
  scripts/c4/tests/test_c4_2_a_risk_source_preflight.py

python3 scripts/c4/c4_2_risk_source_preflight.py <正式只读输入参数>

python3 scripts/c4/tests/test_c4_2_a_risk_source_preflight.py <正式只读输入参数>
```

| 测试 | 结果 |
|---|---|
| T1 历史M=2来源关联 | PASS |
| T2 A/B来源区分 | PASS |
| T3 地图字节/Context身份篡改拒绝 | PASS |
| T4 关系完整性、身份、排序和端点 | PASS |
| T5 合法/非法风险配置 | PASS |
| T6 原始输入前后摘要一致 | PASS |

正式来源清单：[TAG_CH2_C4_2_A_SOURCE_PREFLIGHT.json](TAG_CH2_C4_2_A_ARTIFACTS/TAG_CH2_C4_2_A_SOURCE_PREFLIGHT.json)

测试结果：[TAG_CH2_C4_2_A_TEST_RESULT.json](TAG_CH2_C4_2_A_ARTIFACTS/TAG_CH2_C4_2_A_TEST_RESULT.json)

## 下一阶段条件与Git覆盖

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：预检源码、专项测试、来源清单、测试结果和报告均纳入Git；大型历史输入保留仓库外并由完整路径、内容身份和摘要绑定。

已具备进入C4-2-B的来源实现条件，但C4-2-B必须：实现合同定义的确定性`risk_configuration_id`；调用现有C++风险实现；保持A/B分离；不得把本阶段的结构复验描述为新完成的full L3复验。任何正式`C4_RISK_READY_A/B`仍须由后续阶段另行认证。
