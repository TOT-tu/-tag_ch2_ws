# TAG_CH2-C2-2 受控有向关系规划查询报告

状态：`COMPLETE`（本阶段功能、专项测试、真实验证和 Git 交付条件已满足）

## 身份与环境

- 算法仓库基线：`718e5820d3d1b4b174e4605e976a0fa7148b6c5b`（本阶段交付内容包含未提交源码）
- 探索器 SHA：`37db975e0ec26cba504a194b0d5dad2a22d6d012`，本阶段未修改
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- 构建：Jazzy Debug，`BUILD_TESTING=ON`，`NDEBUG_UNDEFINED`
- C1 problem：`2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`
- 新 Context：`5c11cb1d05cd636df696622d966f1ce05ac7463f55bb7a8036b1302ad38bfca1`

## 实现

新增 `ControlledEdgeRequest` 与受控结果适配，`PlannerActionExecutor::start_controlled()` 与原 B3 `start()` 共用生命周期、单在途、Goal/Result/取消、超时和清理语义；受控来源不构造在线快照，不产生在线 `PlannerQueryResult`，不进入 Admission/DP。

`tag_ch2_controlled_query_probe` 在 C++ 提交门禁中读取 Planner ACTIVE 状态和完整 H0 Costmap，消费一次性 Permit；可信终态后记录查询后变化，调用实际 `ClearEntireCostmap`，并以两次间隔读取确认 H0。任何不确定提交或未确认清理均拒绝恢复。

## Q1—Q8 验收矩阵

| 项目 | 实际证据 | 结果 |
|---|---|---|
| Q1 | `test_tag_ch2_planner_action_executor` 的 `Q1_controlled_success_isolated_from_b3`，受控请求成功且无在线快照 | PASS |
| Q2 | `Q2_controlled_gate_denies_before_submission`，门禁拒绝时提交数为 0 | PASS |
| Q3 | DELIVERY2 两条真实查询均完成 Action→差分→Clear→双 H0 恢复 | PASS |
| Q4 | 既有 executor 超时、迟到 Goal/Result、取消回归（同一 CTest） | PASS |
| Q5 | 既有 `SUBMISSION_UNCERTAIN` 与 `CLEANUP_UNCONFIRMED` 安全门禁测试 | PASS |
| Q6 | DELIVERY2 恢复服务返回后两次完整 H0 匹配；不重新定义 H0 | PASS |
| Q7 | 原在线 `start()`、查询合同、Admission、Decision bridge 和 executor CTest 全部通过 | PASS |
| Q8 | 真实 Jazzy Planner：关系 0→1、1→2，各 1 次 Action，均 `SUCCEEDED` | PASS |

## 真实查询证据

原始证据目录：`/home/robot/TAG_CH2_C2_2_VERIFY_20261117_DELIVERY2`。

- 0→1：`SUCCEEDED`，Goal accepted，Planner error code 0，提交前 H0 相等，查询后变化 0，清图后两次 H0 相等。
- 1→2：`SUCCEEDED`，Goal accepted，Planner error code 0，提交前 H0 相等，查询后 1 个变化栅格（索引 `10017`，未被隐藏），清图后两次 H0 相等。
- 每次 `submission_count=1`；环境初始化和收尾均无 NavigateToPose，Planner/map 进程清理 PASS。
- `source_map_association=NOT_VERIFIED` 仍保持，不宣称严格地图同源。

## 测试命令

```bash
bash scripts/c2/run_c2_2.sh \
  /home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02/problem_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478 \
  /home/robot/TAG_CH2_C2_2_VERIFY_20261117_DELIVERY2
python3 scripts/c2/check_c2_2_runs.py /home/robot/TAG_CH2_C2_2_VERIFY_20261117_DELIVERY2
```

Jazzy Debug 受影响 CTest：`test_tag_ch2_planner_query_contract`、`test_tag_ch2_planner_action_executor`、`test_tag_ch2_online_admission`、`test_tag_ch2_decision_ros_bridge`，4/4 PASS；`compile_commands.json` 检查确认未定义 `NDEBUG`。

## Git 运行依赖覆盖

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

本阶段正式入口为 `scripts/c2/run_c2_2.sh`、`planner_environment.py`、`reference_context.py`、`check_c2_2_runs.py`、C++ 受控请求/执行器/Probe、CMake 和阶段清单；均纳入本次算法仓库提交。真实 Costmap、ROS 原始日志和 Docker 镜像保留在仓库外，并在本报告记录身份和路径。未修改探索器仓库。

## 未验证边界

本阶段不生成 C3 参考矩阵、不验证动态 bookstore 探索、不验证 NavigateToPose，也不宣称严格地图同源。C2-3 仍需独立验收。
