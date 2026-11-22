# TAG_CH2-C4-2-B-PATCH-1 阶段报告

## 1. 状态与范围

- 开发基准：`a708313297fb2077420160c28b93d55aff218716`
- 探索器保持：`37db975e0ec26cba504a194b0d5dad2a22d6d012`
- 状态：`C4_2_B_PATCH_1_IMPLEMENTED_AND_TESTED`，等待 GPT 审查
- 证据类型：`STATIC_REVIEW`、`SYNTHETIC_TEST`、`HISTORICAL_REAL_DATA_OFFLINE_EXPORT`
- 新 ROS 验证：`NOT_VERIFIED`；`ROS_STARTED=NO`，`ACTION_SUBMISSION_COUNT=0`
- 本阶段未修改风险公式、走廊实现、C1/C2/C3验证器、历史数据或探索器。

## 2. P1：缺失计数语义

Worker 输出层现在仅在 `VALID` 和 `NO_VALID_COST` 时输出实际 Occupancy 计数；`TRUNCATED` 和 `EMPTY_CORRIDOR` 使用协议缺失标记 `-`。底层 `RiskFeatureResult` 和计算算法未修改。

Python `optional_count()` 严格区分：`- → None`、规范非负整数字符串 → `int`；负数、浮点或非法文本被拒绝。CSV行生成使用显式 `is None`，因此有效整数0保留为0，未计算值写为空字段。`NO_VALID_COST` 的真实 Occupancy 计数、比例和 `cost_sample_coverage=0` 均保留。

内部协议仍为 `TAG_CH2_RISK_WORKER_V1`；本补丁明确了V1中两个 Occupancy 计数字段的 `-` 缺失语义，生产Worker和解析器同步修改。

## 3. P2：发布前CSV语义校验

生产流程在写入暂存CSV后、Manifest PASS生成及原子rename前调用同一 `validate_export_csv()`，检查实际磁盘文件：

- 表头字段精确匹配、无重复/额外字段；
- M²行数、顺序、关系唯一性和全部正式身份；
- 冻结走廊半宽、阈值、配置ID和核心实现SHA；
- 所有计数为规范非负整数，Occupancy计数不超过走廊且两者之和不超过走廊；
- 全部非空比例、覆盖度、代价暴露和风险为有限 `[0,1]` 数值；
- `VALID`、`TRUNCATED`、`EMPTY_CORRIDOR`、`NO_VALID_COST` 的字段存在性、缺失值和失败原因合同。

Python没有重算风险公式或走廊采样。两个CSV均通过后才写入 `export_validation_status=PASS`；校验异常会删除本次私有staging且不发布目标目录。

## 4. 构建与Worker身份

```bash
cmake -S src/tag_ch2_path_refinement \
  -B /tmp/tag_ch2_c4_2_b_patch_1_debug \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build /tmp/tag_ch2_c4_2_b_patch_1_debug -j2 \
  --target tag_ch2_risk_export_worker test_tag_ch2_risk_features
```

- Debug构建：PASS
- `NDEBUG`：未定义
- 新Worker SHA-256：`a1892170090e1e7aad1b3ddb13bb4439677e09311505fbff73376923057053db`
- 风险核心身份仍为 `8e2535f1c2fc801287c520ae7b0e113a696a432f`，`verify_core()`逐文件一致性检查通过。

## 5. 测试矩阵

| 测试 | 结果 | 实际覆盖 |
|---|---|---|
| P-T1 | PASS | 真实Worker→解析→正式行生成→写CSV→校验；TRUNCATED计数和特征为空 |
| P-T2 | PASS | 同一生产路径；EMPTY_CORRIDOR走廊0、Occupancy计数为空 |
| P-T3 | PASS | 同一生产路径；NO_VALID_COST保留实际Occupancy，覆盖度为有效0 |
| P-T4 | PASS | 同一生产路径；VALID零计数、零比例、零暴露和零风险全部保留 |
| P-T5 | PASS | 10类要求反例及重复关系均被拒绝；语义错误Worker经正式发布流程未产生目标目录 |
| P-T6 | PASS | 历史M=2 A/B各4条VALID，正式身份不变，CSV与旧版逐字节一致 |
| P-T7 | PASS | 原B-T1—B-T8全PASS；核心CTest 1/1 PASS；源码和交付边界通过 |

专项测试命令：`python3 scripts/c4/tests/test_c4_2_b_risk_export.py ...`。结构化结果见 `TAG_CH2_C4_2_B_PATCH_1_TEST_RESULT.json`。

## 6. 历史M=2回归

新输出目录：`/home/robot/TAG_CH2_C4_2_B_PATCH_1_EXPORT_20261123_03`

| 文件 | SHA-256 |
|---|---|
| `risk_features_A.csv` | `e000690494adaaf8e366e623b67da7c2d6d3458d743f00505c0014a7135d2fea` |
| `risk_features_B.csv` | `9580aaf127be997069136c4e9c80c088a6b3a63dfbd9a0b92a49c7b2ac657054` |
| `risk_export_manifest.json` | `9b37ec7bbac4c5e9d82005b52ce4ed0b7336d10d6f916a475585d0544e649dd6` |
| `risk_export_validation_summary.json` | `36a7859c3f046e9b0c0b598e52491b80f4bae9abdc0acd5b3424affbb169f63d` |

A/B状态均为 `VALID=4`。两份CSV与旧正式目录 `/home/robot/TAG_CH2_C4_2_B_EXPORT_20261123_04` 逐字节一致；旧目录再次核对的四个摘要均未变化。新Manifest因Worker SHA更新而具有新摘要。

风险配置ID保持 `87e5728cb4259e3910b564f7a5de494bae25cb83d4766b327c6064d3274e6453`。正式来源inventory在导出前后完全相同。

## 7. 资格边界与Git覆盖

- `L3_RECHECK_LEVEL=STRUCTURE_VERIFIED`
- `FULL_EVIDENCE_RECHECK_NOT_PERFORMED`
- `RISK_READY_A=NOT_GRANTED`
- `RISK_READY_B=NOT_GRANTED`

正式运行入口为Git跟踪的Worker、CMake注册、生产导出器和专项测试。本阶段所需项目自有文件全部纳入显式交付；历史栅格、Context、C3/L3输入、新导出及编译产物保留仓库外并记录身份和复现命令。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

C4-2-B补丁已具备提交条件；是否进入C4-2-C仍须用户与GPT审查，本任务不自动进入后续阶段。
