# TAG_CH2-D-Fix-3.3-C-2 真实有限重冻结验证报告

状态：`COMPLETE（真实实验执行完成）`

本阶段完成预检查和 3 次允许的自然 bookstore 运行；未人为触发 currency 硬失效。未观察到实际重冻结，故 R1--R4 不报告 PASS。本结果不改变 C-1 的同冻结多边证据，也不构成跨冻结闭环或论文性能结论。

## 身份与环境

- 算法 SHA：`a5524c8d62a06de2e2ca9ddf2fb9db811cb35e95`；探索器 SHA：`37db975e0ec26cba504a194b0d5dad2a22d6d012`。
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`；ROS 2 Jazzy、Gazebo Harmonic、bookstore、SLAM、Nav2 和 `GridBased`。
- 独立 overlay：`/tmp/tag_ch2_c2_ws`，Debug、`BUILD_TESTING=ON`，核心及 adapter 编译数据库均无 `NDEBUG`。
- Probe SHA-256：`bab16af4c2e1adea9835f77f9efa5801f33e5c6cc27d06a90ca440a23817dc70`；Explorer SHA-256：`fc849d954b5729577c52f587fa460926180f816560103ebb4fa9b5d83c6869d1`。
- 在构建前已配置容器 Git safe-directory；Explorer 发布的 `source_revision` 与预期探索器 SHA 一致。未关闭来源检查。

固定参数为 `query_budget=3`、`dp_budget=32`、`planning_horizon=3`、`phase1_alpha=0.4`、`max_refreezes=1`、`decision_cycle_duration_s=24.0`、`cost_max_age_s=risk_max_age_s=0.5`、`GridBased`、`planner_use_start=true`。

## 预检查

`enable_real_query=false`、`max_refreezes=1`。收到合法正式候选，建立 freeze 1（batch 1、joint 1、map 277、pool 1），无 map/candidate/joint/freeze rejection，Probe Action 数为 0。该结果仅验证初始冻结路径。

## 正式运行与严格解析

| run | 初始冻结 | 查询/接纳/更新 | 硬失效 | refreeze trace | 结果分类 |
|---|---|---:|---|---|---|
| 5601 | freeze 1，batch 8 | 3 / 3 / 3 | 无 | `[]` | `NO_HARD_INVALIDATION` |
| 5602 | freeze 1，batch 19 | 3 / 3 / 3 | 无 | `[]` | `NO_HARD_INVALIDATION` |
| 5603 | 未建立 | 0 / 0 / 0 | 无 | `[]` | `NO_LEGAL_FREEZE` |

5601 和 5602 的每条 Probe Action 均为真实 `SUCCESS`、`B3_CURRENT`、可信终态且 `cleanup=NOT_REQUIRED`；各自最终 DP 为 `ONLINE_SELECTED`，矩阵 revision 为 3。它们没有出现 `decision_hard_invalid=true`、硬失效 reason 或 `refreeze_trace`，所以不构成 R1。

5603 的正式候选来源 revision 正确，但 recorder 实际收到 batch 23/24 且均为 `NO_CANDIDATES`；Probe 的 `joint_rejected=470`、`freeze_rejected=3`，最终原始错误为 `preparation timeout before a legal joint freeze`。这是环境候选不足，不归因于生产算法错误。

对每个生产审计实际执行 `json.load(stream, parse_constant=reject_constant)`，生成仓库外 `parsed_summary.json`。解析按原始 JSON 推导：没有硬失效就不标记 refreeze requested；没有 `ACQUIRED`/`ACTIVATED` 就不标记新冻结；没有 freeze 2 Action、Admission 或 cost update 就不标记 R3/R4。

## R1--R4

- R1：`NOT_OBSERVED`。三次运行都没有“真实硬失效且实际进入重冻结请求”。
- R2：`NOT_ACHIEVED`。没有 `ACQUIRED` 与 `ACTIVATED`。
- R3：`NOT_ACHIEVED`。没有 freeze 2，故不存在 freeze 2 Nav2 Action。
- R4：`NOT_ACHIEVED`。没有跨冻结 Admission、矩阵更新、预算继承或最终 freeze 2 DP。
- `PRE_REFREEZE_SUBMITTED_Q`、`POST_REFREEZE_SUBMITTED_Q`、`BUDGET_INHERITANCE_VERIFIED`：均为 `NOT_OBSERVED`，不能由 freeze 1 的普通预算数据替代。

## 清理、证据与边界

每次运行均在 Probe 结束后使用正式即时 Stop；最终停止 Explorer 和本轮 benchmark 容器，并撤销临时 X11 root 授权。未残留 Probe、候选记录器或 C-2 容器。

仓库外证据目录：`/home/robot/TAG_CH2_D_FIX_3_3_C_2_REAL_VERIFY_20261114`。

- `runtime/build.log`、`runtime/identity.txt`、`runtime/environment_ready.txt`：本轮构建与运行身份。
- `precheck/`：零查询合法冻结与 recorder 原始证据。
- `run_01`--`run_03`：生产 audit、Probe/recorder/Start/Stop 日志和严格解析摘要。
- `summary/experiment_summary.json`、`summary/final_idle_state.txt`：跨运行汇总和清理状态。

本轮没有修改算法、currency、Admission、预算、DP、ActionExecutor、探索器、Nav2 或 benchmark 配置。严格地图同源继续为 `NOT_VERIFIED`；OI-01/OI-02/OI-06 保持 OPEN，OI-09 保持 RESOLVED。建议由 ChatGPT 审查这三次自然窗口后，再单独决定是否授权受控真实扰动；本阶段不自行继续。
