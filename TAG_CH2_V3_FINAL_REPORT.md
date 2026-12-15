# TAG_CH2 V3 Competition-Sensitivity Development — Final Report

任务：`TAG_CH2-V3-A-C-COMPETITION-SENSITIVITY-DEVELOPMENT`
状态：`COMPLETE（离线开发与评价完成；无真实 ROS 运行）`
日期：2026-12-15（Asia/Shanghai）

## 阶段恢复点

| 阶段 | 提交 | 内容 | 验证 |
|---|---|---|---|
| V3-A | `dc2b38a5f043be31af3f2740e9bb1fd8ddb6d9fd` | competition structure、provenance、directed relation classification | 4/4 专项测试；远端核对 |
| V3-B | `0269c73260c8831286a5c055538dcac96904d57b` | formal V3 selector、incumbent/competitor roles、ablations、history parity | 19/19 CTest；800/800；208/208；远端核对 |
| V3-C | `67370c087c00b9b5e743ab2a0dd892b95660d57b` | offline evaluator evidence projection and legacy schema compatibility | 19/19 CTest；1040 offline runs；远端核对 |

最终 V3-C 结果与报告将在本次 final closeout 提交后与上述实现共同保留；没有修改 `main`。

## 最终判定

- `IMPLEMENTATION_VERIFIED_OFFLINE: PASS`
- `HISTORICAL_V1_V2_PRESERVATION: PASS`（800 条旧回归、208 条 V1/V2 语义对照均零 mismatch）
- `V3_COVERAGE: PASS`（26 Problems × 8 strategies × 5 budgets = 1040/1040）
- `LEAKAGE_NEGATIVE_TEST: PASS`
- `REAL_ROS_EVIDENCE: NOT_RUN`（按合同禁止）
- `METHOD_SUPERIORITY: NOT_PROVEN`
- `STRICT_OPTIMALITY_ONLINE: NOT_CLAIMED`

V3 在离线冻结集合上呈现预算依赖的混合结果：Bq=1/2/6 部分指标有改善，Bq=3 反而退化；正式 V3 full 相对 V2 的 paired beneficial/harmful 分别为 16/16，不能批准“稳定优于 V2”的结论。V3 作为独立候选策略及消融已完成离线证据交付，但不自动进入真实 ROS 或正式论文实验。

## 交付文件

- 阶段报告：`TAG_CH2_V3_A_REPORT.md`、`TAG_CH2_V3_B_REPORT.md`、`TAG_CH2_V3_C_REPORT.md`。
- 逐项矩阵：`TAG_CH2_V3_TEST_MATRIX.md`。
- 评价 runner/test：`scripts/experiment1_2/v3_competition_offline_evaluation.py`、`scripts/experiment1_2/test_v3_competition_offline_evaluation.py`。
- 独立证据目录：`TAG_CH2_V3_COMPETITION_EVALUATION_20261215/`。

本轮结束，不自动启动下一轮 Bookstore、真实导航或论文正式采样。
