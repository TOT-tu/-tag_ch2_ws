# TAG_CH2-E1-CONTROLLED-RUNTIME-VALIDATION 报告

## 1. 正式状态

```text
Task: TAG_CH2-E1-CONTROLLED-RUNTIME-VALIDATION
Status: INCOMPLETE
E1 acceptance: INCOMPLETE
ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL
RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS
```

Level 1—4均取得真实证据，但最终Explorer Stop未得到应用层确认，因此不能将本任务标记为完成。`ACCEPTANCE_EVIDENCE_INTEGRITY=FAIL`表示强制验收T6未通过，并非证据文件损坏；本报告没有把进程或容器强制清理扩大解释为正常Stop成功。

## 2. 源码、部署与预算身份

- 算法生产源码：`03339dabf5097acb67c0182e96918c9141209891`。
- Explorer生产源码：`45cc8f55a196b09374decce00d278802ba60cb41`。
- 部署Manifest：`/home/robot/TAG_CH2_E1_CONTROLLED_RUNTIME_VALIDATION_20261129/deployment_manifest_v2.json`，SHA-256 `ee6e6d0f6d44e0e680655e787e1b4c08662988eacac934051613dbbc204528b1`。
- 实际安装根：容器内`/evidence/deployment_build_v2/ws/install`；Manifest同时验证可执行文件、项目动态库、实际加载文件及嵌入revision。
- 编译测试容器启动2次（授权上限3），均已删除。
- Bookstore启动2次（上限2）；Explorer Start发送并确认1次（上限1）。
- 正式决策7/15，`ComputePathToPose`提交11/45，`NavigateToPose`提交4/10。
- 首次环境启动在Start前因ROS图发现竞争被门禁阻断，Start计数为0；修复服务有界等待及进程组清理后，第二次环境启动发送唯一正式Start。没有未经授权的重试。

生产源码冻结提交先于真实运行；本报告提交后的算法仓库HEAD仅增加分析器、结构化结果、报告及台账，不替代上述实际构建来源。Explorer最终交付HEAD保持`45cc8f55a196b09374decce00d278802ba60cb41`。

## 3. V0—V4结果

| 阶段 | 结果 | 实际证据 |
|---|---|---|
| V0 | PASS | Explorer生产节点对当前`ONLINE_SELECTED`/`NO_VALID_DECISION`且cleanup未确认执行安全停止；过期结果不影响当前会话。真实`rclcpp_action` Fake `NavigateToPose`服务器验证实际UUID、pose、成功终态、dispatch关联和旧回调隔离。 |
| V1 | PARTIAL | Runner核对实际子进程、`/proc`映射、嵌入revision、Manifest、唯一Service provider；正确Manifest通过，篡改Manifest与未授权运行均在进程启动前拒绝。最终应用层Stop未确认，因此V1.4不通过。 |
| V2 | PASS | 第二次环境达到生命周期、时钟、TF、双Costmap及两个Action server门禁；唯一Explorer实例和唯一控制Service provider通过；Start已确认。 |
| V3 | PARTIAL | 真实决策与导航闭环达到Level 1—4；最终Stop未确认，故安全结束不通过。 |
| V4 | PASS（分析完成） | 生产证据离线关联分析器生成逐decision汇总；原始证据、统计、失败边界及SHA已记录。分析完成不改变V3/T6失败。 |

## 4. 强制验收映射

| ID | 生产入口与实现 | 实际命令/行为及断言 | 证据范围 | 状态 |
|---|---|---|---|---|
| T1 | `FrontierExplorerNode`在线决策完成回调及安全停止路径；Explorer生产节点测试 | Jazzy Debug下执行`ctest --test-dir .../frontier_exploration_ros2 --output-on-failure`；断言当前cleanup未确认结果停止、过期结果隔离且不会继续派发 | `compile_test_evidence/explorer_ctest.log`，8/8 | PASS |
| T2 | 同一生产节点的`NavigateToPose`派发/结果回调与dispatch审计 | 同一CTest启动真实`rclcpp_action` Fake server；断言实际Goal UUID、目标pose、成功终态、decision/dispatch/UUID一致及旧回调隔离 | 同上；专项3/3位于`test_control_service_and_idle` | PASS |
| T3 | `run_e1_online.sh`、`runtime_guards.py`、只读readiness及实际Runner | Python专项5/5、ROS Service guard 2/2；真实运行核对实际PID/可执行文件/映射库/唯一provider并确认Start。最终Stop不可发现 | `runtime_guards_final.log`、`runtime_guards_ros_final.log`及`runtime_attempt_02/*identity.json` | PARTIAL |
| T4 | 当前冻结三包Debug构建 | `colcon build`使用`Debug`、`BUILD_TESTING=ON`、compile commands；确认三包测试目标未定义`NDEBUG`。核心16/16、adapter受影响22/22、Explorer 8/8 | `compile_test_evidence/` | PASS |
| T5 | 正式Explorer→TAG_CH2→Planner→DP→Navigate生产链 | 唯一Start后的实际ROS运行；逐decision审计要求真实提交、`B3_CURRENT`、实际cost变化、最终`WORKING`矩阵、真实dispatch UUID及终态4 | 外部`runtime_attempt_02`及提交的closure summary | PASS |
| T6 | Runner有界Stop、Action/Oracle/进程/容器清理 | 7个决策均`query_cleanup_confirmed=true`；但Stop等待Service超时exit 124。随后5项身份保护进程终止和容器删除确认 | `cleanup_stop.log`、`process_cleanup_summary.txt`、`runtime_2_container_cleanup_status.txt` | FAIL |

T6包含多个强制子条件，不能因进程及容器最终消失而整体标记PASS。当前任务因此不得标记`COMPLETE_PENDING_GPT_REVIEW`。

## 5. 构建与离线回归

最终构建使用`autonomous-exploration-benchmark:jazzy-harmonic`的Jazzy Debug环境：

- `tag_ch2_path_refinement`：16/16 CTest PASS。
- `tag_ch2_ros_adapter`受影响集合：22/22 CTest PASS。
- `frontier_exploration_ros2`：8/8 CTest PASS。
- Runner Python guards：5/5 PASS；ROS Service provider guards：2/2 PASS。
- 逐decision分析器：3/3 unittest PASS（含UUID失配和无实际代价变化反例），并在本轮真实证据上实际运行。
- 三包实际compile commands未定义`NDEBUG`。

一次Explorer CTest在`ROS_DOMAIN_ID=233`下因FastDDS端口计算超域，在任何测试断言运行前失败；改用合法隔离域229后，同一当前源码二进制8/8通过。该恢复没有修改生产语义或测试断言。

完整adapter历史集合中两个C4旧fixture测试依赖不存在的历史绝对路径；按前序CLOSEOUT-1裁决，它们不是本任务受影响回归。排除这两个已知fixture后，受影响22项全部通过；本报告不把不存在的fixture写成PASS。

## 6. 真实闭环与Currency结果

提交的`TAG_CH2_E1_CONTROLLED_RUNTIME_VALIDATION_CLOSURE_SUMMARY.json`来自生产JSON和Explorer日志的同一离线分析路径。统计为：

- 正式决策7；Planner提交11；提交前Currency拒绝2。
- 可信规划成功10；有效Admission 10；实际非零代价更新8。
- 最终采用`WORKING`矩阵的决策4；导航提交4。
- 严格导航成功3；严格精化导航成功3；最长连续成功3。
- opportunity 5观察到`REDECISION_EXHAUSTED`。

决策3、4、5分别对应dispatch 2、3、4，Goal UUID与终态事件逐字一致，终态均为4。三次均有非零代价更新、最终采用revision大于0的`WORKING`矩阵并成功导航。决策4还包含Phase 2关系6→5从`0.0607873`更新为`0.124561`的实际精化。

Currency拒绝没有被改写：决策2在一次有效查询后，下一次提交前因full currency非`CURRENT`而停止；决策7在首个Planner提交前同样拒绝。决策6在初始正式冻结准备期限内未取得冻结。两个拒绝均保持`NOT_RUN`/`NO_RESULT`，没有伪造Planner提交。

### 分级结论

| Level | 结论 | 依据 |
|---|---|---|
| Level 1 | PASS | 唯一部署实例、Manifest/进程/Service身份通过，正式Start成功确认。 |
| Level 2 | PASS | dispatch 2至少一次严格decision—UUID—成功终态闭环。 |
| Level 3 | PASS | 决策3/4/5均有真实查询、`B3_CURRENT` Admission、非零代价更新、最终`WORKING` DP及成功导航。 |
| Level 4 | PASS | dispatch 2→3→4构成3次连续严格成功闭环。 |

这些等级不覆盖安全停止要求；E1整体仍为`INCOMPLETE`。

## 7. 清理结论与阻断原因

- 决策/Planner：全部7个decision JSON均记录`query_cleanup_confirmed=true`，没有遗留在途查询证据。
- NavigateToPose：4个提交均有真实终态；1个ABORTED、3个SUCCEEDED。
- Explorer Stop：`frontier_exploration_ctl stop`在有界发现窗口内找不到`control_exploration`，exit 124，结论`UNCONFIRMED_TIMEOUT_SERVICE_UNAVAILABLE`。
- 进程：Runner的身份保护清理对5个登记目标均记录`PROCESS_TERMINATED`。
- 容器：运行容器已删除，主机确认无本轮容器遗留。

直接阻断是正式Start之后的应用层Stop未确认。授权预算已经用完（2次环境、1次Start），没有自动重新Start或再次运行。后续需单独审查控制Service/runner停止时序并获得新的真实运行授权。

## 8. 证据位置与SHA-256

外部证据根：`/home/robot/TAG_CH2_E1_CONTROLLED_RUNTIME_VALIDATION_20261129`。

| 文件 | SHA-256 |
|---|---|
| `deployment_manifest_v2.json` | `ee6e6d0f6d44e0e680655e787e1b4c08662988eacac934051613dbbc204528b1` |
| `decision_navigation_closure_summary.json` | `1314538572c08d1fb844f08401f74e6717ee1a6ed4166c011b9d2889263252de` |
| `runtime_attempt_02/environment_readiness.json` | `8233555732c48ef4bf413a058db0fb0b2d6e0798f6e8516775c19615e953a15c` |
| `runtime_attempt_02/control_service_identity.json` | `c9d0d9990724e8ea1566102fd634347838df675b4fb07d9780790081beadb9f3` |
| `runtime_attempt_02/explorer_process_identity.json` | `59f279b08526a8c5e1c8cb1d16ef050741a5c04f9e69b7b4b6aba52575d5ea64` |
| `runtime_attempt_02/tag_ch2_process_identity.json` | `d063bc3e11e07a19769f5bf9422ed66b9e465ad49eb76929864ad2c43770a1e8` |
| `runtime_attempt_02/frontier_explorer.log` | `5b2d5185a3da701724e79a78ad8e0e89fbff8a73e7c9c86348466d3f0d1eefff` |
| `runtime_attempt_02/process_cleanup_summary.txt` | `5f04e6378d8a85183e95894c770efc505f7cd564d49e56bf32b04174281ffec2` |
| `runtime_attempt_02/cleanup_stop.log` | `5aed3d4d4c3d8a9120d1072f9c55e3e24bbdc8c7c64ee03e63e15dcc5723c448` |
| `runtime_2_container_cleanup_status.txt` | `3d2feb9f1d5710b578adef7290d6a48ab7ddb64e6c92f7b6862c968503bf2b62` |

大型日志、构建树和完整运行证据未纳入Git；获取路径、内容摘要及重算方法已记录。Git提交包含分析器、测试、逐decision结构化汇总、任务结果、报告和台账，正式复验不依赖未跟踪的自编写脚本。

## 9. Git完整性与遗留问题

正式运行入口及本轮新增项目自有依赖均已逐项核对`git status --short --untracked-files=all`、`git ls-files`和暂存区。生产Runner/guards/readiness/Manifest工具、Explorer测试夹具及本轮分析器均纳入相应仓库提交；仓库外仅保留真实ROS原始证据、构建产物及日志。因此`RUNTIME_DEPENDENCY_GIT_COVERAGE=PASS`。

算法仓库中两个既有未跟踪文件`TAG_CH2_E1_ONLINE_INTEGRATION_AND_RUN_REPORT.md`与`TAG_CH2_E1_ONLINE_INTEGRATION_AND_RUN_TEST_RESULT.json`不属于本任务，已保留且未暂存。Explorer仓库无额外修改。

`TAG_CH2_OPEN_ISSUES.md`中的OI-10已更新：A2/A4与Level 1—4不再是缺口；应用层Stop确认仍开放。E1在线集成状态保持`INCOMPLETE`，不自动进入后续真实运行阶段。
