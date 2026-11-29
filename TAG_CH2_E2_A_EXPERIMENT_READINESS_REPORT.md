# TAG_CH2-E2-A-EXPERIMENT-READINESS

## 状态

```text
Task: TAG_CH2-E2-A-EXPERIMENT-READINESS
Status: COMPLETE_PENDING_GPT_REVIEW
E1_ORIGINAL_ACCEPTANCE: INCOMPLETE
FORMAL_THESIS_STATISTICS: NOT_AUTHORIZED
RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS
```

本阶段完成实验准备入口和离线资格复核，不启动正式Bookstore、Explorer Start、ComputePathToPose或NavigateToPose。E1未通过的Level 4不被重新开启，也没有把工程验证数据纳入论文统计。

## A1：运行控制与清理

- Explorer停止时序已调整为：Stop后先进入`STOPPING`并禁止新调度；仅在`core_->ready_for_shutdown()`后进入冷闲置并发布可信`idle_after_stop`。
- 持久控制会话现在只接受Stop发送之后的IDLE事件，默认总等待期限为30秒，避免历史transient-local IDLE误判当前Stop成功。
- 在线决策节点在每次决策清理及析构时写出`oracle_cleanup_status.json`，区分`ORACLE_IDLE_CONFIRMED`、`ORACLE_CLEANUP_UNCONFIRMED`；Runner不再以空decision集合的`all([])`报告成功。
- Explorer Debug生产测试`test_control_service_and_idle`在Jazzy容器中通过，包含控制Service和`/explore/control_state`路径。

## A2：指标与闭环分析

新增：

- `scripts/e2/experiment_metrics.py`：固定参考栅格分母、地图原点/朝向/分辨率映射、未知/范围外排除、累计里程和未达目标的null语义。
- `scripts/e2/e2_episode_record.py`：Episode级不可变记录入口，明确仿真时间、单调墙钟时间和距离单位。
- `scripts/e1/analyze_e1_runtime.py`：严格精化判据增加撤销状态和最终freeze身份一致性检查；缺失/冲突证据不自动计为精化闭环。
- `scripts/e2/test_monitor_regression.py`：非数字汇总文件和未完成JSON回归。

覆盖率定义固定为参考自由栅格中已知栅格比例；地图扩张不改变分母。没有可信参考区域或坐标关系时输出`COVERAGE_REFERENCE_NOT_VERIFIED`，不填写伪造覆盖率。

## A3：三组配置与入口

配置文件：[e2_pilot_configuration.json](/home/robot/tag_ch2_ws/scripts/e2/e2_pilot_configuration.json)

| algorithm_id | mode | query_budget | 说明 |
|---|---|---:|---|
| `ORIGINAL_MRTSP` | `original_mrtsp` | 外部原算法语义 | 保留原实现 |
| `HEURISTIC_DP_ONLINE` | `tag_ch2_refinement` | 0 | 生产路径零查询基准DP，不提交Planner |
| `TWO_STAGE_OURS_ONLINE` | `tag_ch2_refinement` | 3 | 当前两阶段在线方法 |

共同Pilot参数为`max_candidates=12`、`planning_horizon=4`、`dp_budget=32`、`phase1_alpha=0.4`。入口[scripts/e2/run_e2_experiment.sh](/home/robot/tag_ch2_ws/scripts/e2/run_e2_experiment.sh)默认只生成独立预检Episode请求；正式运行仍要求显式授权和后续E2-B资源限制。

## A4：数据及离线入口

复核`TAG_CH2_DATASET_V1_1/inventory/case_inventory.csv`及D2 manifest：

- `EP03_M2`、`EP05_M2`、`EP06_M2`：`ELIGIBLE_FOR_PILOT`（均为既有`ELIGIBLE_PENDING_GPT_REVIEW`，不授予正式数据集准入）。
- `EP05_M6`、`EP01_M7`：`DIAGNOSTIC_ONLY`。
- `EP04_M7`：`EXCLUDED`，保持完整来源复验失败排除规则。
- `EP01_M5`：风险输入不完整，不作为A/B合并样本。
- `SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`。

在已验证Jazzy Debug容器中，复用生产`tag_ch2_offline_strategy_evaluator`对`EP03_M2`执行七策略技术回归：42次技术运行全部成功，`evaluation_summary.status=PASS`，真实ROS启动及Action提交均为0。该结果是`SYNTHETIC_TEST/TECHNICAL_VERIFICATION`，不是论文统计。

Bookstore场景仅记录为外部Benchmark入口；固定参考区域和初始位姿坐标关联当前仍为`COVERAGE_REFERENCE_NOT_VERIFIED`，未自行制造参考地图。

## 验收矩阵

| 项目 | 结果 | 实际证据 |
|---|---|---|
| T1 停止/清理控制 | PASS | Explorer Jazzy Debug CTest 8/8，生产控制Service及状态Topic；Oracle状态输出代码审查 |
| T2 实验监测入口 | PASS | `test_monitor_regression.py` 1/1；`run_e1_online.sh`语法检查；非数字/未完成JSON不失控 |
| T3 统计指标 | PASS | `test_experiment_metrics.py` 3/3，固定分母、地图扩张、距离及未达目标null断言 |
| T4 严格闭环 | PASS | `test_analyze_e1_runtime.py` 6/6，含UUID、真实更新、撤销及最终freeze反例 |
| T5 配置/部署 | PASS（有已知历史fixture例外） | 三包Jazzy Debug构建；Explorer 8/8；Adapter 22/24，2项外部历史fixture缺失 |
| T6 离线入口 | PASS | `EP03_M2`七策略生产评价器42次技术回归；Manifest绑定与零ROS计数 |

## 构建环境与证据类型

- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- 使用独立持续运行容器执行Debug构建，随后已清理容器；未启动Bookstore、Gazebo、SLAM、Nav2或Explorer正式会话。
- 本阶段证据类型：`SYNTHETIC_TEST`、`STATIC_REVIEW`、离线`TECHNICAL_VERIFICATION`；真实ROS实验：`NOT_VERIFIED`。
- 2个历史C4 fixture失败来自缺失外部绝对路径`/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/...`，未修改历史测试或外部数据。

## 遗留问题与下一步

1. E1原始Level 4仍为`INCOMPLETE`，不构成E2-A阻断；E2-B需按新的实验模式和资源限制授权正式预实验。
2. Bookstore固定参考区域、坐标关联和覆盖率真实资源仍为`COVERAGE_REFERENCE_NOT_VERIFIED`。
3. 数据集准入和正式论文统计仍未授权。
4. OI-10已转入E2跟踪；不得把本阶段离线/工程测试当作真实实验结果。

## 交付完整性

本阶段正式入口及项目自有依赖均纳入本次Git提交：`scripts/e2/`、受影响`scripts/e1/`、在线节点和Explorer源码、配置、测试及本报告/JSON。Docker/ROS系统库和真实原始数据留在仓库外并在本报告记录身份；无必要的仓库外自编写运行脚本。

## Git身份

- 算法仓库 `main`：最终收尾提交将在本次报告更新提交后核对，当前基准为`42bc5fa2290b9b2238c6ef736a893620a0d2a29a`。
- Explorer仓库 `tag-ch2-dev`：`bea64925062a414fb58461bd1e10e1970b45202f`，已推送远程分支。
- 本阶段两个仓库均只包含本任务授权修改；算法仓库中此前两个无关历史未跟踪文件保持未提交。
