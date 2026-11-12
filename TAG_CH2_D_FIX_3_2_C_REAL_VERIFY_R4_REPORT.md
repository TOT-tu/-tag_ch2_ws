# TAG_CH2-D-Fix-3.2-C-REAL-VERIFY-R4 报告

状态：`COMPLETE（真实实验执行完成）`

本轮一次受控真实窗口达到 `LEVEL-3 REAL_DECISION_CLOSED_LOOP_VERIFIED`。该结论仅表示本轮真实单边查询、Admission、工作矩阵更新和最终DP闭环成立；严格地图同源仍为 `NOT_VERIFIED`。

## 运行身份与环境

- 算法仓库：`8329145c8d56d6247fdace45865a510a57a438a8`。
- 探索器仓库：`37db975e0ec26cba504a194b0d5dad2a22d6d012`。
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，镜像ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- ROS 2 Jazzy；bookstore、SLAM Toolbox、Nav2、`/planner_server`和`GridBased`均正常可用。
- 最终Debug overlay：`/tmp/r4ws_current`，配置为 `CMAKE_BUILD_TYPE=Debug`、`BUILD_TESTING=ON`，编译数据库未定义`NDEBUG`。
- 实际probe：`/tmp/r4ws_current/install/tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_real_decision_probe`，SHA-256 `35f76e231b18b15ec5c1972d87522d59c0f6b172de3bb64d9a5adcd75141abb5`。
- 实际探索器：`/tmp/r4ws_current/install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_explorer`，SHA-256 `f73d3303806b0965c0a1fe1bb2f199c5158a9877e745d5db91c984310cce12a6`。

首次只读符号链接构建的冷闲置探索器报告`source_revision=UNKNOWN`。该实例尚未Start，也未启动probe或提交Action；随后停止该实例、修正容器Git安全目录，并在新的隔离overlay重建。正式运行实例报告的revision为探索器当前SHA，未关闭或绕过来源检查。

## 实验组织

实际运行次数：1次，`run_id=4401`。

顺序为：启动bookstore/SLAM/Nav2；启动唯一正式探索器且`autostart=false`；先启动候选记录器；再启动`enable_real_query=true`的probe；确认候选Topic有1个发布端、2个兼容订阅端且`/compute_path_to_pose`有Nav2服务端；最后调用正式control Start。probe完成后调用正式Stop，并再次确认状态为`idle`。

候选记录器和probe都在Start之前建立订阅。验证节点只使用`ComputePathToPose`，未发送`NavigateToPose`；正式探索器按其既有策略负责机器人导航。

## 候选、冻结与currency

- 记录器收到1个真实新批次：session `frontier-explorer-1794491471281187355-1`、batch 1、revision `37db975e0ec26cba504a194b0d5dad2a22d6d012`。
- 来源类型为`MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION`，事件`NORMAL_SELECTION`，候选数3。
- probe收到1个候选批次，无map/candidate/joint/freeze拒绝，分类为`LEGAL_FREEZE_CREATED`。
- 冻结身份：decision 1、freeze 1、joint snapshot 1、map snapshot 689、candidate pool snapshot 1、map epoch 0、occupancy content 1、cost content 26。
- `candidate_count=3`，`K_eff=3`。

完整诊断共5条：`INITIAL_FREEZE_CURRENCY`、一次查询前`DECISION_CURRENCY_OBSERVATION`、`PRE_SUBMIT_CURRENCY`及两次后续`DECISION_CURRENCY_OBSERVATION`。全部为`CURRENT`，全部变化标志为false，`reasons=[]`、`fence_changed=false`、`decision_hard_invalid=false`。

`currency_diagnostics_truncated=false`，丢弃数量0。R3硬失效本轮未复现；不存在首次硬失效观察，故 `Δt_invalid=NOT_IDENTIFIABLE`，不使用决策总时长替代。

## 真实Action、Admission与最终DP

- 决策选择查询边`0 -> 1`，`submitted_q=1`、`phase1_used=1`。
- 真实`ComputePathToPose`：Goal已发送并接受，终态确认，状态`SUCCESS`，Nav2 error code 0，路径103点，cleanup为`NOT_REQUIRED`。
- `at_submit`、`at_complete`、`at_use`均为`CURRENT`。
- Admission为`B3_CURRENT`并接受；`cost_before=2.5317260866894173`，`cost_after=2.614412396220536`。
- 工作矩阵revision更新为1，`real_cost_applied=true`。
- 最终DP执行，`dp_solver_count=1`，`selection_status=ONLINE_SELECTED`，首目标2，序列`[2,3,1]`。
- 终止阶段`QUERY_SELECTION`，停止原因为`QUERY_BUDGET_EXHAUSTED`，原因是当前序列无合法未尝试边；这发生在已完成一次预算内查询和最终DP之后。

Action、Admission、query trace、矩阵revision和最终DP证据相互一致，因此本轮达到LEVEL-3。未通过`runtime_source`字段单独推断等级。

## 五个问题的明确回答

1. 收到真实新候选批次：是，记录器和probe均收到batch 1。
2. 建立合法冻结：是，完整冻结身份如上。
3. 硬失效触发字段、阶段和时间：本轮无硬失效，所有诊断为`CURRENT`；触发字段与时间均为`NOT_IDENTIFIABLE`。
4. 真正提交并完成Nav2规划Action：是，真实Goal接受并以`SUCCESS`可信终态完成。
5. 最高等级：LEVEL-3，因为真实Action完成、代价通过Admission进入工作矩阵，并由更新矩阵完成最终在线DP。

## 证据与未解决问题

外部证据目录：`/home/robot/TAG_CH2_D_FIX_3_2_C_REAL_VERIFY_R4_20261112`。

关键文件：

- `runtime/build_current_revision.log`、`runtime/identity.txt`、`runtime/binary_sha256_current.txt`；
- `run_01/prestart_graph.txt`、`control_start.log`、`control_stop.log`、`control_stop_confirm.log`；
- `run_01/recorder/TAG_CH2_B2_2_3_A_REAL_SUMMARY.json`；
- `run_01/TAG_CH2_D_FIX_3_2_C_AUDIT.json`、`parsed_summary.json`、`probe.log`。

未解决问题：严格地图同源仍为`NOT_VERIFIED`；单次成功运行不构成统计重复性或论文性能结论。唯一优先建议是先由ChatGPT审查本轮原始Action/currency/Admission/DP交叉证据，再决定是否进入后续交付门禁；不应自动扩大真实实验次数。

本阶段未修改算法或探索器源码。大型日志和原始JSON留在仓库外，Git只交付本报告。
