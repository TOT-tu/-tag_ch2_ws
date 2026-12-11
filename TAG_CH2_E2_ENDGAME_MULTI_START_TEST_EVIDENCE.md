# TAG_CH2-E2-ENDGAME-MULTI-START-BOOKSTORE-VALIDATION 测试与验收证据

状态 `INCOMPLETE`（S1-A 核心问题触发合同停止门禁）。本矩阵在开发前建立并在 S1-A 后按真实行为更新。`PASS` 仅表示该行完整子要求满足；真实运行没有执行的组合保留 `NOT_RUN`。

|ID|生产入口、实现位置|测试命令与实际断言|实际观察、范围、状态|证据|
|---|---|---|---|---|
|P1|Explorer `ingestRawMapUpdate()`→`observe_endgame_progress()`，`frontier_explorer_core_endgame.cpp`及Node落盘|Jazzy Debug `ctest --test-dir /validation/build/frontier_exploration_ros2 -R test_ours_endgame --output-on-failure`；20项用非空连续地图产生>30s窗口，异常stamp/间隔/TF/几何/已知回退/运动拒绝；真运行重置逐条有原因和快照|合成反例 PASS；S1-A 17评价/25重置都可绑定，**真实连续性 FAIL**：25次`MAP_ORIGIN_NON_CELL_SHIFT`，最长评价18.65s；本项整体 `FAIL`|`retest_endgame_final.log`、`TAG_CH2_E2_ENDGAME_MULTI_START_RESETS.csv`、原始reset JSONL/25张图|
|P2|Explorer `try_send_next_goal()`→`evaluate_ours_endgame()`，收益合法观测点|20项 C++ 用raw/costmap未知、已知自由、障碍、距离及边界反例；77002 D17快照对目标/观测点坐标查格|合成 PASS；真实2个候选目标Raw/Global=-1，观测Raw=0、收益0/0.45，等级均为`ALTERNATE_KNOWN_FREE_OBSERVATION_ESTIMATE`；**目标本身安全资格未证明**，故整体 `PARTIAL`|`TAG_CH2_E2_ENDGAME_MULTI_START_CANDIDATE_GAIN.csv`、原始评价与图|
|P3|原有 Explorer Ours/Endgame 与 ROS adapter|Debug CTest Core17、Adapter6、Explorer12，Node routing/文件写入42项；`NDEBUG_NOT_PRESENT`|三组回归均 PASS，真实ROS adapter/Explorer用对应二进制身份成功运行；`PASS`|`core_ctest_frozen.log`、`adapter_ctest_frozen.log`、`explorer_ctest_frozen.log`、`retest_endgame_node.log`、部署Manifest|
|P4|E1 launch.sh→`spawn_robot.launch.py`；`prepare_multistart_spawn.py`|`python3 -m unittest scripts.e2.test_endgame_multistart_preflight scripts.e2.test_endgame_multistart_analysis -v`；校验模型几何/Launch身份/错误世界拒绝；77002核实实际Launch、Gazebo创建、TF/odom及返航|S1模型0.4773m和真实Spawn证据 PASS；S2模型0.6895m，但无真实Spawn；直接Gazebo world pose查询未取得，故 `PARTIAL`|起点配置、`spawn_clearance.json`、77002 benchmark.log、返航终态|
|P5|Capture→E2→E1；S1-A/B、S2-A/B|生产入口记录G0–G8、Persistent GetState、实际参数回读、唯一Start、Action终态、Stop/清理|S1-A真实 `PASS`；S1-B/S2-A/S2-B因合同停止 `NOT_RUN`；完整组合整体 `PARTIAL`|77002 episode、清理记录、`TAG_CH2_E2_ENDGAME_MULTI_START_EPISODE_MANIFEST.json`|
|P6|`python3 -m scripts.e2.analyze_endgame_multistart` 及原有详细分析器|按原件校验17评价图、25重置图、真实Start/自然完成/指标/清理；篡改图原点必须报`MAP_EVENT_BINDING_MISMATCH`|分析器真数据门禁 PASS；5个Python专项中2个是当前新增绑定测试，正例非空；统一覆盖参考与配对质量 `NOT_VERIFIED`，整体 `PARTIAL`|五份正式文件、`analysis_77002` 七类CSV、原始度量|
|P7|阶段Git与原始证据交付|显式暂存/审查双仓源码依赖；Release独立下载后逐一比较212文件内容|运行源码双仓已冻结推送，原始远端内容回读 `PASS`；交付HEAD须在提交后再核，完整任务仍 `INCOMPLETE`|`remote_readback.json`、Git HEAD/远端SHA|

## 实际执行与证据等级

- `SYNTHETIC_TEST`：Jazzy Debug 容器中冻结源码 Core17/17、Adapter6/6、Explorer12/12；末期20例，Node42项；`NDEBUG` 未定义。外部构建根 `/home/robot/TAG_CH2_MULTI_START_VALIDATION_UU657M`。Adapter 在最后的 Capture 根修复后重建和6/6复验，运行 SHA 与部署 Manifest 匹配。普通用户环境针对9个相关 Python 模块执行 `ENABLE_NAV_STALL_OBSERVER=false PYTHONPATH=scripts/e1:scripts/e2 python3 -m unittest scripts.e1.test_runner_exit_diagnostics scripts.e1.test_prestart_parameter_gate scripts.e1.test_prestart_topic_checks scripts.e2.test_capture_e2_runner scripts.e2.test_preflight_forwarding scripts.e2.test_three_mode_pilot_contract scripts.e2.test_ours_endgame_workflow scripts.e2.test_endgame_multistart_preflight scripts.e2.test_endgame_multistart_analysis`，60/60通过，完整输出 `python_host_targeted.log`。容器 root 中另一次组测有2失败/1跳过：root绕过权限反例，另一个独立清理片段缺变量；保留 `python_regression_final.log`。普通宿主机对全E1目录发现式测试又出现3个 `rclpy` 导入错误及1个测试工作目录错误，保留 `python_e1_host_final.log`；该命令在无ROS宿主机不具验收资格，未把失败抹掉或当作源码回归通过。
- `SYNTHETIC_TEST + ORIGINAL_LOG`：`python3 -m unittest scripts.e2.test_endgame_multistart_preflight scripts.e2.test_endgame_multistart_analysis -v`，5/5；真实25图全部绑定，修改首图原点的负例按预期被拒。无Gazebo预检77001失败：Capture 根过早创建，0 Gazebo/0 Start；修复旁路Manifest后77006 `PASS`，`run_exit=0 remove_exit=0 absent_exit=1`，仍0 Gazebo/0 Start。
- `REAL_ROS_VERIFIED`：77002 G0–G8与唯一Start，`two_stage_ours`/Lightweight/Shadow及预算读取自当前ROS参数；初始与30s稳定Readiness、Persistent GetState皆PASS；现场 RMW=`rmw_fastrtps_cpp`；自然耗尽、返航Action4、Stop(IDLE)、Oracle和进程清理全部闭合。证据 `/home/robot/TAG_CH2_E2_ENDGAME_MULTI_START_S1_A_77002/attempt_01`，原始日志及JSONL、时间线、指标准入文件。`run_exit=0 remove_exit=0 absent_exit=1`。没有CLI生命周期准入。
- `ORIGINAL_LOG`：212个原始文件含失败/成功预检和S1-A，压缩 SHA-256 `a2cd277a72474a3863b5a94f4bb83a4448c27e0a8b0ddfca363cb3351826f532`，GitHub [Release](https://github.com/TOT-tu/-tag_ch2_ws/releases/tag/endgame-multistart-s1-a-77002)；独立下载后归档SHA一致，212/212内容逐文件与本地原件一致，`remote_readback.json`。记录过的未产生日志保留 `NOT_PRODUCED`，不以派生证据伪造原件。
- `NOT_VERIFIED`：76002逐次重置原因、S2真实Spawn、S1-B/S2-A/S2-B、Active触发、配对收益、统一覆盖区域、目标处`-1`的严格通行资格及正式实验准入。S1-A 的正常完成只证明本次运行闭环。

## 复现与原件索引

当前报告只存小型结构化结果；真正原件在Release。离线分析复现：

```bash
python3 -m scripts.e2.analyze_endgame_multistart \
  --attempt /home/robot/TAG_CH2_E2_ENDGAME_MULTI_START_S1_A_77002/attempt_01 \
  --preflight /home/robot/TAG_CH2_E2_ENDGAME_MULTI_START_PREFLIGHT_77006/attempt_01 \
  --failed-preflight /home/robot/TAG_CH2_E2_ENDGAME_MULTI_START_PREFLIGHT_77001/attempt_01 \
  --manifest TAG_CH2_E2_ENDGAME_MULTI_START_EVIDENCE/deployment_manifest.json \
  --clearance TAG_CH2_E2_ENDGAME_MULTI_START_EVIDENCE/spawn_clearance.json \
  --output /home/robot/TAG_CH2_MULTI_START_DELIVERY_GENERATED
```

原始 `critical_evidence_index.json` 同时记录 `PRESENT_AND_READABLE` 和 `NOT_PRODUCED`。本次提取的 `TAG_CH2_E2_ENDGAME_MULTI_START_RESETS.csv`、`...CANDIDATE_GAIN.csv` 与七类 Decision/Planner/Navigation/Matrix/Events/Evaluation/Priority CSV 是 `STRUCTURED_TEST_RESULT`，来源于77002原件。旧分析器报告的 `OURS_ENDGAME_POLICY_NOT_TRIGGERED` 与本次0建议一致，但其旧式 `explorer_stop_reason` 会指向初始化事件；终止归因以 `runtime_stop_trigger.json`、指标边界事件和清理证据为准。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮正式脚本、配置、验证器和测试在双仓Git；运行时外部依赖为有内容身份的Benchmark镜像、world及原始证据。`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL` 对完整任务，原因是P1真实连续性失败、P2/P4/P5/P6部分验证、三次后续Episode未运行；没有把条件停止闭环写成完整多起点PASS。
