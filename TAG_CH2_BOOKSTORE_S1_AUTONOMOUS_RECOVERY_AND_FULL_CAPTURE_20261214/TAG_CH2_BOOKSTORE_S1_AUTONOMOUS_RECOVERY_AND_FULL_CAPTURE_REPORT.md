# TAG_CH2-BOOKSTORE-S1-AUTONOMOUS-RUNTIME-RECOVERY-AND-FULL-CAPTURE-V1

## 状态

`INCOMPLETE / PARTIAL_AUTONOMOUS_RECOVERY`

本轮已完成 Run95002 原始失败复核、6 次真实 Gazebo/ROS 环境启动预算内的诊断与恢复尝试、生产入口观测增强、启动协调修复、专项测试、完整清理和 Git 交付。Bookstore S1 未通过 G4 稳定 Readiness，因此未发送 Explorer Start，未取得 C1 Problem，未进行 C2/C3。

## 结论先行

Run95002 的最终阻断不是永久 Clock、SLAM、Nav2 或 Readiness observer 故障。`/clock` 后续推进，SLAM、Planner、Controller、BT Navigator、Map 和三类 Costmap 最终可用；但 Bookstore 的 `gpu_lidar` 在首个有效帧后持续产生 720/720 个非有限范围值，生产门禁正确拒绝 `LASER_SCAN_NOT_FRESH_VALID`。

Run95003 增加了有界扫描统计，证明了该事实：约 9.2 s 首帧有 319 个有限、在范围内的样本，约 11.3 s 起变为 0 个有限样本并持续到超时。Run95005（关闭 RViz）和 Run95006（显式 Mesa 软件渲染）均重复该现象。Run95008 使用同一机器人与几何参数的 CPU `lidar` 覆盖后没有产生任何 `/scan` 消息，SLAM/OccupancyGrid 门禁仍失败。没有任何尝试绕过扫描、Clock、TF、生命周期或 Action 门禁。

因此本轮没有真实完整探索，也没有方法或数据质量结论。当前可以提交的是可审查的根因、修复尝试和失败证据；不能进入 C2/C3 正式参考查询。

## 身份与预算

| 项目 | 实际身份/结果 |
| --- | --- |
| Algorithm repo | `main`, 基准 `197164bacbfd6bef067474039e06b102722ffe6b`；本轮源码待交付提交见 `TAG_CH2_TASK_DELIVERY_RESULT.json` |
| Explorer repo | `tag-ch2-dev`, `11bf6c2a542d05c924d1902e1e72588f9932ece2`，未修改 |
| Runtime image | `autonomous-exploration-benchmark:jazzy-harmonic`, `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| World SHA | `ff40af6491f64be438fbf6d40298d981ef7a5f5ffb7f4489aeee00d885121498` |
| Final launcher SHA | `2a7cbe6a0daf27161363dc690997a247414ecdc6c66b9407e4635425c610b308` |
| Final S1 configuration ID | `874b93e2e2c2389ee462f2c49cd831cabd61e3b7bee4650ac98082e55ab38930` |
| Gazebo/ROS starts | 6/6：95002、95003、95005、95006、95007、95008；95004 为 G2 身份拒绝，未启动 Gazebo |
| Explorer Start | `0/2` |
| 完整探索尝试 | `0/2` |
| 成功正式 Episode | `0/1` |
| C1 / ComputePathToPose / C2 / C3 | `0 / 0 / 0 / 0` |

## Run95002 时间线与首个有效根因

证据原件位于仓库外：`/home/robot/TAG_CH2_BOOKSTORE_S1_FULL_EXPLORATION_AND_COHORT_CLOSEOUT_20261214_RUN95002`。

1. Host display、容器身份和部署预检通过，Gazebo 启动，Clock bridge 与 LaserScan bridge 创建。
2. 初始 Readiness 样本出现 Clock/TF/生命周期未就绪，这是启动过渡态；不能直接作为最终根因。
3. 约 10.7 s 时 Clock 已有消息，约 12.6 s 开始推进；约 13.6 s Planner、Controller、BT Navigator 均 Active，Map/Raw/Global/Local Costmap 非零。
4. 到约 72.2 s，Clock、SLAM、Nav2、Map/Costmap 仍正常，唯一持续门禁失败为 `LASER_SCAN_NOT_FRESH_VALID`。
5. Gazebo 日志同时包含 `glx: failed to create dri3 screen`、`failed to load driver: nvidia-drm` 和 `failed to create drawable`。原始扫描值未被旧入口保存，因此 Run95003 才补充了有限统计。

首个决定性上游异常：Bookstore GPU LiDAR 渲染输出退化为全非有限值；直接停止原因：生产 G4 稳定 Readiness 拒绝；后续不能恢复原因：消息仍到达但每帧 720 个值均非有限，不能将其解释为有效扫描或用假数据补齐。

## 恢复尝试

详见 `TAG_CH2_BOOKSTORE_RECOVERY_ATTEMPT_LEDGER.json` 和 `TAG_CH2_BOOKSTORE_RECOVERY_CHANGELOG.json`。每次均使用独立 Run/Episode/证据目录，Start 送达数保持 0，容器清理均为 PASS。

| Run | 变化 | 结果 |
| --- | --- | --- |
| 95002 | 基线 | G4 失败；最终只有 LaserScan gate 持续失败 |
| 95003 | 增加有界扫描内容统计 | 证实首帧 319/720 有效，随后 0/720 有效；G4 失败 |
| 95004 | launcher 修改后首次生产身份预检 | G2 正确拒绝旧 launcher SHA；Gazebo 0 |
| 95005 | S1 启动关闭 RViz | 仍为全非有限 GPU LiDAR；G4 失败 |
| 95006 | `LIBGL_ALWAYS_SOFTWARE=1` | 仍有 `failed to create drawable`，扫描仍全非有限；G4 失败 |
| 95007 | CPU `lidar` 覆盖首次实现 | xacro 模型路径错误，未加载覆盖模型；G4 失败 |
| 95008 | 修正覆盖模型路径，实际使用 CPU `lidar` | `/scan` 消息数为 0，SLAM/OccupancyGrid 失败；清理 PASS |

## 源码修改

- `scripts/c3/run_c4_1_c1_real_capture.py`：新增 `laser_scan_sample_evidence()`，保存有限/在范围内/非有限计数、范围界限、frame 和时间戳；保持原有 fail-closed 门禁。
- `scripts/c4/tests/test_bookstore_s1_laserscan_readiness.py`：覆盖空/非有限/越界/有效扫描反例，并检查正式 callback 接入。
- `scripts/experiment1/s1_benchmark_launch.sh`：关闭不属于 S1 数据链的 RViz；增加可追溯 CPU `lidar` 诊断覆盖入口。该覆盖未取得有效 `/scan`，不作为正式配置批准。
- `scripts/experiment1/run_s1_return_pilot.py`：允许记录本次显式图形软件渲染和 CPU LiDAR 诊断开关。
- `scripts/experiment1/config/experiment1_s1_staged_capture_v2.json`：同步实际 launcher SHA 和 canonical configuration ID，未改变算法、World、起点、导航参数或 C1 规则。

## 测试与验收完整性

详见 `TAG_CH2_TASK_TEST_MATRIX.json`。最终源码上实际执行并通过：Python 编译、Shell 语法、S1 V2 生产契约测试（5/5）、LaserScan 专项测试（14 项）、既有 Explorer Readiness 生产函数测试。真实 ROS 结果仅支持“故障被正确观测并拒绝”，不支持“Bookstore 运行成功”。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮正式入口依赖的源码、配置和专项测试均纳入本次 Algorithm 提交；镜像、Nav2/SLAM 系统包和大型原始日志留在外部并记录身份。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`：报告明确保留真实失败状态；完整探索、C1、Problem 选择和 C2/C3 相关强制项均未伪造 PASS。

`CORE_READINESS_EVIDENCE_COMPLETE: PASS`；`FULL_DIAGNOSTIC_EVIDENCE_COMPLETE: PARTIAL`：关键小型结果已索引，完整 ROS 原始日志保留在仓库外，未将大型日志提交 Git。

## 后续边界

本轮不具备下一阶段正式 C2/C3 条件。需要后续审查批准的方向是：在不改变论文方法和实验 World 定义的前提下，为验证过的 Bookstore 图形/传感器运行环境建立新的可复现配置；不得仅通过放宽 LaserScan 门禁、接受全非有限扫描或伪造 `/scan` 来继续。
