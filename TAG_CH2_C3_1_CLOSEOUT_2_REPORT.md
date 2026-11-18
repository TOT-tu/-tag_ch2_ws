# TAG_CH2-C3-1-CLOSEOUT-2 交付报告

状态：`COMPLETE（正式交付，等待GPT源码审查）`

本阶段基于算法仓库 `main@6333a1136cbb4c71dc2d8496536e0010e2ddfed5` 开发；探索器保持 `tag-ch2-dev@37db975e0ec26cba504a194b0d5dad2a22d6d012`。未修改C1/C2历史证据、C++算法、原子发布机制或探索器源码，未启动ROS、Nav2、Gazebo或SLAM。

## 1. 修改文件

- `scripts/c3/reference_data.py`
- `scripts/c3/build_reference_dataset.py`
- `scripts/c3/tests/test_reference_data.py`
- `scripts/verification/validate_c3_reference.py`
- `TAG_CH2_C3_REFERENCE_DATA_FORMAT_V1.md`
- `TAG_CH2_C3_1_CLOSEOUT_2_REPORT.md`

## 2. F1—F4修复

### F1：Action状态与错误码

新增 `_mapped_execution_status()`，逐项镜像 `tag_ch2_nav2_planner_adapter.cpp::mapped()`；`validate_action_contract()`再将规范最终状态与原始终态/错误码交叉验证。`NO_VALID_PATH + ABORTED + 207`现在因映射为 `TIMEOUT`被拒绝；相同记录使用208时通过可信失败合同。

采用的状态合同：

| 最终状态 | 原始Action合同 |
|---|---|
| `SUCCESS` | `SUCCEEDED + error_code 0`，有效非空路径 |
| `NO_VALID_PATH` | 当前明确可信组合为 `ABORTED + 208` |
| `TIMEOUT` | 原始 `TIMEOUT`、`ABORTED + 207`，或生命周期超时锁定后确认的取消终态 |
| `ACTION_FAILED` | `REJECTED`、`SERVER_UNAVAILABLE`、一般Planner失败码，或203—206端点错误的C3归类 |
| `CANCELED` | 原始 `CANCELED`终态 |
| `INVALID_RESULT` | 原始执行映射为成功，但受控结果合同判定无效；不提升为有限参考代价 |

`NO_VALID_PATH`仅表示指定地图/请求/配置下规划器未返回有效路径，不表示理论不可达。

### F2：cleanup枚举

共享Action合同按实际C++枚举处理：

- `0 / NOT_REQUIRED`：可信正常终态允许；
- `3 / CONFIRMED`：仅接受生命周期超时锁定、取消终态已确认且其他终态字段完整的记录；
- `1 / CANCEL_PENDING_HANDLE`、`2 / CANCEL_REQUESTED`、`4 / UNCONFIRMED`：均拒绝作为可信完成状态。

因此合法SUCCESS保持 `cleanup=0`；仅把它改为1会明确失败。测试中的 `cleanup=3` 使用 `TIMEOUT + CANCELED + terminal confirmed` 的完整合成生命周期组合，不以单一整数取得PASS。

### F3：N8路径字段

`make_failed_fixture()`现在同步设置：`path_validity=INVALID`、`path_point_count=0`、空 `raw_path`，并将折线长度、路径首尾、端点偏差、精化长度、参考代价及统一代价全部置空。验证器要求成功记录点数等于实际路径长度；无路径/超时/取消/一般失败记录不得保留任何可解释为成功路径或有限精化代价的字段。

N8按三步执行：合法 `SYNTHETIC_TEST + NO_VALID_PATH`诊断通过；只翻转为SUCCESS时因终态/错误码映射冲突失败；只把无路径点数改为3时因残留路径字段失败。

### F4：真实与合成来源

离线 `evidence` 诊断允许 `SYNTHETIC_TEST`，并在JSON输出中保留 `evidence_type` 与 `formal_evidence_qualification=NOT_GRANTED`。`validate_full()`和数据集生成器均显式要求 `REAL_ROS_VERIFIED`；检查发生在attempt重建与provenance对比之前，因此合成来源负例确实因来源等级被拒绝，而不是偶然命中摘要差异。

该标签只是既有来源等级，不能独立证明历史ROS运行真实性；完整验证仍执行C1、Context、run登记、request、audit、路径、代价及provenance绑定。

## 3. validation_report一致性

新增发布末端 `validate_validation_report()`，在报告生成后及不可覆盖发布后的回读阶段检查：普通文件、矩阵ID、`C2_SAMPLE_DERIVED`、`FULL_EVIDENCE_VERIFIED/PASS`和 `NOT_GRANTED_IN_C3_1`。没有改变manifest摘要集合、manifest自哈希规则、两层验证或 `renameat2(RENAME_NOREPLACE)`流程。

## 4. C2-1—C2-14验收矩阵

统一执行命令：

```bash
bash scripts/verification/run_c3_1_checks.sh \
  /home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02/problem_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478 \
  /home/robot/TAG_CH2_C2_3_VERIFY_20261117/run/contexts/reference_context_3cfa9830e6b410c803c083dafffee0404227ab30b5fe1edf2e3ef20fa729d1bb \
  /home/robot/TAG_CH2_C2_3_VERIFY_20261117 \
  /tmp/tag_ch2_c3_1_closeout_2_build/test_tag_ch2_cost_model_golden
```

| 编号 | 验证内容 | 结果 |
|---|---|---|
| C2-1 | 真实SUCCESS、code 0、cleanup 0 | PASS |
| C2-2 | NO_VALID_PATH + ABORTED + 207 | PASS（按预期拒绝：状态/错误码不一致） |
| C2-3 | NO_VALID_PATH + ABORTED + 208 | PASS（可信失败合同通过） |
| C2-4 | 合法SUCCESS仅改cleanup 1 | PASS（按预期拒绝：cleanup未完成） |
| C2-5 | TIMEOUT锁定、取消终态确认、cleanup 3 | PASS |
| C2-6 | N8合法合成失败attempt | PASS（仅合成诊断） |
| C2-7 | N8只翻转SUCCESS | PASS（按预期拒绝：终态冲突） |
| C2-8 | 无路径记录残留非零点数 | PASS（按预期拒绝：路径字段冲突） |
| C2-9 | SYNTHETIC_TEST尝试完整验证 | PASS（按预期拒绝：来源等级不足） |
| C2-10 | 原C2-3真实证据完整验证 | PASS，仍不授予L3 |
| C2-11 | 原C3-1 T1—T7 | PASS |
| C2-12 | C++黄金样例 | PASS，CTest 1/1 |
| C2-13 | 原矩阵ID稳定性 | PASS |
| C2-14 | 原子发布与formal禁用 | PASS |

Debug构建使用：

```bash
cmake -S src/tag_ch2_path_refinement \
  -B /tmp/tag_ch2_c3_1_closeout_2_build \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build /tmp/tag_ch2_c3_1_closeout_2_build \
  --target test_tag_ch2_cost_model_golden -j2
ctest --test-dir /tmp/tag_ch2_c3_1_closeout_2_build \
  -R '^test_tag_ch2_cost_model_golden$' --output-on-failure
```

结果为1/1 PASS；实际测试编译参数含 `-g`，未定义 `NDEBUG`。日志位置：

```text
/tmp/TAG_CH2_C3_1_CLOSEOUT_2_20261118/run_c3_1_checks.log
/tmp/TAG_CH2_C3_1_CLOSEOUT_2_20261118/ctest_golden.log
/tmp/TAG_CH2_C3_1_CLOSEOUT_2_20261118/test_flags.log
```

本轮新增证据属于 `STATIC_REVIEW` / `SYNTHETIC_TEST`；C2-3输入保留其既有 `REAL_ROS_VERIFIED`来源标记，但本轮没有重新执行真实ROS实验。

## 5. 数据回归

```text
reference_matrix_id = 9251eb3412af0561e386f59be98ec877160325c6c3984abf3716180eac5f6d6a
structure_status = PASS
verification_level = FULL_EVIDENCE_VERIFIED
full_evidence_status = PASS
dataset_status = C2_SAMPLE_DERIVED
l3_qualification = NOT_GRANTED_IN_C3_1
```

结果与CLOSEOUT-1一致，身份算法未修改。

## 6. Git运行依赖覆盖

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式入口仍为 `build_reference_dataset.py`、`validate_c3_reference.py` 和 `run_c3_1_checks.sh`；本轮修改的Action合同、验证器、测试、格式说明和本报告均纳入同一提交。既有C1 loader、C2 Context验证器、C++ golden测试和CMake注册已由基准提交跟踪。仓库外仅保留身份已记录的C1/C2原始证据、临时Debug构建和测试日志；没有正式流程依赖仓库外自编写脚本。

## 7. 未验证边界

- 本轮仅完成离线测试与静态源码核查，未重新运行Nav2。
- 未授予L3；严格在线地图同源仍为 `NOT_VERIFIED`。
- C3-2正式不可变attempt目录尚未实现。
- 不证明历史ROS运行期间不存在未记录的外部操作。

Git提交为本报告所在的算法仓库 `main` 提交；完整SHA、远程HEAD和推送后工作区状态在最终交付回复中记录。探索器仓库未修改。
