# TAG_CH2-C3-3-B 阶段报告

## 正式结论

状态：`C3_3_B_FORMAL_MATRIX_CANDIDATE_PUBLISHED`。

本阶段基于指定 C1 问题、Controlled Context 和 C3-2.2-C3 Batch，重新调用 C3-3-A 正式验证函数后，生成并原子发布 schema 1 正式 Batch 候选数据集。未启动 ROS、Nav2 或 Gazebo，未提交任何规划 Action；未授予 L3，未进入 C3-3-C。

身份：

- 开发基准：`520cb906d77d4795c1c01432c24c39e803d301f3`
- 正式生成源码：`7c6450e1d87b573d02a5cfce95c56197a5460f56`
- Problem：`2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`
- Context：`0920e0f836a0fe42e225b65ffbe6a8a1984b2bf114b56241d0043fb5b6f84b9c`
- Batch：`d77dd6dc-a5e3-4039-9ef8-f6d40c31f076`
- 历史执行源码：`b5652490787fffc110811031a4e97b86069ad2e6`
- `reference_matrix_id`：`cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae`

C3-3-A 独立复算结果原件 `/home/robot/TAG_CH2_C3_3_A_VERIFY_20261121/c3_3_a_independent_cost_result.json` 的 SHA-256 为 `e556171b868c09447393937b39c9d3fd4598f9d89fe179dc62db3d8346ca11e2`；生成器重新调用正式验证函数，不直接信任该 JSON 的 PASS 标签。

## B1/B2 正式模型与文件

`scripts/c3/c3_formal_matrix_model.py` 先调用 `verify_formal_batch()`，再从严格 C1 Loader 取得关系，按 `(source_node_id,target_node_id)` 建立唯一映射。它使用 C3-3-A 的 `independent_reference_cost`，不使用 Audit 的 `reported_reference_cost` 覆盖独立值；原始 Audit 只用于受 SHA 围栏保护的 `raw_path` 摘要读取。正式 Attempt 类型为 `C3_IMMUTABLE_BATCH`。

生产入口：`scripts/c3/build_c3_formal_candidate.py`。矩阵 ID 和矩阵行列均复用 `reference_data.matrix_identity()` 与 `matrix_rows()`；未创建第二套身份算法。输出目录严格要求为 `reference_dataset_<reference_matrix_id>`。

发布目录：

`/home/robot/TAG_CH2_C3_3_B_VERIFY_20261121_FINAL/candidates/reference_dataset_cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae`

文件及 SHA-256：

| 文件 | SHA-256 |
|---|---|
| `edge_reference_costs.csv` | `c0bb4035adba9e775b5dabd1a2c431af2f06592892fc099c8d150c9d2eb24025` |
| `reference_matrix.csv` | `574adb66d259cba15489202a559d617c82375e3f393fdd798d4035da44a43e1b` |
| `reference_status_matrix.csv` | `d93d8cd404eed9f3fb68541d5fb163213c0cc0e32f2e3773e3c39414a4c9fe48` |
| `reference_manifest.json` | `e49318adf664b8ed36f2a8b0973a4a321817717b83df36c0377b04222e859df6` |
| `provenance.json` | `8720d9ce68ccbfc937599e06acb0a8625342d2c2fd1ce1ae967d5b7dacb17936` |
| `validation_report.json` | `4c5f0c52b9caf8fd1af6d0146b892388623d95fc98381ab57cf2ea7a7ebdb222` |

四条关系的正式独立参考代价：

| 关系 | 独立参考代价 |
|---|---:|
| 0→1 | 2.9872943066643423 |
| 0→2 | 5.353847585208585 |
| 1→2 | 1.0810820105672772 |
| 2→1 | 1.0127633952712003 |

文件使用 17 位有效数字的有限 binary64 序列化；负零规范为 `0`；NaN/Infinity 被拒绝。主边表为4行，数值矩阵和状态矩阵均为4行（含表头）的3×3矩阵。状态矩阵保留 `NOT_APPLICABLE`。

Manifest 覆盖字段：

```text
relation_accounting_complete = true
query_coverage_complete = true
all_reference_costs_valid = true
dataset_status = FORMAL_C3_BATCH_PENDING_L3
l3_qualification = NOT_GRANTED_PENDING_C3_3_C
```

## B3 Python数值环境与重复性

正式生产环境为宿主 Python `3.10.12`。相同输入、相同源码、不同临时目录执行两次，以下六个正式文件逐字节一致：

```text
edge_reference_costs.csv
reference_matrix.csv
reference_status_matrix.csv
reference_manifest.json
provenance.json
validation_report.json
```

Python 3.12.3 容器也进行了只读诊断，没有安装新环境。结果为 `CROSS_PYTHON_VERSION_IDENTITY = DIFF_DETECTED`：

- Python 3.10 矩阵 ID：`cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae`
- Python 3.12 矩阵 ID：`5043cdbe80ac51e1d1aba828b3728fcc18844ab4ca7d44c0d3da3c37c5b1f088`

例如关系 `0→1`：

```text
Python 3.10 path = 0x1.7e01c14f6ec40p+1
Python 3.12 path = 0x1.7e01c14f6ec3fp+1
Python 3.10 cost = 0x1.7e5fa8eb533e8p+1
Python 3.12 cost = 0x1.7e5fa8eb533e7p+1
```

因此没有修改 canonical 算法、没有量化或放宽身份比较，也没有宣称跨版本矩阵一致。C3-3-C 必须继续使用 Python 3.10 正式数据环境，或显式处理该数值环境差异。

## B4 原子发布与结构验证

生成器复用既有 `renameat2(RENAME_NOREPLACE)`、文件/目录 `fsync` 和父目录同步流程。发布后独立执行 `validate_c3_formal_candidate.py`，结果为 PASS。对已存在目标的重复发布测试返回失败且目标目录 SHA 未变化；非法输出目录名和发布前失败均不产生正式目标。

## T1—T9验收矩阵

| 测试 | 实际验证 | 结果 |
|---|---|---|
| T1 | 指定真实 Batch 生成、4条关系、6个正式文件、来源绑定 | PASS |
| T2 | 主边表排序、3×3数值矩阵、状态矩阵 `NOT_APPLICABLE` | PASS |
| T3 | 4个 C3 immutable Attempt、Proof及原始 SHA 绑定 | PASS |
| T4 | 篡改报告代价后生产模型仍使用独立复算值 | PASS |
| T5 | CSV重新读取的 binary64 与矩阵身份一致 | PASS |
| T6 | 两次独立构建六文件逐字节一致 | PASS |
| T7 | 原子发布成功、已存在目标拒绝且不覆盖 | PASS |
| T8 | 非法/重复关系、Attempt篡改、SHA、NaN、提前L3均拒绝 | PASS |
| T9 | C3-1历史门禁及 C3-3-A 来源复核回归 | PASS |

实际测试程序：`scripts/c3/tests/test_c3_formal_candidate.py`；发布后结构检查：`scripts/verification/validate_c3_formal_candidate.py`。T1–T9 原始输出保存在外部 `t1_t9.log`，SHA-256 为 `16715de00b952a589c97c4afbe6e9083e0037843d5bd0c126d06ea92cc5af67e`；发布后验证日志 `post_publish_validation.log` SHA-256 为 `f748f847a811eee3b157b8da89a24b1244f343b2aa84da8bab3f23c5356441b8`。

## 原始证据保护与 Git 覆盖

正式 Batch、Context 和 C1 问题均以只读方式使用。原始 Batch/Context 关键文件在运行前后 SHA 清单逐字节一致：`original_evidence_sha_before.txt` 与 after 清单比较结果为 `ORIGINAL_EVIDENCE_UNCHANGED`。原始证据、Docker 镜像、Probe、构建目录和日志均不提交 Git。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式入口及项目自有依赖为：

- `scripts/c3/c3_formal_matrix_model.py`
- `scripts/c3/build_c3_formal_candidate.py`
- `scripts/verification/validate_c3_formal_candidate.py`
- `scripts/c3/tests/test_c3_formal_candidate.py`
- 已跟踪的 C3-3-A、C1/C2 合同模块及现有原子发布辅助函数

上述项目自有文件已纳入 Git；外部依赖仅为已记录的 Python 3.10 环境、Docker/Jazzy 镜像、真实证据和已认证 Probe。

## 边界与 C3-3-C 前置条件

本阶段仅发布 `FORMAL_C3_BATCH_PENDING_L3` 候选数据。`reference_matrix_id`、覆盖布尔量和独立代价复算不等于 L3 认证。C3-3-C 必须重新读取候选数据集、原始 Batch、Context 和 C1 来源，独立完成最终资格判断；同时应固定 Python 3.10 数值环境或审查 Python 3.12 身份差异。
