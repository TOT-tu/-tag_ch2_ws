# TAG_CH2-E2-P01-ADMISSION-GATE-HOTFIX

状态：`P01_ADMISSION_GATE_HOTFIX_COMPLETE_PENDING_GPT_REVIEW`

本轮未启动 Bookstore、Gazebo、SLAM、Nav2 或真实 Explorer；Explorer Start、Planner/Navigate Action 和正式 episode 次数均为0。

## 进程清理强校验

E1实际启动并记录的角色包括 Explorer process/launch、Benchmark process、Metrics Collector、Control Session，以及 Heuristic/Ours 模式下的 TAG_CH2 process/launch。清理阶段通过 `runtime_guards.py terminate-identity` 对每个具名身份文件逐一执行终止和身份校验，并写入 `cleanup_<role>=CONFIRMED|CLEANUP_UNCONFIRMED|CLEANUP_IDENTITY_MISSING`。缺失身份不再被跳过；只有运行模式不适用的TAG_CH2角色记录`NOT_APPLICABLE`。最终解析器要求所有适用角色具名确认，不能由`PROCESS_TERMINATED`数量推断。

Original模式允许 `oracle_cleanup=NOT_APPLICABLE`，但仍要求Explorer、Benchmark、Collector、Control Session及Stop字段完整确认。

## 关联里程数值校验

最终准入读取原始 `episode_boundary_associations.json`、`episode_boundary_events.jsonl` 和 `episode_interval_metrics.json`，验证每个事件的身份、状态、时间戳、左右累计里程、插值比例和 `associated_distance_m`。检查非负有限数值、插值公式、单调性，并核对：

`L_explore = D_f-D_s`，`L_return = D_r-D_f`，`L_total = D_r-D_s`。

缺失、NaN、Infinity、倒退、插值不一致或派生距离不一致均拒绝完整准入；时间与距离状态仍独立保留。

## 实际测试

| 测试 | 命令 | 结果 |
|---|---|---|
| 清理角色、Original NOT_APPLICABLE、缺失角色/字段、无关PASS | `python3 scripts/e2/test_metric_admission.py` | PASS，9/9 |
| 连续性与时间/距离独立性 | `python3 scripts/e2/test_episode_metric_boundary.py` | PASS，11/11 |
| readiness-only及既有在线门禁回归 | `python3 scripts/e2/test_e2_online_readiness_closeout.py` | PASS，11/11 |
| 实验指标、Analyzer、Monitor、Capture、Runner诊断、Runtime Guards、Pilot合同 | 对应现有测试脚本 | 全部PASS |
| `py_compile`、`bash -n`、`git diff --check` | 实际执行 | PASS |

Explorer未修改，继续采用已验收SHA `87e32da84764c55a178aee89950564b0849d0463`。本轮使用合成生产夹具和既有受控ROS证据，不代表真实Bookstore指标来源；`REAL_BOOKSTORE_METRIC_PROVENANCE=NOT_YET_OBSERVED`，`DATASET_ADMISSION=NOT_GRANTED`，`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。

测试实现SHA：`8b883fc65fea294177a182b5d9beec199a4b85b2`；本报告随后提交产生的文档HEAD单独记录。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。本轮生产脚本、测试和报告均纳入算法仓库；私有结构化证据纳入证据仓库；Docker/ROS为已记录外部依赖。
