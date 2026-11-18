# TAG_CH2-C3-1-CLOSEOUT-1 交付报告

状态：`COMPLETE（C3-1 CLOSEOUT已交付）`

最终结论：`C3_1_REFERENCE_DATA_VALIDATION_CLOSED`

本结论不授予L3。当前四关系样本仍为 `C2_SAMPLE_DERIVED`，资格固定为 `L3_NOT_GRANTED_IN_C3_1` / `NOT_GRANTED_IN_C3_1`。

## 1. 修复范围

- `scripts/c3/reference_data.py`：以 `run_result.controlled_queries` 作为attempt登记权威来源，拒绝重复request、重复/未登记audit、relation index或query ID错绑；将request统一代价参数按binary64精确语义绑定到C1冻结配置；补齐Action终态、Planner错误码、cleanup、H0/恢复和可信失败合同；生成逐关系只读历史attempt provenance。
- `scripts/verification/validate_c3_reference.py`：分离 `STRUCTURE_VERIFIED` 与 `FULL_EVIDENCE_VERIFIED`；结构层验证正式文件摘要、字段类型、M²顺序/覆盖、provenance内部绑定、矩阵身份及逐格确定性；完整层重新加载C1、Context和C2-3证据并逐字段重建，证据不可用时返回 `EVIDENCE_UNAVAILABLE` 和非零退出码。
- `scripts/c3/build_reference_dataset.py`：发布前依次执行结构与完整证据验证；全部文件和staging目录落盘后使用Linux `renameat2(RENAME_NOREPLACE)`发布，再fsync父目录并回读验证。已有目标不会被覆盖，失败只清理本次staging；`--formal`仍被拒绝。
- `scripts/c3/tests/test_reference_data.py` 与 `scripts/verification/run_c3_1_checks.sh`：落实T1—T7，负例检查具体失败类别；N8使用明确的 `SYNTHETIC_TEST`可信失败attempt后只翻转成功状态，N9实际向 `NOT_APPLICABLE` 数值格写入 `1.0`并同步摘要。
- `TAG_CH2_C3_REFERENCE_DATA_FORMAT_V1.md`：补充两层验证语义和历史只读attempt provenance字段；矩阵身份算法未改变。

## 2. 验证语义与证据边界

`STRUCTURE_VERIFIED`只证明当前目录中manifest、四个正式被摘要文件、主边表、两份矩阵和provenance的内部完整性及语义一致性。`FULL_EVIDENCE_VERIFIED`进一步证明当前提供的严格C1问题、受控Context和C2-3文件能够重建相同的四条关系、路径代价、attempt与provenance。

这仍不能独立证明历史ROS运行期间不存在未记录的外部操作。本阶段没有启动ROS、Nav2、Gazebo或SLAM，也没有提交规划Action。

Provenance记录：problem/context/证据源、`run_result.json` SHA-256，以及每条关系的relation index/identity、`HISTORICAL_C2_3_READONLY_DERIVED` attempt ID、request/audit相对引用和SHA-256、双方query ID、成功路径规范XY摘要。该ID不是C3-2正式attempt ID。

## 3. 测试验收矩阵

统一命令：

```bash
bash scripts/verification/run_c3_1_checks.sh \
  /home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02/problem_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478 \
  /home/robot/TAG_CH2_C2_3_VERIFY_20261117/run/contexts/reference_context_3cfa9830e6b410c803c083dafffee0404227ab30b5fe1edf2e3ef20fa729d1bb \
  /home/robot/TAG_CH2_C2_3_VERIFY_20261117 \
  /tmp/tag_ch2_c3_1_closeout_build/test_tag_ch2_cost_model_golden
```

| 项目 | 结果 | 实际覆盖 |
|---|---|---|
| T1 / `STRUCTURE_VALIDATION` | PASS | 四关系、四正式文件SHA、provenance、完整验证、四路径独立复算、C++黄金、固定矩阵ID、无L3 |
| T2 / `MANIFEST_AND_PROVENANCE` | PASS | 未更新摘要的provenance篡改、更新摘要后的attempt/path绑定篡改、原audit内容摘要变化、`EVIDENCE_UNAVAILABLE` |
| T3 / `REQUEST_ACTION_ATTEMPT_BINDING` | PASS | binary64统一代价变化、Planner code/cleanup矛盾、run登记错绑、重复request |
| T4 / `N8_CORRECTED` | PASS | 合法合成失败attempt先通过；只翻转status后因终态/code/path合同冲突被拒绝 |
| T5 / `N9_CORRECTED` | PASS | `(0,0)`无效格写 `1.0`且更新摘要后由矩阵语义拒绝；失败边有限代价被拒绝 |
| T6 / `ATOMIC_NOREPLACE` | PASS | 正常发布/回读、已有目标不变、双进程竞争仅一方成功、无效证据无目标、staging非正式数据集、formal禁用 |
| T7 / 阶段检查入口 | PASS | 更新并实际执行现有 `run_c3_1_checks.sh`；仓库无C3-1统一stage清单，未调用不存在的stage ID |
| `INDEPENDENT_COST_REGRESSION` | PASS | Debug构建的C++ golden测试1/1；Python/C++黄金样例逐项一致 |
| `MATRIX_ID_STABILITY` | PASS | `9251eb3412af0561e386f59be98ec877160325c6c3984abf3716180eac5f6d6a` |
| `FORMAL_PUBLICATION_DISABLED` | PASS | `--formal`确定性拒绝 |

Debug构建命令：

```bash
cmake -S src/tag_ch2_path_refinement -B /tmp/tag_ch2_c3_1_closeout_build \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build /tmp/tag_ch2_c3_1_closeout_build \
  --target test_tag_ch2_cost_model_golden -j2
ctest --test-dir /tmp/tag_ch2_c3_1_closeout_build \
  -R '^test_tag_ch2_cost_model_golden$' --output-on-failure
```

结果为1/1 PASS；目标 `flags.make` 为 `-g` 且没有定义 `NDEBUG`。完整本地日志位于：

```text
/tmp/TAG_CH2_C3_1_CLOSEOUT_1_20261118/run_c3_1_checks.log
/tmp/TAG_CH2_C3_1_CLOSEOUT_1_20261118/ctest_golden.log
/tmp/TAG_CH2_C3_1_CLOSEOUT_1_20261118/ndebug_check.log
```

证据等级：历史C2-3输入保留其既有 `REAL_ROS_VERIFIED` 标记；本轮验证和负例属于 `STATIC_REVIEW` / `SYNTHETIC_TEST`，没有新增真实ROS证据。

## 4. 外部输入身份

- C1 problem ID：`2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`；`problem_manifest.json` SHA-256：`1fd2eed76f1757cd6030e2b134c276f0f44e7b1bd522d8f4f0f21c8c74885d93`。
- C2 Context ID：`3cfa9830e6b410c803c083dafffee0404227ab30b5fe1edf2e3ef20fa729d1bb`；`context_manifest.json` SHA-256：`d4f2c9498ca1de920b53fe45fc71780d01babc1c9954f1b25869c4df7becbcab`。
- C2-3 `run_result.json` SHA-256：`7186aa102dfc77ab208024dcdf20e25df6b67d15796d6c203b7b57e78e2c51e7`。

大型C1/C2证据和测试日志保留仓库外，不进入Git；生产验证器通过路径、内容摘要、严格loader和source fence核对它们。

## 5. Git运行依赖覆盖

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式入口为 `build_reference_dataset.py`、`validate_c3_reference.py` 和 `run_c3_1_checks.sh`；其项目自有依赖包括 `reference_data.py`、测试脚本、既有C1 loader、C2 Context验证器、CMake注册及C++ golden测试。本轮新增或修改的入口、测试、格式说明和本报告均明确纳入本次提交；其余项目自有依赖已由基准提交跟踪。没有正式流程依赖仓库外自编写脚本。仓库外只保留已记录身份的C1/C2原始证据、临时Debug构建和日志。

## 6. 未验证事项与后续边界

- C3-2仍需实现正式不可变attempt目录和批量真实查询；本轮只适配既有C2-3历史证据。
- C3-3正式矩阵生成与L3资格未开始。
- 不证明历史ROS运行没有未记录外部行为，也不证明规划器全局最优或风险模型有效。

Git提交为本报告所在的算法仓库 `main` 提交；完整提交SHA、远程HEAD和推送后工作区状态记录在最终交付回复中。探索器仓库未修改。
