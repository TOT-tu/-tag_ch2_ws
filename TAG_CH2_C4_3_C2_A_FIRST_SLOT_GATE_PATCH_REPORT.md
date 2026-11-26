# TAG_CH2-C4-3-C2-A-FIRST-SLOT-GATE-PATCH

## 状态

`COMPLETE（离线首槽门禁修复完成，等待GPT源码审查）`

本轮严格保持：

```text
GAZEBO_ENVIRONMENT_START_COUNT = 0
EXPLORER_START_REQUEST_COUNT = 0
FORMAL_PILOT_EPISODE_COUNT = 0
REAL_FORMAL_CAPTURE_VERIFICATION = NOT_RUN
DATASET_ADMISSION = NOT_GRANTED
SOURCE_MAP_ASSOCIATION = NOT_VERIFIED
REAL_PILOT_EXECUTION_AUTHORIZED = NO
```

## 修改摘要

### FP-A：最终episode与Problem资格

新增 `qualify_episode()`，在容器删除和进程清理完成后，根据实际运行摘要、Stop/Action状态、限制、窗口、来源观察和清理事实计算最终资格。资格随后写入 `episode_qualification.json`，传递给 `records_from_capture()` 和 `selection.select_problems()`；不再把容器内 `real_execution_summary.json` 单独视为最终资格。

新增三层配置重新计算：deployment、episode、problem。Problem层实际调用 `validate_problem_configuration()`；配置层由 `evaluate_effective_configuration()` 根据各层事实重算，不直接信任 `overall_configuration_match=true`。失败episode、配置错误和非目标M均保留诊断，但不得入选。

### FP-B：完整原始来源重建

`validate_pilot_freeze.py` 在存在正式episode根目录时从 `c1_export/capture_events.jsonl`、实际Problem源文件、metadata、effective configuration和episode qualification重建记录，再执行严格C1、配置和选择复算。若正式非空记录没有可重建的attempt根目录，直接拒绝。外层文件摘要通过不再替代源事件和Problem语义复验。

### FP-C：首槽分段与恢复

`c4_3_run_pilot_capture.py` 新增：

- `--execution-mode first-slot`：只运行PILOT-01，写入 `checkpoints/first_slot/`，不发布最终selection目录，其余slot保持待授权。
- `--execution-mode resume-remaining`：要求批次manifest、首槽检查点SHA及 `gpt_review_authorization.json` 三者一致；不能用任意字符串作为GPT验收锚点；不会重跑PILOT-01。
- 批次manifest持久化唯一 `pilot_batch_id`、九slot、各slot唯一run_id、算法SHA、开发仓库HEAD、冻结源码revision及部署身份。

Explorer开发仓库与冻结部署源码已分离：

```text
开发仓库HEAD：b56ffa855ab2cfe9ee8143a038672900cb43c3bc
冻结源码副本：/home/robot/TAG_CH2_FRONTIER_FROZEN_SOURCE_37db975e
冻结副本HEAD：37db975e0ec26cba504a194b0d5dad2a22d6d012
部署source revision：37db975e0ec26cba504a194b0d5dad2a22d6d012
冻结副本状态：CLEAN
```

冻结副本由本地Git clone创建并以detached HEAD检出，未重建Explorer。

## 强制验收映射与测试

| requirement_id | production_entrypoint | 实际测试 | 实际结果 |
|---|---|---|---|
| FP-T1 | `validate_problem_configuration`、`evaluate_effective_configuration` | 有效Problem通过；篡改配置文件但保留metadata声明时由生产配置复验拒绝 | PASS |
| FP-T2 | `qualify_episode` → `records_from_capture` → `selection.select_problems` | 正常运行事实获得PASS；Stop失败事实获得FAIL并阻止资格 | PASS |
| FP-T3 | `validate_pilot_freeze`原始事件重建 | 两个成功事件中删除一个派生记录，重算外层摘要；文件摘要PASS后仍以`FROZEN_RECORD_SOURCE_MISMATCH`拒绝 | PASS |
| FP-T4 | `validate_pilot_freeze` → `validate_problem_configuration` | 修改源Problem配置并重算外层摘要；以`PROBLEM_CONFIGURATION_REVALIDATION_FAILED`拒绝 | PASS |
| FP-T5 | `orchestrate_slots`、`first-slot`、`validate_resume_authorization` | 首槽调用仅`[PILOT-01]`，无最终selection；无效anchor以`FIRST_SLOT_ANCHOR_MISMATCH`拒绝恢复 | PASS |
| FP-T6 | `navigation_readiness_failures`、`evaluate_effective_configuration`及冻结源码身份检查 | 时钟停止被识别为`CLOCK_NOT_ADVANCING`；部署层事实不匹配导致配置失败；冻结副本身份独立核对 | PASS |

实际执行命令：

```bash
python3 scripts/c4/tests/test_c4_3_c2_a_first_slot_gate_patch.py
python3 scripts/c4/tests/test_c4_3_c2_a_source_identity_gate.py
python3 scripts/c4/tests/test_c4_3_c2_a_new_pilot_capture.py
python3 scripts/c4/tests/test_c4_3_c2_a_exporter_recovery.py
python3 scripts/c4/tests/test_c4_3_c2_a_pilot.py
python3 -m py_compile scripts/c3/run_c4_1_c1_real_capture.py scripts/c4/*.py
```

以上均实际退出0。FP专项结果和必要小型证据见：

`TAG_CH2_C4_3_C2_A_FIRST_SLOT_GATE_PATCH_ARTIFACTS/`

目录内小型结构化证据的逐项SHA-256由
`TAG_CH2_C4_3_C2_A_FIRST_SLOT_GATE_PATCH_ARTIFACTS/evidence_sha256_inventory.json`
记录；清单本身不纳入自身摘要计算。

历史SC/NP/ER/PA回归作为直接受影响回归执行；本轮没有重新运行ROS构建或仿真。

## 资格与正式准入边界

非空测试使用历史严格C1 Problem只读副本，合成运行事实统一标记 `SYNTHETIC_TEST_ONLY`，验证记录1条、选择1条。该结果证明生产离线调用链和反例门禁，不授予真实Pilot或数据集资格。

正式参考准入仍要求真实完整批次和真实证据；本轮不执行参考查询、风险导出、真实Explorer启动或任何Nav2 Action。

## Git完整性

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

本轮项目自有生产脚本、验证器、专项测试、CTest注册、报告、台账及小型结构化证据均纳入算法仓库Git。冻结Explorer源码副本、历史Problem、Docker镜像、真实地图、完整运行日志和构建产物属于仓库外外部输入，路径、SHA、复现条件和身份已记录；Explorer仓库本轮未修改。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`

## 未验证事项

- 真实首槽仍未运行；
- 真实九slot批次与正式selection未生成；
- 严格地图同源仍为`NOT_VERIFIED`；
- C4-3-C2-B及后续参考/风险阶段未授权。

下一步：`GPT_SOURCE_REVIEW_REQUIRED`，不自动执行首槽。
