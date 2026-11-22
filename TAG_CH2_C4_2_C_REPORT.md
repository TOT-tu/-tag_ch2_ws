# TAG_CH2-C4-2-C 阶段报告

## 1. 状态与边界

- 开发基准：`cee9c4bad90fbde3f3f411d2b69ee03044029a31`
- 探索器：`37db975e0ec26cba504a194b0d5dad2a22d6d012`，未修改
- 验证输入：`/home/robot/TAG_CH2_C4_2_B_PATCH_1_EXPORT_20261123_03`
- 状态：独立验证及逐口径资格候选完成，等待GPT源码与证据验收
- 证据类型：`STATIC_REVIEW`、`SYNTHETIC_TEST`、`HISTORICAL_REAL_DATA_OFFLINE_VALIDATION`
- ROS：`NOT_VERIFIED`；`ROS_STARTED=NO`，`ACTION_SUBMISSION_COUNT=0`

本阶段未修改C4-2-B生产导出器、风险核心、加速走廊、C1/C2/C3验证器或正式输入。

## 2. 独立验证架构

`c4_2_validate_risk_export.py`不调用C4-2-B的 `validate_export_csv()`、`build_csv_rows()`或`run_worker()`。它独立严格读取四个发布文件，重算冻结配置ID，复核C1/C2来源、C3关系、L3结构、核心源码Git身份、Worker字节、CSV结构和全部数值关系。C4-2-A预检只作为已有公共来源验证入口，不采信B阶段自检PASS。

`tag_ch2_risk_reference_audit`以 `generate_corridor_bruteforce()` 生成正式参考走廊，直接从Occupancy字节统计占据/未知计数；Costmap部分复用已有单元测试覆盖的 `compute_navigation_cost_exposure()` 基础映射。程序不调用 `compute_corridor_risk()`。它另行调用 `generate_corridor_fast()`，仅用于逐关系栅格集合严格相等检查。

参考审计二进制SHA-256：`2657df5edefbc4bf5779583f9b9e614ae9e9fbe26ae9dbee56486088d28943ac`。

## 3. 来源与身份结果

- Problem：`2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`
- Context：`0920e0f836a0fe42e225b65ffbe6a8a1984b2bf114b56241d0043fb5b6f84b9c`
- Matrix：`cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae`
- 风险配置：`87e5728cb4259e3910b564f7a5de494bae25cb83d4766b327c6064d3274e6453`
- 风险核心：`8e2535f1c2fc801287c520ae7b0e113a696a432f`
- A CSV：`e000690494adaaf8e366e623b67da7c2d6d3458d743f00505c0014a7135d2fea`
- B CSV：`9580aaf127be997069136c4e9c80c088a6b3a63dfbd9a0b92a49c7b2ac657054`

A绑定C1 Occupancy与raw Costmap；B绑定C2认证Occupancy与controlled Costmap。两种口径的地图内容身份、原始字节SHA和几何均由来源预检重新核验。C3四条关系均为正式SUCCESS/L2有效且参考代价有限；风险计算未读取参考代价。

`L3_RECHECK_LEVEL=STRUCTURE_VERIFIED`，`FULL_EVIDENCE_STATUS=FULL_EVIDENCE_RECHECK_NOT_PERFORMED`。本阶段没有改变或重新发布L3资格。

## 4. 数值与参考走廊结果

A/B各覆盖4条关系，共8条均为 `VALID`。计数比值、Costmap覆盖度和冻结权重风险评分全部独立复算一致：

- 最大占据比例误差：`0`
- 最大未知比例误差：`0`
- 最大Costmap覆盖度误差：`0`
- 最大风险评分误差：`0`

逐关系参考摘要：

|口径|关系|走廊|占据|未知|有效Cost|风险|栅格集合SHA-256|
|---|---|---:|---:|---:|---:|---:|---|
|A|0→1|1337|0|347|1327|0.09632928330488082|`1cc7b15c6019331c046cd5e1f7bf331c59d08527a9cda86159d970e28bede765`|
|A|0→2|1391|0|316|1342|0.0877304902500064|`903412dbeee079afb9b3bf2002c0d1bf2de09150b845628c45ff55aacc4261fe`|
|A|1→2|665|0|479|591|0.15326115761044165|`614b0caaa18f21df7161220382106d4a2552a8892d68a8cba7bc5b4d2248613e`|
|A|2→1|665|0|479|591|0.15326115761044165|`614b0caaa18f21df7161220382106d4a2552a8892d68a8cba7bc5b4d2248613e`|
|B|0→1|1337|0|347|990|0.10573052713960494|`1cc7b15c6019331c046cd5e1f7bf331c59d08527a9cda86159d970e28bede765`|
|B|0→2|1391|0|316|1075|0.0928460357615882|`903412dbeee079afb9b3bf2002c0d1bf2de09150b845628c45ff55aacc4261fe`|
|B|1→2|665|0|479|186|0.15475357176278265|`614b0caaa18f21df7161220382106d4a2552a8892d68a8cba7bc5b4d2248613e`|
|B|2→1|665|0|479|186|0.15475357176278265|`614b0caaa18f21df7161220382106d4a2552a8892d68a8cba7bc5b4d2248613e`|

全部8条的fast/bruteforce栅格集合严格一致；整数计数严格一致，浮点比较容差为 `1e-12`。

## 5. 逐口径资格候选

- A：来源、文件、M²关系、配置、核心、全部VALID、数值和地图参考均通过，候选结论 `C4_RISK_READY_A`。
- B：独立满足相同条件，候选结论 `C4_RISK_READY_B`。

这是风险输入资格，不改变参考资格，不授予C4正式数据集，也不证明风险具有失真预测能力。最终台账状态仍由GPT审查决定。

## 6. 测试矩阵

|测试|结果|证据|
|---|---|---|
|C-T1|PASS|正式文件SHA、Manifest、配置、C1/C2/C3/L3身份|
|C-T2|PASS|8条计数比例、覆盖度、风险独立复算，最大误差均0|
|C-T3|PASS|8条穷举走廊、地图计数、Costmap与风险交叉验证|
|C-T4|PASS|风险、Occupancy、覆盖度、来源、关系、SHA、配置篡改全部拒绝；同步更新Manifest SHA仍拒绝|
|C-T5|PASS|A/B独立READY、单侧诊断、NO_VALID_COST/TRUNCATED、来源/数值失败分类|
|C-T6|PASS|结构L3保留，不升级full，不改变参考资格，不生成C4数据集|
|C-T7|PASS|不可覆盖、篡改不发布、输入不变、Git依赖覆盖|

Debug构建中 `NDEBUG` 未定义；`test_tag_ch2_grid_geometry`、`test_tag_ch2_fast_corridor`、`test_tag_ch2_cost_features` 共3/3通过。

## 7. 验证证据与交付

证据目录：`/home/robot/TAG_CH2_C4_2_C_VALIDATE_20261123_03`

|文件|SHA-256|
|---|---|
|`risk_validation_report.json`|`c89c9adb9d6fe501f3b1b64f091baa90df84cae489618272ca7b89885675e678`|
|`risk_reference_audit.json`|`8c03236da2e7ed3e03f78430a766c556c866fd14180997a6e51fc9e2469c0141`|
|`risk_qualification.json`|`09b173219650d26f2c284d112fa15031428356a10cb81c412c8ce60d473ed656`|

三份文件经私有staging、fsync及不可覆盖rename发布。正式输入目录和C1/C2/C3/L3来源在验证前后inventory一致。

正式运行依赖为独立Python验证器、C++参考审计程序、CMake注册和专项测试，均纳入本阶段显式Git交付；历史输入、证据目录和构建产物保留仓库外并记录身份。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

## 8. 未验证事项

- 未重新取得历史L3 full认证。
- 未开展C4-3多案例采集、C4-4数据集准入或D阶段实验。
- 单个M=2问题不能视为多个独立样本。
- 本阶段不包含新的ROS或Action证据。
