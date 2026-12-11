# TAG_CH2-E2 世界坐标进展统计：验收矩阵与证据

本矩阵在修改生产代码前创建，以下为执行后的实际结果。生产入口为 Explorer `ingestRawMapUpdate` → `observe_endgame_progress` → `evaluate_ours_endgame`；回调经 Node 写入 JSONL。测试直接驱动生产 C++ Core，地图和 TF 是合成输入；真实证据另列。

| 要求 | 实际输入和断言 | 结果 |
|---|---|---|
| T1 | 相同已知地图，新增面积精确 0 | PASS |
| T2 | 整格扩展/重索引，新面积与原合法算法一致 | PASS |
| T3 | 微小非整格平移，未因整数对齐重置 | PASS |
| T4 | 0.5、0.3 格平移，世界区域正增量，不低于独立 Oracle | PASS |
| T5 | 多格非整数平移，不能以相同数组下标判定对应 | PASS |
| T6 | 正常地图扩展，新边缘已知面积计入 | PASS |
| T7 | 未知变已知，明确新增格不漏算 | PASS |
| T8 | 已知格完整退回未知，`KNOWN_CELL_REVERTED_TO_UNKNOWN` 重置 | PASS |
| T9 | Frame、Resolution、旋转、数据长度、非法原点/范围，拒绝 | PASS |
| T10 | 既有时间戳、TF、运动断续及地图间隔反例 | PASS |
| T11 | 35 个连续合法地图输入形成 ≥30 s 窗口，并传到条件 D | PASS |
| T12 | 持续揭示已知区域使 D=false | PASS |
| T13 | 旧大未知连通域及未知边界反例使 E=false | PASS |
| T14 | 旧 Heuristic/Original 隔离测试，Endgame 不介入其运行 | PASS |
| P1 | 160 组随机世界位移、Bookstore 分辨率、非规则已知区域、地图扩展、往返平移：生产上界 ≥ 独立几何集合差；明显新增区域单独检查 | PASS |
| P2 | 143,558 格 Debug 全已知、非整格移动，单次端到端比较约 100,793 µs；真实 78002 最大 145,122 格、比较最大 52,593 µs，P95 29,787 µs；无新增动态面积缓存，保留既有前张地图 | PASS，见性能限制 |
| H | 77002 的 25 张 reset 地图逐张 SHA 校验；只有 generation 24→25、117→118 两组原始相邻对，23 组缺前图；独立世界几何核算两组均有完整旧已知格消失，应保守拒绝 | PASS（按合同完成可重建范围审计）；完整 30 s 历史回放 `NOT_AVAILABLE` |
| R | 冻结 SHA 的 Jazzy Debug：Explorer 12/12、Algorithm Core 17/17、相关 Adapter 6/6；Endgame 和 Node 专项均通过；三个 compile_commands 均确认 `NDEBUG` 未定义 | PASS |
| F | 78003 无 Gazebo Preflight、78002 S1 Shadow：参数与身份回读 PASS；一次 Start；三次 ≥30 s 评价；自然前沿耗尽、返航成功、Stop/Cleanup | PASS |
| G | 原始证据 GitHub Release 下载回读：SHA 一致，219/219 文件内容一致；Explorer 提交已推送；Algorithm 本轮显式提交与远端 SHA 核对 | 原始证据 PASS；Algorithm 提交后核对 |

测试文件：Explorer `test/test_ours_endgame.cpp`、`test/test_control_service_and_idle.cpp`。日志位于 `/home/robot/TAG_CH2_WORLD_PROGRESS_VALIDATION_20261212/`，其中 `core_ctest_frozen.log`、`explorer_ctest_frozen.log`、`adapter_ctest_frozen.log` 为最终冻结构建。Adapter 全套 28 项在早期未固定 Explorer SHA/缺外部 C1 清单时有 5 项环境或旧夹具失败；修正 overlay 后，任务相关的 6 项全部通过。不能把这记成全套 Adapter 28/28。

生产 `known_difference_upper` 对每个已知格计算世界矩形与最多 2×2 个候选旧格的交集，向上补偿浮点误差。两次调用分别计算新已知和旧已知损失。完整旧已知格丢失时重置；局部边界损失计入保守进展。因此小面积新已知不会被数值容差抹掉，地图往返位移可能高估进展、延缓早停。测试的独立几何 Oracle 用不同的世界坐标分割方式，避免复制生产索引算法。

真实 Shadow 中 20 次 `KNOWN_CELL_REVERTED_TO_UNKNOWN` 和 3 次 `MAP_STAMP_NON_MONOTONIC` 仍触发重置，说明允许非整格平移并未绕过来源可靠性门禁。SLAM 地图的世界对齐面积属于**栅格已知区域**，不证明真实物理观测或 SLAM 变形已被校正。P2 为 Debug 模式和一个真实场景的观测值，不是实时系统最坏延迟保证。

复现入口与命令记录：Jazzy Debug 冻结构建在 `/home/robot/TAG_CH2_WORLD_PROGRESS_VALIDATION_20261212/`；容器内加载其 `install/setup.bash` 后对 `build/frontier_exploration_ros2`、`build/tag_ch2_path_refinement`、`build/tag_ch2_ros_adapter` 分别执行 `ctest --output-on-failure`（Adapter 用 `-R 'test_tag_ch2_(planner_query_contract|online_admission|decision_ros_bridge|planner_action_executor|real_decision_oracle|real_refreeze)'`）。真实入口为 `bash scripts/e2/run_endgame_multistart_bookstore.sh --real-execution-authorized /home/robot/TAG_CH2_WORLD_PROGRESS_VALIDATION_20261212 /home/robot/TAG_CH2_E2_WORLD_PROGRESS_SHADOW_78002 78002 S1 shadow`。派生分析执行 `python3 scripts/e2/analyze_ours_endgame_pilot.py --root /home/robot/TAG_CH2_E2_WORLD_PROGRESS_SHADOW_78002 --output-dir /home/robot/TAG_CH2_E2_WORLD_PROGRESS_SHADOW_78002/analysis --deployment-manifest /home/robot/TAG_CH2_WORLD_PROGRESS_VALIDATION_20261212/deployment_manifest.json`，再运行本轮 `analyze_world_progress_shadow.py` 绑定原件。上述真实运行仅执行一次；78001/78003 是无 Gazebo Preflight。
