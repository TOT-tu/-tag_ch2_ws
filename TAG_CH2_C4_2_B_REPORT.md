# TAG_CH2-C4-2-B 阶段报告

## 1. 状态与边界

- 任务：`TAG_CH2-C4-2-B`
- 状态：`COMPLETE`（待本报告所述 Git 交付完成后生效）
- 开发基准：`8e2535f1c2fc801287c520ae7b0e113a696a432f`
- 探索器基准：`37db975e0ec26cba504a194b0d5dad2a22d6d012`
- 证据分类：`SYNTHETIC_TEST`、`HISTORICAL_REAL_DATA_OFFLINE_EXPORT`、`STATIC_REVIEW`
- 新 ROS/Nav2 验证：`NOT_VERIFIED`；本阶段未启动 ROS，Action 提交数为 0。
- `C4_RISK_READY_A/B`：均为 `NOT_GRANTED`。

## 2. 实现

新增 `tag_ch2_risk_export_worker`，链接既有 `tag_ch2_core` 并逐关系调用 `compute_corridor_risk()`。Worker 使用 `TAG_CH2_RISK_WORKER_V1` 严格文本协议，验证栅格几何、二进制尺寸、Occupancy 编码、冻结参数和端点；Python 不包含走廊、栅格统计或风险融合公式。

新增 `c4_2_export_risk_features.py`，它直接重跑 C4-2-A 生产预检，核对风险核心源码与声明 Git 版本，生成 Worker 请求，合并身份字段，执行导出自检，并通过私有 staging、文件/目录 fsync 和 `RENAME_NOREPLACE` 原子发布四个正式文件。已有目标、来源目录内目标、Worker 失败均被拒绝。

## 3. 配置与实现身份

风险配置身份载荷 schema 为 `tag_ch2_risk_configuration_v1`，使用 C1 `canonical()`、`encoded()`、`sha()`：

```text
risk_configuration_id = 87e5728cb4259e3910b564f7a5de494bae25cb83d4766b327c6064d3274e6453
corridor_half_width_m = 0.5
occupied_threshold = 65
weights = (0.4, 0.2, 0.4)
```

A/B 共用该配置 ID。风险核心声明版本为 `8e2535f1c2fc801287c520ae7b0e113a696a432f`；导出器逐文件比较了 risk/occupancy/cost/fast-corridor/grid-geometry/geometry 的头文件和实现与该 Git 对象的字节。Worker SHA-256 为 `5a8fa6d60d9eb6838c4502a9294da740bad93810d15d9b1989f812e328ffa58a`。

实际构建命令：

```bash
cmake -S src/tag_ch2_path_refinement -B /tmp/tag_ch2_c4_2_b_debug \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build /tmp/tag_ch2_c4_2_b_debug -j2 \
  --target tag_ch2_risk_export_worker test_tag_ch2_risk_features
```

`compile_commands.json` 中相关目标未定义 `NDEBUG`。

## 4. 正式历史 M=2 离线导出

输出：`/home/robot/TAG_CH2_C4_2_B_EXPORT_20261123_04`

| 文件 | SHA-256 |
|---|---|
| `risk_features_A.csv` | `e000690494adaaf8e366e623b67da7c2d6d3458d743f00505c0014a7135d2fea` |
| `risk_features_B.csv` | `9580aaf127be997069136c4e9c80c088a6b3a63dfbd9a0b92a49c7b2ac657054` |
| `risk_export_manifest.json` | `3de14eb9aae66043ab88a5bf062642eae2ef7d2c914bd4bd45bff0f5022e20a1` |
| `risk_export_validation_summary.json` | `36a7859c3f046e9b0c0b598e52491b80f4bae9abdc0acd5b3424affbb169f63d` |

来源身份：Occupancy `9021a0f6b35df09293329f5ec0bedad8244859774d18b373e45d81b44822bddd`；A Costmap `1e60ffe73c754780df242cdb560e91d760f1bdfc4aba4354c3332e10871c9dc0`；B Costmap `a1addd59b96da5ccecdf3303a7308f0009771817fb8f350b505bbf177c0f0cb5`。

四条关系均为 `VALID`：

| 关系 | A risk | B risk | corridor cells |
|---|---:|---:|---:|
| 0→1 | 0.096329283304880817 | 0.10573052713960494 | 1337 |
| 0→2 | 0.087730490250006399 | 0.092846035761588203 | 1391 |
| 1→2 | 0.15326115761044165 | 0.15475357176278265 | 665 |
| 2→1 | 0.15326115761044165 | 0.15475357176278265 | 665 |

A/B 状态统计均为 `VALID=4, TRUNCATED=0, EMPTY_CORRIDOR=0, NO_VALID_COST=0`。来源 inventory 在预检前后完全一致。

L3 本轮复核级别保持 `STRUCTURE_VERIFIED`，`FULL_EVIDENCE_RECHECK_NOT_PERFORMED`；历史 root-owned Batch 证据权限限制未被升级或掩盖。

## 5. 验收矩阵

| 测试 | 结果 | 实际验证 |
|---|---|---|
| B-T1 | PASS | canonical 配置 ID、顺序/变化/非法值/binary64 signed-zero |
| B-T2 | PASS | 真实 Worker 得到 1/3、1/3、1/2、0.4；255 与无有效代价 |
| B-T3 | PASS | 历史 M=2 A/B 各 4 行，正式身份与状态 |
| B-T4 | PASS | 1→2/2→1 分别计算，cell-set 摘要、样本数、特征、风险一致 |
| B-T5 | PASS | Worker `TRUNCATED`/`EMPTY_CORRIDOR`/`NO_VALID_COST`；错误来源身份拒绝 |
| B-T6 | PASS | A/B 来源隔离；仅冻结请求端点；无路径、reference cost 输入 |
| B-T7 | PASS | 双次 CSV 字节一致；拒绝覆盖；原目标不变；失败 staging 不发布 |
| B-T8 | PASS | 核心 Git 字节身份、Worker SHA、修改范围及必要回归 |
| `test_tag_ch2_risk_features` | PASS (1/1) | Debug CTest，`NDEBUG` 未定义 |

专项命令为 `python3 scripts/c4/tests/test_c4_2_b_risk_export.py ...`；结构化结果见 `TAG_CH2_C4_2_B_TEST_RESULT.json`。完整构建产物与临时日志位于 `/tmp/tag_ch2_c4_2_b_debug`，未纳入 Git。

## 6. Git 与依赖覆盖

正式入口为 C++ Worker、CMake 注册、Python 导出器及专项测试。以上项目自有依赖均纳入本阶段显式提交；正式栅格、Context、C3/L3 输入、导出目录和编译产物按规则保留在仓库外，并通过内容身份、路径与复现命令记录。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

本阶段未修改风险公式、C1/C2/C3验证器、历史证据或探索器。完整交付提交 SHA 与 `origin/main` 在提交后由最终交付回复记录；Git 提交不代表 GPT 源码验收通过。

## 7. 后续条件

C4-2-B 已形成可供 C4-2-C 独立验证的 A/B 正式离线导出；是否进入 C4-2-C 仍须用户与 GPT 审查。本任务不自动进入后续阶段。
