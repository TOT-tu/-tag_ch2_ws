# TAG_CH2-C3-3-B-CLOSEOUT-1

状态：`COMPLETE`（正式交付，等待审查）

本轮在不修改原始候选数据、C3-1/C3-3-A源码或ROS探索器的前提下，完成候选发布门禁和完整证据结构校验。

## 修改

- `scripts/c3/build_c3_formal_candidate.py`：暂存目录写入后执行结构验证；原子 rename 后再次验证。前置失败返回 `PRE_PUBLISH_STRUCTURE_INVALID`，后置失败返回 `POST_PUBLISH_STRUCTURE_INVALID`，后置失败保留已发布目录。
- `scripts/verification/validate_c3_formal_candidate.py`：严格校验CSV字段/顺序/关系身份、有限非负数值、Attempt/Query唯一性、完整SHA与安全引用、manifest/provenance/report交叉身份及固定L3状态。
- `scripts/c3/tests/test_c3_formal_candidate.py`：增加生产发布路径前后验证注入测试。

## 测试证据

使用Python 3.10及当前源码执行 T1—T9；T1—T8及F1定向失败测试全部通过，T9的C3-1门禁与C3-3-A来源复核通过。执行日志保存在仓库外 `/tmp/c3_3_b_closeout_test.log`，C3-1复核实际使用 `TAG_CH2_C2_3_VERIFY_20261117` 的受控Context。

| 项目 | 结果 |
|---|---|
| T1—T9 | PASS |
| F1 pre-publish 注入 | PASS，目标目录未创建 |
| F1 post-publish 注入 | PASS，目标目录保留且六文件SHA不变 |
| 原始候选独立 validator | PASS |
| C3-1 regression | PASS |
| C3-3-A source revalidation | PASS |
| Python 3.10边界 | PASS；未修改Python版本差异处理 |

原始候选目录未修改。六个正式文件SHA仍为：

```text
edge_reference_costs.csv       c0bb4035adba9e775b5dabd1a2c431af2f06592892fc099c8d150c9d2eb24025
reference_matrix.csv           574adb66d259cba15489202a559d617c82375e3f393fdd798d4035da44a43e1b
reference_status_matrix.csv    d93d8cd404eed9f3fb68541d5fb163213c0cc0e32f2e3773e3c39414a4c9fe48
reference_manifest.json        e49318adf664b8ed36f2a8b0973a4a321817717b83df36c0377b04222e859df6
provenance.json                8720d9ce68ccbfc937599e06acb0a8625342d2c2fd1ce1ae967d5b7dacb17936
validation_report.json         4c5f0c52b9caf8fd1af6d0146b892388623d95fc98381ab57cf2ea7a7ebdb222
```

数据集状态仍为 `FORMAL_C3_BATCH_PENDING_L3`，L3 仍为 `NOT_GRANTED_PENDING_C3_3_C`。本轮未启动ROS、未提交Nav2 Action、未修改候选矩阵。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式生成器、验证器及专项测试均为仓库内脚本；原始ROS证据和构建产物仍按规则保留在仓库外并由上述身份字段引用。

## 交付

算法仓库基线及探索器身份保持不变；仅提交本报告、结构验证和测试门禁相关三项脚本修改。完成提交后报告Git SHA与工作区状态。
