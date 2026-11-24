# TAG_CH2-C4-2-C-PATCH-1 阶段报告

## 1. 状态与边界

- 开发基准：`8630254cd9eaf97a48dddc6c7234222848615059`
- 探索器：`37db975e0ec26cba504a194b0d5dad2a22d6d012`，未修改
- 历史输入：`/home/robot/TAG_CH2_C4_2_B_PATCH_1_EXPORT_20261123_03`
- 状态：`C4_2_C_PATCH_1_IMPLEMENTED_AND_TESTED`，等待GPT源码与证据审查
- 证据等级：`STATIC_REVIEW`、`SYNTHETIC_TEST`、`HISTORICAL_REAL_DATA_OFFLINE_VALIDATION`
- 真实ROS/Nav2：`NOT_VERIFIED`；`ROS_STARTED=NO`，`ACTION_SUBMISSION_COUNT=0`

本阶段只修改C4-2-C参考审计、独立验证器和专项测试。没有修改风险公式、走廊算法、C4-2-B生产导出、C1/C2/C3验证器、历史数据或探索器。

## 2. P1：合法无效状态的完整验证链

`tag_ch2_risk_reference_audit`输出协议升级为 `TAG_CH2_RISK_REFERENCE_RESULT_V2`。每条 `RESULT` 严格输出15个字段，并按 `TRUNCATED`、`EMPTY_CORRIDOR`、`NO_VALID_COST`、`VALID` 的判定顺序处理。未计算值输出 `-`，有效零输出 `0`；Fast/Bruteforce只有在状态和精确栅格集合均相同时才输出 `MATCH`。

Python验证器严格解析V2的可缺失计数与浮点值，并逐状态比较：

- `VALID`：全部计数和五类数值均比较；
- `NO_VALID_COST`：保留走廊、Occupancy及有效零覆盖度，暴露值和风险必须缺失；
- `TRUNCATED`：核对状态、集合、走廊计数和零有效样本，不比较未计算特征；
- `EMPTY_CORRIDOR`：要求走廊和有效样本均为0，其余特征缺失。

正式 `validate()` 与专项测试共用 `process_policy()`，执行“CSV读取 → 参考审计 → 按状态比较 → 逐口径资格”。合法无效关系生成 `C4_DIAGNOSTIC_ONLY`，身份、状态或数值矛盾仍直接拒绝。报告新增五类有效比较次数，双方合法缺失不被伪装成数值误差0。

## 3. P2：导出摘要关联

验证器现严格核对 `risk_export_validation_summary.json` 的状态、A/B行数、CSV SHA-256、Worker协议、请求合同结构、M²关系顺序、状态、有效Cost样本数、有效数值以及走廊集合摘要。`uses_requested_endpoints`、`uses_reference_cost`、`uses_planned_path` 仅作为生产自报合同字段做结构一致性检查，输出中明确列为 `self_report_only_fields`，不将其当成独立无标签泄漏证明。

摘要与CSV或参考审计矛盾时，正式命令返回失败且不发布资格目录。

## 4. 专项测试矩阵

|测试|结果|实际覆盖|
|---|---|---|
|P-T1|PASS|真实C++审计产生TRUNCATED；缺失语义、状态/集合和DIAGNOSTIC完整链|
|P-T2|PASS|真实C++审计产生EMPTY_CORRIDOR；零走廊、缺失字段和DIAGNOSTIC完整链|
|P-T3|PASS|全255 Costmap产生NO_VALID_COST；有效零覆盖度、缺失风险和DIAGNOSTIC完整链|
|P-T4|PASS|实际审计/比较后的A READY+B诊断、A诊断+B READY、双READY|
|P-T5|PASS|VALID/NO_VALID_COST、TRUNCATED/VALID、无效状态填风险、有效零缺失及四类summary矛盾均拒绝|
|P-T6|PASS|历史M=2两口径各4条VALID，A/B资格保持READY，输入字节不变|

原 `C-T1—C-T7` 全部实际重跑并通过。专项测试脚本的单次正式输出包含13项逐项PASS，不以单独调用 `qualify_policy()` 代替完整链。

结构化原始结果：`TAG_CH2_C4_2_C_PATCH_1_TEST_RESULT.json`，类型 `STRUCTURED_TEST_RESULT`，SHA-256 `e8dbf465c372032f4a07c7bb8f0e442468b25180d710b0122c65ed0a0bb02e90`。该文件由专项测试程序通过 `--result-json` 在实际执行成功后直接生成，不是人工PASS摘要。

## 5. Debug构建与回归

- 构建目录：`/tmp/tag_ch2_c4_2_c_patch_1_debug`
- 配置：`CMAKE_BUILD_TYPE=Debug`、`BUILD_TESTING=ON`、`CMAKE_EXPORT_COMPILE_COMMANDS=ON`
- `compile_commands.json`：未发现 `NDEBUG`
- `test_tag_ch2_grid_geometry`：PASS
- `test_tag_ch2_fast_corridor`：PASS
- `test_tag_ch2_cost_features`：PASS
- CTest：3/3 PASS
- 新参考审计二进制SHA-256：`6958d41b94921966ed4e963e0483623ff7221649b41ef8790815317b8faa5409`

实际构建与回归命令：

```bash
cmake -S src/tag_ch2_path_refinement -B /tmp/tag_ch2_c4_2_c_patch_1_debug \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build /tmp/tag_ch2_c4_2_c_patch_1_debug \
  --target tag_ch2_risk_reference_audit test_tag_ch2_grid_geometry \
  test_tag_ch2_fast_corridor test_tag_ch2_cost_features -j2
ctest --test-dir /tmp/tag_ch2_c4_2_c_patch_1_debug \
  -R '^(test_tag_ch2_grid_geometry|test_tag_ch2_fast_corridor|test_tag_ch2_cost_features)$' \
  --output-on-failure
python3 scripts/c4/tests/test_c4_2_c_risk_validation.py \
  --export /home/robot/TAG_CH2_C4_2_B_PATCH_1_EXPORT_20261123_03 \
  --problem /home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02/problem_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478 \
  --context /home/robot/TAG_CH2_C3_2_2_C3_VERIFY_20261121_REAL_01/run/environment/contexts/reference_context_0920e0f836a0fe42e225b65ffbe6a8a1984b2bf114b56241d0043fb5b6f84b9c \
  --dataset /home/robot/TAG_CH2_C3_3_B_VERIFY_20261121_FINAL/candidates/reference_dataset_cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae \
  --qualification /home/robot/TAG_CH2_C3_3_C_CLOSEOUT_1_VERIFY_20261121_R3_FINAL/l3_qualification_cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae \
  --worker /tmp/tag_ch2_c4_2_b_patch_1_debug/tag_ch2_risk_export_worker \
  --reference-audit /tmp/tag_ch2_c4_2_c_patch_1_debug/tag_ch2_risk_reference_audit \
  --problem-id 2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478 \
  --reference-context-id 0920e0f836a0fe42e225b65ffbe6a8a1984b2bf114b56241d0043fb5b6f84b9c \
  --reference-matrix-id cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae \
  --batch-id d77dd6dc-a5e3-4039-9ef8-f6d40c31f076 \
  --full-evidence-root /home/robot/TAG_CH2_C3_2_2_C3_VERIFY_20261121_REAL_01 \
  --probe /home/robot/TAG_CH2_C3_2_2_C2_G2_VERIFY_20261121/deployment_ws/install/tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_controlled_query_probe \
  --result-json TAG_CH2_C4_2_C_PATCH_1_TEST_RESULT.json
```

## 6. 历史M=2离线结果

新的正式离线验证结果：

- A：4/4 `VALID`，`C4_RISK_READY_A`
- B：4/4 `VALID`，`C4_RISK_READY_B`
- occupied/unknown/coverage/exposure/risk各完成8次有效比较；最大误差均为0
- `risk_configuration_id`保持 `87e5728cb4259e3910b564f7a5de494bae25cb83d4766b327c6064d3274e6453`
- `risk_implementation_sha`保持 `8e2535f1c2fc801287c520ae7b0e113a696a432f`
- `L3_RECHECK_LEVEL=STRUCTURE_VERIFIED`
- `FULL_EVIDENCE_STATUS=FULL_EVIDENCE_RECHECK_NOT_PERFORMED`

历史风险导出四个文件与历史C4-2-C验证目录的SHA-256均与原报告记录一致，未覆盖或修改。新JSON因V2协议、有效比较次数和摘要复核结果而具有新SHA，这是预期的结构化报告变化。

## 7. 新验证证据

目录：`/home/robot/TAG_CH2_C4_2_C_PATCH_1_VALIDATE_20261124_02`

|文件|SHA-256|
|---|---|
|`risk_validation_report.json`|`4cefe89f3b850fb19122f4d36332a2855069fd1ebc0ce62e1be18521953a2993`|
|`risk_reference_audit.json`|`7a8d8e15ac34ef589fc9324285534cf79ab7d661ebdc4a5f1f334ed4ee9284de`|
|`risk_qualification.json`|`ea29e8022c8af19b25837f3ca0ea2c39eed171fa155b4ae02544586f17a738b7`|

三份文件由私有staging、fsync和不可覆盖rename发布。验证期间Problem、Context、Dataset、L3资格及风险导出inventory前后一致。

## 8. 运行依赖与关闭条件

正式验证入口依赖本阶段修改的Python验证器、C++参考审计、专项测试及既有CMake目标；它们均属于Git跟踪文件并纳入本次显式交付。历史输入、新验证结果、Debug构建及日志保留仓库外，路径和内容身份已记录，不是遗漏的项目自有运行源码。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

未发现新的P1问题。C4-2-C的合法无效状态处理和摘要关联缺口已满足补丁关闭条件；是否正式关闭仍由后续GPT审查决定。本阶段不授予新L3资格、不生成C4正式数据集，也不证明风险模型具有预测有效性。
