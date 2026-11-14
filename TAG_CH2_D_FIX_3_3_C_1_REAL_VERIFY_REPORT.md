# TAG_CH2-D-Fix-3.3-C-1 真实多边验证报告

状态：`COMPLETE（真实实验执行完成）`

本阶段只验证同一合法冻结内的连续多边精化，`max_refreezes=0`。首个正式窗口已达到 Level C，故按指令提前停止，未执行 `run_02` 或 `run_03`。这不是论文性能或严格地图同源验证。

## 运行身份与环境

- 算法仓库：`27c09ff055f87c893a5b1e04362c1e60ffefe54a`；探索器：`37db975e0ec26cba504a194b0d5dad2a22d6d012`。
- Docker：`autonomous-exploration-benchmark:jazzy-harmonic`，`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`；ROS 2 Jazzy、Gazebo Harmonic、bookstore、SLAM Toolbox、Nav2 和 `GridBased`。
- 当前 Debug overlay：`/tmp/tag_ch2_c1_ws`，`CMAKE_BUILD_TYPE=Debug`、`BUILD_TESTING=ON`；两个编译数据库中 `-DNDEBUG`/`/DNDEBUG` 计数均为 0。
- 实际 Probe：`/tmp/tag_ch2_c1_ws/install/tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_real_decision_probe`，SHA-256 `30b187f697b8d33104b6bd30826267c9787c13b150366dbfad73343239a23b21`。
- 实际 Explorer：`/tmp/tag_ch2_c1_ws/install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_explorer`，SHA-256 `64a4c09b6a7ea724944dcd71f267d1b73f527030a98cdff3dec4ebe41aaa78fa`。

首轮安全预检查发现 Explorer 的编译期 revision 为 `UNKNOWN`，Probe 严格拒绝候选，未建立冻结、未提交 Action。该实例停止后，仅在容器内加入当前只读探索器源码的 Git safe-directory 并重新构建 Explorer；未更改来源检查。重试预检查收到 revision 与 Explorer SHA 一致的正式候选，9 个候选建立 `K_eff=3` 合法冻结，Probe Action 数为 0。

## 冻结参数和正式运行

正式运行仅执行 `run_id=5501`：`query_budget=3`、`dp_budget=32`、`planning_horizon=3`、`phase1_alpha=0.4`、`max_refreezes=0`、`decision_cycle_duration_s=24.0`、`cost_max_age_s=risk_max_age_s=0.5`、`GridBased`、`planner_use_start=true`。

| run_id | 候选数 | 冻结 | Action提交/可信完成 | B3_CURRENT接纳 | 矩阵更新 | 最终DP | 等级 |
|---|---:|---|---:|---:|---:|---|---|
| 5501 | 9 | decision=1, freeze=1, joint=1, map=247, pool=1, batch=9 | 3 / 3 | 3 | 3 | `ONLINE_SELECTED`，revision=3 | Level A/B/C PASS |

所有有效查询均属于同一 session、decision 和 freeze。currency 诊断没有硬失效；`strict_map_association=NOT_VERIFIED`。

## 多边闭环证据

```text
正式候选 batch=9
  → 合法 freeze=1
  → 初始 DP / revision 0
  → 查询 0→2（PHASE1）/ B3_CURRENT / revision 1
  → DP 重优化；第二次选择 matrix_revision_before=1
  → 查询 3→1（PHASE2, RISK_SENSITIVITY）/ B3_CURRENT / revision 2
  → 查询 0→1（PHASE2, SENSITIVITY_ONLY）/ B3_CURRENT / revision 3
  → 最终 DP：ONLINE_SELECTED，sequence=[3,1,4]
```

三个 Action 均为 `goal_sent=true`、已接受、可信 `SUCCESS` 终态、`cleanup=NOT_REQUIRED`；连续提交时间均晚于前一 Action 的完成时间，未发生并发在途或未确认清理放行。三条边均不同。三次 Admission 的 `at_submit`、`at_complete`、`at_use` 均为 `CURRENT`，且三次均为 `B3_CURRENT`，不是 `ONLINE_ESTIMATE`。

第二次查询的选择记录 `matrix_revision_before=1`，与第一次 accepted update 的 revision=1 相同；最终矩阵 revision=3，与最后一次 cost update=3 相同。首次目标从初始序列的目标 2 变为第二次选择的目标 3；此为更新后 DP/选择 trace 的实际输出，而非性能因果结论。PHASE2 实际进入，模式依次包括 `RISK_SENSITIVITY` 与 `SENSITIVITY_ONLY`。

## 自动解析、停止与证据

仓库外原始证据目录：`/home/robot/TAG_CH2_D_FIX_3_3_C_1_REAL_VERIFY_20261114`。

- `runtime/build*.log`、`runtime/final_identity.txt`：构建、镜像、二进制与 Debug 证据。
- `precheck/`：首次严格拒绝的 `UNKNOWN` revision 证据；`precheck/retry_01/`：成功零查询预检查、合法冻结和 recorder 证据。
- `run_01/TAG_CH2_D_FIX_3_2_C_AUDIT.json`：原始生产审计；`run_01/parsed_summary.json`：用严格 `json.load(parse_constant=reject_constant)` 计算的 Level A/B/C 汇总。
- `run_01/control_*` 与 `summary/final_idle_state.txt`：正式 Start、Stop、idle 和清理证据。

实际关键命令为：在该目录对应的 Jazzy GPU/X11 容器内，以 `colcon ... --packages-up-to frontier_exploration_ros2 tag_ch2_path_refinement tag_ch2_ros_adapter --cmake-args -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON` 构建；以 `ros2 launch tag_ch2_ros_adapter tag_ch2_real_decision_probe.launch.py` 启动 Probe；以 `ros2 run frontier_exploration_ros2 frontier_exploration_ctl start|stop` 控制唯一正式 Explorer。构建 PASS，安全预检查重试 PASS，正式 `run_01` 的严格 JSON 自动解析 PASS。未改源码，故未将历史离线 CTest 冒充本轮真实证据。

Stop 使用既有立即 Stop 接口（无延迟参数）；随后停止本轮 Explorer 与 benchmark 容器，并撤销临时 X11 root 授权。未残留 Probe、候选记录器或本轮容器。

## 验收及边界

- Level A：`PASS`（同一冻结 3 条不同真实 Action、串行且可信终态）。
- Level B：`PASS`（3 条同冻结 `B3_CURRENT`、3 次 accepted update、revision 1→2→3）。
- Level C：`PASS`（第一次更新后以 revision 1 重新选择第二边，最终 DP 使用 revision 3）。
- `TWO_B3_CURRENT=VERIFIED`（实际为三条）。
- `strict_map_association=NOT_VERIFIED`，仍不能以本实验替代严格地图同源、跨冻结验证、论文性能比较或目标派发集成验证。

本轮未修改算法、currency、Admission、DP、Action 生命周期、探索器源码、Nav2 或 benchmark 配置；仅更新本报告和实际证据对应的开放问题台账。达到 C-1 同冻结多边目标后，不自动进入 C-2。
