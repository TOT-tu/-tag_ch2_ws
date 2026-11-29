# TAG_CH2-E1-FINAL-RUNTIME-CLOSEOUT

## 状态

```text
Task: TAG_CH2-E1-FINAL-RUNTIME-CLOSEOUT
Status: INCOMPLETE
E1 acceptance: INCOMPLETE
ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL
RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS
```

本轮没有把前轮3次闭环与本轮结果拼接。新授权运行应用层Stop已确认，但本轮只形成2次连续严格精化闭环，未达到Level 4的3次要求；因此不得报告COMPLETE。

## F1—F6

### F1 停止信号核查

前轮原始证据已确认Explorer先于临时Stop客户端启动收到SIGINT/SIGTERM，最初信号发送者仍为`SIGNAL_ORIGIN_NOT_DETERMINED`。本轮未使用外层`timeout`终止Runner；运行结束由受控监测/人工有界恢复路径触发，Stop由同一持久ROS控制会话发送。前轮信号来源结论没有被无依据改写。

### F2 应用层停止

新增`e1_control_session.py`作为本轮Runner持久控制客户端，并在Explorer节点增加瞬态本地可靠的`/explore/control_state`状态事件。实际停止证据：

- `accepted=true`；
- `scheduled=false`；
- 状态事件从`running`转为`idle`，原因为`idle_after_stop_request`；
- `IDLE_CONFIRMED`事件在同一控制会话中记录；
- 前轮7个决策查询清理确认不适用于本轮；本轮4个决策均记录`query_cleanup_confirmed=true`；
- 2个NavigateToPose均有终态4。

进程组和容器随后完成安全清理。容器删除是最后兜底，不被解释为应用层Stop本身。

### F3 运行结束衔接

Runner不再使用短于控制客户端合法等待的外层10秒Stop超时；显式监测器已接入目标/预算/`REDECISION_EXHAUSTED`事件。实际本轮在监测器旧版解析器遇到非数字汇总文件名后停止写入，随后经有界诊断触发同一持久控制会话Stop；因此“自动目标识别在本轮完整运行”仍为`PARTIAL`，不能宣称已由自动门禁完成。

### F4 严格闭环分析器

`analyze_e1_runtime.py`现在：

- 要求session、batch、decision、selected source、dispatch、接受UUID和终态UUID一致；
- 对重复/冲突事件不再以字典覆盖默默接受；
- 区分Planner提交、提交前拒绝和可信SUCCESS结果；
- 零数值变化不计精化；
- 具备UUID失配、决策身份失配和无实际代价变化反例。

当前4个反例/正例单元测试全部PASS。前轮原始证据重新复核结果保留3次连续严格精化闭环：`previous_closure_review.json`，SHA-256 `1314538572c08d1fb844f08401f74e6717ee1a6ed4166c011b9d2889263252de`。

### F5 Currency

前轮D2、D6、D7的直接原因仍为`raw_cost_changed`，没有修改阈值或放宽门禁。本轮未重新解释为成功。现有版本字段属于冻结/当前一致性观察中保存的receive/content版本，raw cost变化由内容比较路径判定；在不重新运行底层观察的前提下，无法把前轮“版本字段前后一致”进一步还原为独立的跨消息版本演化，因此保留`RAW_COST_CHANGE_MECHANISM_PARTIAL`。

### F6 最终真实运行

使用新的独立证据目录和冻结部署完成一次实际Start；前一次预启动尝试因Runner函数调用顺序错误在Start前失败，未发送Start，随后修复并重新完成唯一正式Start。第二次正式运行安全停止，但Level 4失败。

## 测试矩阵

| 项目 | 实际命令/断言 | 结果 | 证据 |
|---|---|---|---|
| T1 | Explorer生产节点控制Service测试；Start→Stop→状态事件`running`/`idle`→订阅清理 | PASS | Explorer `test_control_service_and_idle`，Debug CTest |
| T2 | Runner持久控制会话及重复清理门禁；Stop未确认不得报告正常成功 | PARTIAL | `e1_control_session.py`，本轮状态事件；异常信号仿真未作为真实ROS PASS |
| T3 | 目标/预算/`REDECISION_EXHAUSTED`监测、Core/Node状态传播、原有MRTSP回归 | PARTIAL | `monitor_e1_runtime.py`、Explorer 8/8；本轮监测器旧版解析异常后手动有界恢复 |
| T4 | 正确身份、UUID失配、决策身份失配、无实际代价变化；前轮证据重读 | PASS | 分析器4/4，`previous_closure_review.json` |
| T5 | Jazzy Debug联合构建；Explorer 8/8；adapter 22/24，其中2个已知历史C4 fixture因外部绝对路径缺失失败；关键目标未定义`NDEBUG` | PASS（受前序fixture裁决约束） | 外部`explorer_ctest.log`、`adapter_ctest.log` |
| T6 | 新运行Level 1—4、应用Stop、IDLE、Oracle、Action、进程和容器清理 | FAIL | `run_final2/final_summary.json`、`runtime_stop_timeline.json`、`process_cleanup_summary.txt` |

## 新运行结果

源码与部署：

- 实际运行算法源码：`b4675d173767410e59ff082e1f627ac2447ecb79`；最终算法仓库报告提交为`cb00905e6cb1eb8b08330857000eebc9ff0b1ba4`。
- Explorer：`dd995ecd94a59f7dd705338f3c3a8f519f7b8e4f`。
- Jazzy镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- Manifest SHA-256：`5a9016e04eb2818e0a35cf5a585db968a833cd37787cc6f722b5ae5a13c50779`。

预算消耗：

- Bookstore启动尝试：2/2；第一次在Start前因Runner调用顺序错误退出；第二次正式运行。
- Explorer Start：1/1，且`accepted=true, scheduled=false`。
- 正式决策：4/15；Planner提交：5/45；NavigateToPose：2/10。
- 正式运行窗口未达到600秒，因`REDECISION_EXHAUSTED`后停止。
- 本轮新运行闭环：Level 1 PASS，Level 2 PASS，Level 3 PASS，Level 4 FAIL（最长连续2）。

| decision | dispatch | action终态 | 严格闭环 | 精化闭环 |
|---:|---:|---:|---|---|
| 1 | 1 | 4 | PASS | PASS |
| 2 | 2 | 4 | PASS | PASS |
| 3 | — | — | FAIL | FAIL |
| 4 | — | — | FAIL | FAIL |

决策3为初始冻结准备超时，决策4为`DECISION_CURRENCY_CHECK`硬失效；本轮未伪造导航成功。

## Stop时间线

时间均为同一控制会话的`CLOCK_MONOTONIC`纳秒：

| 事件 | 时间 |
|---|---:|
| SESSION_STARTED | 112851391514703 |
| running状态事件 | 112897869800724 |
| Start响应 | 112897878688949 |
| Stop请求发送 | 112974052271001 |
| idle状态事件 | 112974066817710 |
| Stop响应 | 112974067570706 |
| IDLE_CONFIRMED | 112974075269904 |

进程清理和容器删除记录在`process_cleanup_summary.txt`及容器删除前状态快照中。完整原始日志、决策trace、安装目录和容器文件未纳入Git。

注意：本轮`run_final2/cleanup_stop.log`被旧的清理分支覆盖，内容错误地写成未发送Stop；该文件不作为Stop结论依据。实际应用层Stop以同一运行目录中的`runtime_stop_timeline.json`、`control_session.log`和`process_cleanup_summary.txt`交叉确认。该覆盖缺陷已在源码中修复，但本轮运行不能被事后改写。

## 证据位置

外部根目录：`/home/robot/TAG_CH2_E1_FINAL_RUNTIME_CLOSEOUT_20261129`。

- 新运行：`run_final2/`；逐decision原始JSON、trace、Explorer日志、Start/Stop会话、Manifest身份和清理记录均保留。
- 前轮重核：`previous_closure_review.json`，原始输入保持只读。
- 本轮Manifest：`deployment_manifest_v4.json`。

关键SHA：

- `run_final2/final_summary.json`: `365643735ec006577fe57d0ec27dddc647ee07fc60225089ba83088f343763fc`
- `run_final2/runtime_stop_timeline.json`: `578fa04b33981cb169ce76dfeb8ef628ea0c97ab9119a21789776b7e2f1b61`
- `run_final2/process_cleanup_summary.txt`: `653ed9f38ffe04878da3e58ee23af6346c2874fa3f1ce1abc8b064e42d35f87`
- `run_final2/frontier_explorer.log`: `2bb77b31fef2a504b2f15871cfda0247c9b206adc5e0a607eb6f0bb295717343`
- `run_final2/control_session.log`: `89ddb12be2d38fd0d2a20a89d90e5555ddaa388530e9f0f063d7413875981258`

## 遗留问题

1. 本轮Level 4未达到，不能进入正式论文对比实验。
2. Runner自动监测器需在新授权下补做非数字汇总文件过滤的生产回归；本轮保留了应用层Stop成功，但自动监测路径不得据此标记COMPLETE。
3. 仍需审查benchmark子进程的显式进程组收敛，避免仅依赖容器删除完成最终清理。
4. `raw_cost_changed`机制解释保持`RAW_COST_CHANGE_MECHANISM_PARTIAL`。

本任务完成后停止，不将本轮工程运行纳入论文统计，不自动进入下一阶段。
