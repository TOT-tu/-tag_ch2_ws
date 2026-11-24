# TAG_CH2-C4-3-B 报告

状态：`C4_3_B_SELECTION_PROTOCOL_IMPLEMENTED_AND_TESTED`（`IMPLEMENTED_PENDING_GPT_REVIEW`）

选择协议身份：`aee7705019f76e21ce16aefc3c187412ef829f8dac6bae7a04c1b6fe5a798716`。协议语义载荷和 Markdown 说明分别见 `TAG_CH2_C4_3_SELECTION_PROTOCOL_V1.json` 与 `TAG_CH2_C4_3_SELECTION_PROTOCOL_V1.md`，两者均冻结 9 个计划位置，目标 M 分布为 M=2/M=3/M=4 各 3 个，最多每 episode 选择一个案例。

## 实现与边界

新增 `scripts/c4/c4_3_selection_protocol.py`，提供协议身份生成/校验、C4-3-A 兼容采集元数据内容核验、严格 C1 查询前特征提取及 `FIRST_STRICT_C1_VALID_MATCHING_TARGET_M` 选择函数。选择不读取参考代价、风险资格、查询结果或策略结果；它冻结采集事实，不授予参考数据或数据集资格。

新增 `TAG_CH2_C4_3_HISTORICAL_CAPTURE_INDEX_V1.json`，记录历史 M=2 和同一历史 Explorer session 的三个 M=3 Problem。历史 episode 语义身份无法恢复，字段保持未知；首个 M=3 问题保留 `BLOCKED_GRAPH_SOURCE_IDENTITY`，其余未核查状态不猜测补齐。当前新 episode 数和新选中案例数均为 0。

`TAG_CH2_OPEN_ISSUES.md` 新增 A-OPEN-1 至 A-OPEN-5，全部为 `OPEN`，依据 `19d24199f0b6acd5ad1f8d8c3cdbe0ecb265ab43` 与 `TAG_CH2-C4-3-A-PATCH-2 PARTIALLY_ACCEPTED`；没有把 C4-3-A 改写为完全关闭。

## B-T1—B-T6

执行命令：

```bash
python3 scripts/c4/tests/test_c4_3_b_selection_protocol.py \
  --protocol TAG_CH2_C4_3_SELECTION_PROTOCOL_V1.json \
  --historical-index TAG_CH2_C4_3_HISTORICAL_CAPTURE_INDEX_V1.json \
  --output TAG_CH2_C4_3_B_TEST_RESULT.json
```

| 测试 | 结果 | 证据类型 |
|---|---|---|
| B-T1 协议身份 | PASS | SYNTHETIC_TEST |
| B-T2 查询前首个匹配选择 | PASS | SYNTHETIC_TEST |
| B-T3 采集元数据内容绑定 | PASS | SYNTHETIC_TEST |
| B-T4 描述性变量与无结果依赖 | PASS | SYNTHETIC_TEST |
| B-T5 历史来源及排除边界 | PASS | HISTORICAL_REAL_DATA_OFFLINE_VALIDATION |
| B-T6 台账与阶段边界 | PASS | STATIC_REVIEW |

机器结果见 `TAG_CH2_C4_3_B_TEST_RESULT.json`。未启动 ROS、Docker、Nav2、Gazebo 或 Explorer，未发送 Action；真实新 pilot 仍为 `NOT_VERIFIED`，`DATASET_ADMISSION=NOT_GRANTED`。C4-1-C2 继续为 `BLOCKED_GRAPH_SOURCE_IDENTITY`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。C4-3-C 仍需在正式采集接入前核对真实运行器语义，不在本阶段执行或授权真实采集。
