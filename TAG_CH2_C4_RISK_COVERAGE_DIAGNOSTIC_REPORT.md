# TAG_CH2-C4-RISK-COVERAGE-DIAGNOSTIC

## 状态与边界

`COMPLETE（正式交付，等待GPT审查）`

本轮仅对既有21个C1固定Problem执行离线风险覆盖诊断。未启动ROS/Gazebo/Explorer，未发送
`ComputePathToPose`或`NavigateToPose`，未生成新参考批次，未修改风险公式、候选集合或资格门禁。

`evidence_scope=RISK_COVERAGE_DIAGNOSTIC`、`risk_input_policy=ORIGINAL_FROZEN_INPUT`、
`formal_risk_qualification=NOT_GRANTED`、`dataset_admission=NOT_GRANTED`。

## 实际规模汇总

| M | Problem数 | 已诊断关系 | VALID | TRUNCATED | 其他无效 | 完整风险Problem |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 2 | 2 | 2 | 0 | 0 | 2 |
| 2 | 5 | 20 | 20 | 0 | 0 | 5 |
| 5 | 5 | 125 | 80 | 45 | 0 | 0 |
| 6 | 3 | 108 | 86 | 22 | 0 | 1 |
| 7 | 6 | 294 | 294 | 0 | 0 | 6 |
| **合计** | **21** | **549** | **482** | **67** | **0** | **14** |

`NOT_RUN_RELATION_COUNT=0`。关系微平均有效比例为 `482/549=0.8779599271`，Problem宏平均有效比例为
`0.8851851852`；两者未混用。

实际执行分组、逐关系记录和机器汇总见
`TAG_CH2_C4_RISK_COVERAGE_DIAGNOSTIC_ARTIFACTS/`。

## 输入复验与C++风险计算

诊断入口为 [`scripts/c4/c4_risk_coverage_diagnostic.py`](/home/robot/tag_ch2_ws/scripts/c4/c4_risk_coverage_diagnostic.py)。
每个Problem均经严格C1 loader读取，复核Problem ID、Manifest SHA、地图身份、几何、候选、M/K及M²合法有向关系，
随后调用现有`tag_ch2_risk_export_worker`计算Policy A全部关系。所有原始Problem文件只读。

执行环境：

- Docker：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- Worker SHA-256：见`diagnostic_configuration.json`
- 诊断启动时算法Git HEAD：`b1c0697802ae80837ebe15b2ff26664555a89136`；本轮只读trace投影与回归断言在工作区修改，实际源码SHA-256逐文件记录于`diagnostic_configuration.json`，并随本次提交绑定。

EP03、EP05、EP06和EP01_M5与既有Policy A CSV逐关系比较，状态、走廊单元数和有效Cost样本数全部一致。
比较结果见`existing_reference_comparison.json`。

EP01 M=5严格复现：`VALID=16`、`TRUNCATED=9`。9条截断关系恰为所有涉及目标5的有向关系：
`0→5,1→5,2→5,3→5,4→5,5→1,5→2,5→3,5→4`；其边界裕量为约`-0.375 m`。

M≥5且全部关系有效的Problem身份：

- M=6：`5c89279c049f489df323e11f6dfe368da81993a2ba608c37ce936598c38e37ac`
- M=7：`73424c9c765d2b6b791379f40a003f0ebd801f8b90c9b038141feff235867432`、
  `0db9ef2eac6c025763920f6f6641439c0070b169d97dfe80c001ff6dc5d48168`、
  `cf6492ffe6e068c44c7d85f57048e84aa1546a342a7001d8130b0191f01d9269`、
  `7b66cbee59b39f104d51b062b5be10b21ac967d3fdb9f947abf642d88491a802`、
  `023056a195b6fde5504d4c44e82db764676506de676e19fb70e5870dfd94722f`、
  `fb168cdb054d8658231c466bb1c81a8077e8cfd5c4268f36b4c2b0216dcb6cc2`。

这些仅是诊断结果，不自动选择新的研究案例或授予风险资格。

## 边界与Costmap覆盖

使用每个Problem的实际地图origin、resolution、width、height和origin_yaw，将端点转换到地图局部坐标，计算
端点最小有符号边界距离及`boundary_margin=min_distance-half_width`。独立几何预期与C++状态一致：
`549/549`，不一致`0`。这证明当前样本中的TRUNCATED主要与端点/连续走廊接近或越过地图边界一致；它不是把Python结果替代C++状态。

有效关系的Costmap覆盖度（TRUNCATED不计入）为：

- 样本数：482；最小/四分位数/中位数/均值/最大值：`0.043375 / 0.263859 / 0.536021 / 0.494863 / 1.0`。
- 区间计数：`[0,0.25)=114`，`[0.25,0.50)=109`，`[0.50,0.75)=163`，`[0.75,1.00]=96`。
- `VALID_BUT_LOW_COST_COVERAGE`（仅描述性地定义为覆盖度<1）为475条；不改变VALID资格。
- `NO_VALID_COST=0`；TRUNCATED的67条覆盖度保持缺失。

## 生产风险降级核查

离线生产Evaluator现通过只读投影输出实际`DecisionResult.selection_trace`。EP01_M5 Policy A分别回放
`ONE_STAGE_ADAPTIVE`和`TWO_STAGE_OURS`（`Bq=8,Bdp=32,seed=7`），输出见
`risk_fallback_trace.jsonl`。两种策略均在Phase 2观察到候选`4→5`风险缺失，生产trace给出
`candidate_risk_validity=false`、`missing_or_invalid_risk_relations=[[4,5]]`、`mode=SENSITIVITY_ONLY`，
并在后续同一周期继续保持该模式。

最小合成回归实际调用`select_next_query()`，验证：

1. Phase 2候选风险缺失触发`SENSITIVITY_ONLY`；
2. 同一决策周期恢复完整风险输入后仍保持降级；
3. 仅非候选关系风险无效不触发降级。

结构化结果见`risk_fallback_validation.json`；回归输出见`risk_fallback_test_output.txt`。

## 测试验收矩阵

| 项目 | 实际命令/断言 | 证据 | 状态 |
|---|---|---|---|
| RC-T1 | `python3 scripts/c4/c4_risk_coverage_diagnostic.py ...`；21个Problem严格读取，全部M²关系无重复/遗漏 | `diagnostic_summary.json`, `risk_coverage_problem_summary.csv` | PASS |
| RC-T2 | 同上；C++ Worker实际执行549条；四个历史案例逐关系比较 | `existing_reference_comparison.json` | PASS |
| RC-T3 | 独立地图边界几何复算与CSV统计；549/549状态一致 | `risk_coverage_relation_details.csv`, `risk_coverage_by_M.csv` | PASS |
| RC-T4 | EP01生产Evaluator selection trace + `test_tag_ch2_query_selection`；降级触发、持久性、非候选反例 | `risk_fallback_validation.json`, CTest | PASS |
| Debug构建/回归 | `cmake --build /tmp/tag_ch2_d0_build -j2`; `ctest --test-dir /tmp/tag_ch2_d0_build --output-on-failure` | 16/16 CTest；关键目标编译命令无`NDEBUG` | PASS |

## 结论与方法学边界

1. EP01 M=5的9条截断不是孤立现象：M=5的5个Problem均为`80/125 VALID`；M=6另有2/3个Problem部分截断。M=7在本批次全部有效，不能据此宣称M增大必然导致缺失。
2. 本批次所有67条TRUNCATED均与独立端点边界裕量判定一致，边界位置是主要可核查原因；仍不把几何诊断提升为风险模型因果证明。
3. 完整风险输入要求明显限制M=5案例（0/5完整）及部分M=6案例（1/3完整）的可用性，但M=7本批次为6/6完整；这反映当前采样/地图边界组合，不是规模定律。
4. 生产降级在Phase 2当前候选集中出现至少一条缺失/无效风险时触发，并在同一决策周期保持；非候选关系的缺失不会单独触发。
5. Costmap覆盖度在VALID关系中仍较分散，且严格SOURCE_MAP_ASSOCIATION、真实在线风险有效性、D1/D2实验和数据集准入均未验证/未授权，需由GPT审定方法学边界。

## 交付边界

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式诊断入口、C++ trace只读投影、测试和小型结构化证据均纳入本次提交；原始Problem/地图、Docker镜像和构建产物留在仓库外，并在配置及报告中记录身份。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`。

真实运行计数：`REAL_ROS_ENVIRONMENT_STARTS=0`、`COMPUTE_PATH_SUBMISSIONS=0`、`NAVIGATE_TO_POSE_SUBMISSIONS=0`。
本轮不自动进入D1/D2或新的参考计算。
