# TAG_CH2-D0-EVAL-CLOSEOUT

## 状态

`COMPLETE（正式交付，等待GPT审查）`

本阶段仅完成离线技术验证；没有启动 Docker/ROS/Gazebo/Explorer，没有发送
`ComputePathToPose` 或 `NavigateToPose`，没有生成新 C1 或参考批次，也没有授予
`DATASET_ADMISSION`、D1 或 D2 资格。

## 关闭的 DE-OPEN 项

| 项 | 实际关闭内容 | 证据 |
|---|---|---|
| DE-OPEN-1 | 有限预算策略只通过 `FixedReferenceDecisionOracle` 取得被请求关系；零/非零预算隐藏未查询参考关系隔离通过。 | `scripts/d_eval/d_eval_closeout_checks.py`；各案例 `evaluation_validation.json` |
| DE-OPEN-2 | 每次新查询前保留至少一个工作矩阵重优化 DP 预算单位；Bq=0、Bdp=0 和低预算均不提交查询。 | closeout checks；`dp_budget_trace.jsonl` |
| DE-OPEN-3 | 参考最优值由固定首目标数值枚举得到，tie set、decision loss、查询/DP/缓存计数和结构化输出复验已实现。 | `reference_answer.json`、`strategy_runs.csv`、`evaluation_validation.json` |
| DE-OPEN-4 | 记录策略总耗时、DP耗时、Oracle回放耗时、参考评价耗时和非DP/非Oracle耗时；真实 Nav2 查询时间为 `NOT_MEASURED`。 | `evaluation_configuration.json`、CLI 输出字段 |
| DE-OPEN-5 | manifest 驱动的 M/K 输入、关系完整性、输入摘要绑定和部分风险诊断模式已实现。EP03、EP06 与 EP01_M5 均完成离线技术验证。 | 各案例 `*_input_validation.json` 和 `evaluation_summary.json` |

## 实现摘要

- `run_manual()` 不再直接读取完整参考矩阵作为策略输入；查询由带来源身份、重复关系和查询预算检查的 `FixedReferenceDecisionOracle` 统一完成。
- 查询前检查 `dp_solver_count >= B_dp`，避免在没有重优化额度时提交查询。
- 独立参考评价使用每个合法首目标的数值最小值和 tie epsilon 重建 tie set，不复用某个策略选择结果作为“最优”。
- C++ CLI 输出预算计数、缓存计数、分项耗时和决策模式；Python 编排记录输入、源码和 evaluator 二进制摘要，并在运行前后拒绝摘要不一致。
- EP01_M5 的风险输入明确为 `PARTIAL_RISK_DIAGNOSTIC_INPUT`；生产 `RISK_ONLY` 入口因缺失动态风险而拒绝，不通过手工字段伪造资格。

## 测试验收矩阵

| 测试 | 实际命令 | 结果 | 证据 |
|---|---|---|---|
| T1 离线 evaluator 单测 | `ctest --test-dir /tmp/tag_ch2_d0_build -R test_tag_ch2_offline_evaluator --output-on-failure` | PASS | CTest 1/1；目标为 Debug 构建 |
| T2 Python 准备/拒绝/重现性及篡改输入摘要 | `python3 scripts/d_eval/test_d_eval.py --evaluator /tmp/tag_ch2_d0_build/tag_ch2_offline_strategy_evaluator` | PASS | 输出 `DE-T5 ... PASS`；篡改 prepared input 被 `PREPARED_INPUT_HASH_MISMATCH` 拒绝 |
| T3 隐藏参考、零预算、查询唯一性和计时 | `python3 scripts/d_eval/d_eval_closeout_checks.py ... EP03` 及 `... EP01_M5` | PASS | `TAG_CH2_D0_EVAL_CLOSEOUT_ARTIFACTS/checks/` |
| T4 多案例技术矩阵 | `d_eval_prepare_input.py` + `d_eval_run.py`，分别 EP03、EP06、EP01_M5 及历史 M2 | PASS | 各案例 `evaluation_summary.json` 与 `evaluation_validation.json`，均 42 runs |
| EP01 风险边界反例 | evaluator `RISK_ONLY --query-budget 1 --dp-budget 32` | PASS（按预期拒绝） | `checks/ep01_risk_only_rejection.json` |

构建命令为 `cmake -S src/tag_ch2_path_refinement -B /tmp/tag_ch2_d0_build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON`，随后仅构建
`test_tag_ch2_offline_evaluator` 和 `tag_ch2_offline_strategy_evaluator`。对
`compile_commands.json` 中的 evaluator 与测试目标逐项检查，`-DNDEBUG` 均未定义。
仓库全量构建仍有基线之外的 `test_tag_ch2_grid_geometry` 链接错误（缺少 `main`）；
本阶段目标未触及该测试，目标构建和受影响 CTest 均通过，错误未被隐瞒。

EP03、EP06 的七策略计数为 `1,1,8,8,8,8,8`；EP01_M5 因部分风险输入不执行
`RISK_ONLY`，其余策略计数为 `1,1,10,10,0,10,10`。所有运行的查询数不超过
`B_q`，额外 DP 单位不超过 `B_dp`，重复查询和输出 JSON/CSV 重解析通过。

## 案例和科学边界

- EP03、EP06：`M=2,K=2`，风险技术输入完整。
- EP01_M5：`M=5,K=4`，A/B 风险文件各 25 行但只有 16 行 VALID；因此仅作
  部分风险诊断输入，未授予风险就绪、数据集准入或论文统计资格。
- 所有评价均为 `TECHNICAL_VERIFICATION` / `SYNTHETIC_TEST`，不等同于真实在线
  Nav2 能力。`REAL_NAV2_QUERY_TIME=NOT_MEASURED`。

## 证据和依赖覆盖

小型结构化原始/派生证据及 SHA-256 清单位于
`TAG_CH2_D0_EVAL_CLOSEOUT_ARTIFACTS/`；外部 C1/参考输入只保留路径和 SHA-256，
未复制大型地图、ROS 日志或构建产物。

正式入口包括离线 evaluator C++ 源码、`scripts/d_eval/` 编排器、案例 manifest、
closeout 检查脚本和本报告/证据。它们均纳入本次 Git 提交；Docker/ROS 系统依赖
属于外部依赖并以既有 `TAG_CH2_BUILD_ENV.md` 记录。结论：

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`

## 未解决事项

`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`、
真实 ROS/Nav2 运行能力及 D1/D2 正式实验仍未验证/未授权。D0-EVAL 关闭不自动
进入后续阶段。
