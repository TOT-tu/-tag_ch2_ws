# TAG_CH2 Ours endgame policy — 测试与验收证据

任务：TAG_CH2-E2-OURS-ENDGAME-TERMINATION-POLICY-AND-BOOKSTORE-PILOT。日期：2026-12-11（Asia/Shanghai）。状态：COMPLETE（正式交付，待独立审查）。

开发前已建立 T1–T12、Runner、Debug 和 Pilot 矩阵；以下为最终实际结果。合成输入进入生产入口，不注入最终停止资格。Core 正例由地图、候选、TF 时间/位姿历史计算 A–E；Action 传输可模拟。Node 直接调用 callback 的测试只证明 ROS 事件路由及文件落盘，不用于证明资格计算。

|要求|生产入口/实现|实际断言与观察|实际用例|状态|
|---|---|---|---|---|
|T1|`try_send_next_goal → evaluate_ours_endgame`|off：仍请求原 Ours 序列；无评价/停止|`T1OffPreservesSelection`|PASS|
|T2|`同上`|shadow：真实计算 eligible=true，仍请求选择，无返航|`T2ShadowOnlyObserves`|PASS|
|T3|`同上 → independent stop callback`|地图/运动/候选计算 A–E 全真；不请求 Ours；batch/session/goal 身份不变|`T3LowGainStopsBeforeSelection`|PASS|
|T4|`evaluate_ours_endgame → bounded 8-neighbor flood`|A–D 真、E 因大未知域为假；正常请求 Ours|`T4SmallDoorLargeUnknownRoom`|PASS|
|T5|`ingestRawMapUpdate → observe_endgame_progress → evaluator`|历史不足/静止/缺或过旧 TF/不可信几何时间均不授停止|`T5InsufficientHistoryOrMotionContinues`|PASS|
|T6|`scheduler → existing compute_visible_reveal_gain`|候选多或可见长度高：继续 Ours|`T6ManyOrHighGainContinues`|PASS|
|T7|`Core constructor；E1/E2 argument gate`|Heuristic active 拒绝；off 仍原选择；运行目录创建前拒绝|`T7HeuristicActiveRejected`|PASS|
|T8|`Core constructor；Native MRTSP dispatch`|Original active 拒绝；off 仍 frontier 派发|`T8OriginalActiveRejectedAndOffUnchanged`|PASS|
|T9|`scheduler and Action response/result callbacks`|真实已接受 Goal、cancel/handle/recovery 门禁；结果等待异常的 sticky 锁存阻止终止|`T9ActiveCancelAndUntrustedHandleBlockReturn`|PASS|
|T10|`scheduler → independent callback → original return/result → Stop`|仅一个返航；终态4后 RETURN 成功一次；无自然耗尽；Stop 后 IDLE|`T10IndependentStopReturnSuccessAndIdle`|PASS|
|T11|`original return result callback`|ABORTED 不发布成功、不置 return_completed；Stop/取消终态闭合|`T11FailedReturnCannotPublishSuccess`|PASS|
|T12|`scheduler empty-candidate branch`|自然耗尽仅原 completion 回调；无 endgame evaluation/stop|`T12NaturalExhaustionUnchanged`|PASS|

附加四个 Core 用例覆盖：缺/过旧 TF 元数据；结果 future 丢失后仍不能主动终止；未知域触边及 bounds 缺失；地图非整 cell 原点移动、分辨率/来源/时间变化、known→unknown 和几何扩展。扩展新增未知区域不会被地图尺寸变化误记为新增已知面积。

## 当前源码与环境

Algorithm runtime：`b4bb9780c6df3a9d380b1e9e58436967766bba6e`；Explorer runtime：`488574f9f83a063975fa33a60da83b674bb8f07b`。Jazzy Debug，固定镜像 `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`；外部工作区 `/home/robot/TAG_CH2_ENDGAME_VALIDATION_nLqmOq`。源仓只读，构建产物不在 Git。

|验证|实际命令/入口|结果|证据范围|
|---|---|---|---|
|Jazzy Debug 构建与回归|`bash scripts/e2/verify_lightweight_production.sh /validation`（固定镜像内）|核心17/17、Adapter相关6/6、Explorer12/12 CTest目标；包含 endgame 16、Control Node 42 gtest cases|SYNTHETIC_TEST|
|断言有效|同一入口扫描三个 compile_commands|`NDEBUG_NOT_PRESENT`；测试编译 `-g`、无 `-DNDEBUG`|STATIC_REVIEW + build evidence|
|跨脚本/门禁/指标/退出清理|`PYTHONPATH=scripts/e1:scripts/e2 python3 -m unittest scripts.e1.test_prestart_parameter_gate scripts.e1.test_runner_prestart_gate_integration scripts.e1.test_runner_exit_diagnostics scripts.e2.test_episode_metric_boundary scripts.e2.test_experiment_metrics scripts.e2.test_nav_stall_observer_e1_e2_integration scripts.e2.test_capture_e2_runner scripts.e2.test_ours_endgame_workflow`|67/67|SYNTHETIC_TEST|
|真实生产 Monitor → Cleanup|`test_ours_endgame_workflow.py` 用原始格式日志进入 analyzer/monitor，再执行实际 cleanup 函数|独立停止不被改写为耗尽；失败返航不完整；STOP 确认及退出状态保留|SYNTHETIC_TEST|
|Manifest|`runtime_guards.py validate-manifest`|MANIFEST_VALID，实际 executable/node-library 身份核对|STATIC_REVIEW + deployed content|
|完整无 Gazebo Preflight|`run_ours_endgame_bookstore_pilot.sh --preflight ... 76001`|Capture→E2→E1 PASS，未启动 Benchmark/Explorer/Action；容器删除|REAL_ROS_VERIFIED（仅预检）|
|一次正式 Pilot|同一 wrapper `--real-execution-authorized ... 76002`|G0–G8 PASS；一次 Start；自然耗尽、返航、Stop/IDLE、清理|REAL_ROS_VERIFIED|
|地图内容绑定|生产 Node 保存全部20次评价地图；离线绑定校验|20/20 PASS；错误 stamp/origin/data长度反例拒绝|REAL_ROS_VERIFIED + SYNTHETIC_TEST|
|原始证据远程内容回读|Release 下载后读取 tar 内每一份普通文件并比较原件|172/172 内容一致|REMOTE_CONTENT_VERIFIED|

复现完整生产命令和试验次数见 Pilot 报告。原始测试输出、XML、参数回读、部署及门禁保存在 `TAG_CH2_OURS_ENDGAME_EVIDENCE/`；索引区分 ORIGINAL_LOG、STRUCTURED_TEST_RESULT 与 REPORT_SUMMARY。无阶段清单，不执行无关阶段验证器。

## 有界故障与修复记录

1. 最初跨脚本检查假定在线服务已有 `max_refreezes` 参数，实际在线预算硬编码0。新增只读0参数并拒绝非零；预算和 Input Refresh 机制不变，最终回读通过。
2. 一次 Python unittest 调用缺少本项目 PYTHONPATH，导致 import 失败；按真实导入路径补齐后通过，没有删减断言。
3. 新增地图落盘断言曾失败：仅执行 CMake build 后，LD_LIBRARY_PATH 仍加载安装目录旧 node library。读取真实失败输出后，使用 colcon 完整安装并重验；两个目标 PASS。失败原文 `initial_map_binding_failure.txt` 保留。最终冻结版本重新构建安装、全套相关 CTest PASS。
4. Algorithm 首次 Git push 遇到 gnutls TLS handshake 中断；有界 HTTP/1.1 重试成功。一次 Release 创建早于该 push 完成而返回 target_commitish invalid；确认远端提交后再创建成功。均不涉及新 ROS 运行。

## 验收边界

真实早停触发为 NOT_OBSERVED；覆盖率为 COVERAGE_NOT_VERIFIED；策略效率/通用阈值/论文优势均未验证。合同允许自然完成且不触发，故本轮工程任务完成不表示上述研究结论通过。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式入口和279项追踪依赖见 JSON 清单。`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`：全部强制功能测试已执行；实际未触发/未验证内容保留原状态。下一阶段不自动执行。

交付格式检查发现Python csv默认CRLF被Git识别为行尾空白。离线分析器显式输出LF；七份CSV经标准csv.reader逐行比对，字段和值不变。仅改派生CSV换行，不修改任何原始运行日志；不需要重跑ROS或重建C++。

Git whitespace检查仅保留原始失败日志中三条TF警告的原始尾随空格；原字节和SHA不变。其余源码/报告/CSV检查通过，不为格式门禁修改原始日志。
