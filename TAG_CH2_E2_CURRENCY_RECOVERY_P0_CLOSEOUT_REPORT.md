# TAG_CH2-E2-CURRENCY-RECOVERY-P0-CLOSEOUT

## 状态

`INCOMPLETE / EVIDENCE_NOT_VERIFIED`

本轮完成了最终 Currency 刷新语义修复和 Explorer Baseline 分流修复，并在 Jazzy Debug 容器中完成受影响回归。尚未将 G6--G8 所要求的跨 Algorithm→ROS message→Explorer→新批次→新快照→新 `C_lower`→实际目标派发闭环压缩为一条可独立复核的确定性测试，因此不标记离线 P0 闭环完成。

## 实际修改

Algorithm：

- `tag_ch2_decision_cycle.cpp`：删除互相排除 `geometry_incompatible` 的旧 `raw_cost_only_change()`；统一使用 `input_refresh_eligible()`，并使该资格同时接受 raw Costmap 内容或几何变化（且其余身份/输入字段安全）。最终输出 Currency 首次发现该失效时返回 `RESTART_REQUIRED`、`INPUT_REFRESH_REQUIRED:RAW_COST_OR_GEOMETRY_CHANGED`，清空选中目标和序列。
- `test_tag_ch2_decision_cycle.cpp`：最终输出回归明确注入 `raw_cost_changed=true` 与 `geometry_incompatible=true`，断言阶段、刷新状态及旧目标作废。

Explorer：

- `frontier_explorer_node.cpp`：删除由 `recoverable_raw_cost_change` 自动设置 Baseline Fallback 的路径。输入刷新保持当前 TAG_CH2 策略；Baseline 仅由显式 Baseline 请求/结果驱动。
- `test_control_service_and_idle.cpp`：更新并补强输入刷新不进入 Baseline 的回归，同时保留恢复失败和身份门禁测试。

未修改 MRTSP、前沿搜索、Nav2、SLAM、风险/敏感性/统一代价、DP 数学定义或真实运行配置。

## 核心故障修复

| 项目 | 结果 |
|---|---|
| Final `raw_cost_changed=true` + `geometry_incompatible=true` | `STATUS_RESTART_REQUIRED` / `INPUT_REFRESH_REQUIRED` |
| 旧目标是否作废 | 是，`selected_first=null`、`selected_sequence=[]` |
| 是否采用旧矩阵/旧代价 | 否 |
| 是否自动进入 Baseline Fallback | 否 |
| Heuristic/Ours 当前策略身份 | 由正常 `REQUEST_MODE_REFINEMENT` 保持；本轮未声称真实重新派发闭环已完成 |

## 测试证据

执行环境：`autonomous-exploration-benchmark:jazzy-harmonic`，ROS 2 Jazzy，独立 `/tmp/tagch2_p0_ws`，`CMAKE_BUILD_TYPE=Debug`、`BUILD_TESTING=ON`。`compile_commands.json` 检查：目标测试包含 Debug 符号，未定义 `NDEBUG`。

- Path Refinement：`ctest --test-dir /tmp/tagch2_p0_ws/build/tag_ch2_path_refinement --output-on-failure`：16/16 PASS。
- Explorer：`ctest --test-dir /tmp/tagch2_p0_ws/build/frontier_exploration_ros2 --output-on-failure`：10/10 PASS。
- 受影响 ROS adapter：`ctest --test-dir /tmp/tagch2_p0_ws/build/tag_ch2_ros_adapter -R "test_tag_ch2_online_admission|test_tag_ch2_real_decision_oracle|test_tag_ch2_decision_ros_bridge" --output-on-failure`：3/3 PASS。
- 完整 ROS adapter：22/24 PASS；2 项既有历史 fixture 测试失败，缺失 `/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/.../problem_manifest.json`，未伪报为通过。

本轮专项映射：

| G | 结果 | 证据 |
|---|---|---|
| G1 Final Output 刷新 | PASS | `test_tag_ch2_decision_cycle` final-stage case |
| G2 几何变化不被排除 | PASS | 同一 case 注入 raw+geometry |
| G3 旧目标作废 | PASS | `selected_first`/sequence 断言 |
| G4 不进入 Baseline | PASS | `InputRefreshDoesNotSelectBaselineRequestMode` |
| G5 Heuristic 零查询语义不被改写 | PASS（离线逻辑） | existing zero-query decision-cycle tests |
| G6 新 Candidate Batch | NOT_VERIFIED | 缺少本轮跨仓闭环测试 |
| G7 新 `C_lower` | NOT_VERIFIED | 缺少本轮跨仓闭环测试 |
| G8 Explorer 实际新目标派发 | NOT_VERIFIED | 缺少本轮跨仓闭环测试 |
| G9 连续输入失败有界 | PASS（既有回归） | Explorer recovery-bound tests |
| G10 Stop/身份/Cleanup | PASS（既有回归） | Explorer + adapter focused CTests |
| G11 Ours Admission 未放宽 | PASS（回归） | `test_tag_ch2_online_admission`, `test_tag_ch2_real_decision_oracle` |
| G12 Ours 查询预算不重置 | PASS（回归） | Oracle budget and stale-action cases |

## 运行边界

Bookstore、Corridor、Gazebo、Explorer Start、NavigateToPose、ComputePathToPose、正式 Heuristic/Ours episode：均为 0。本轮仅使用 Fake/synthetic 测试，不授予真实运行权限。

## Git

Algorithm commit: `ed4c902` (pushed to `origin/main`). Explorer commit: `230a4b3` (pushed to `origin/tag-ch2-dev`). Both commits contain only the files listed above; the two historical untracked E1 files remain untouched and uncommitted.

## 后续缺口

需在下一轮离线任务中增加一个真正共享消息字段和请求身份的跨仓确定性 harness，至少捕获 Decision 2 刷新结果、Explorer recovery timer、Decision 3 新 batch/快照/C_lower、零查询 DP 和 dispatch 接口；完成后再将 G6--G8 从 `NOT_VERIFIED` 提升为实际结果。两个历史 fixture 缺失问题也需在拥有原始证据后单独恢复，不能由本轮源码修改掩盖。
