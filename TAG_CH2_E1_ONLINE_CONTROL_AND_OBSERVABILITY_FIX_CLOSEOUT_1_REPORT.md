# TAG_CH2-E1-ONLINE-CONTROL-AND-OBSERVABILITY-FIX-CLOSEOUT-1

## 状态

`IN_PROGRESS（开发中，尚未交付）`

本轮完成了 R1–R4 的源码修补，并完成当前三包 Debug 联合构建及受影响离线测试；完整 adapter CTest 中有两个依赖仓库外历史证据目录的测试失败，不能标记 COMPLETE。

## R1–R4 修改摘要

- R1：TAG_CH2 结果在 `query_cleanup_confirmed=false` 时统一进入安全阻断；导航机会只在可信终态回调后关闭，取消/发送不再提前清零机会计数。
- R2：最终 DP 记录实际尝试的矩阵类型、revision、digest、候选映射 digest、执行状态及缓存复用状态；基线回退记录 `BASELINE` 与 `C_lower` 身份。
- R3：Explorer dispatch request 携带不可变 session/batch/decision/opportunity/attempt/selection 上下文；节点记录 decision-to-dispatch 关联。
- R4：在线脚本要求源码 checkout 身份、拒绝受管生产文件未提交修改，记录 deployment manifest，检查唯一控制服务，并采用有界清理而非无限等待。

## 实际验证

构建镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，镜像 ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。

前序已启动三次独立容器；本次追加启动一个持续运行容器（未启动 bookstore、Gazebo、SLAM、Explorer Start、Nav2 Action）：

1. 第一次：Explorer 编译暴露 Jazzy `GoalUUID` 数组接口差异，未进入测试。
2. 第二次：adapter 编译暴露 `record_currency_locked` lambda `const` 限定错误，未进入测试。
3. 第三次：三包 Debug 编译成功；核心 CTest 因测试中对缓存复用结果的过严断言停止。该断言随后已修正。
4. 追加容器：三包 Debug 编译成功，核心 16/16、Explorer 8/8 通过；adapter 24 项中 22 项通过，2 项因缺少历史外部证据目录失败。

当前源码的核心宿主 Debug 回归：

```text
colcon --log-base /tmp/tag_ch2_e1_closeout_log_1128b \
  build --build-base /tmp/tag_ch2_e1_closeout_build_1128b \
  --install-base /tmp/tag_ch2_e1_closeout_install_1128b \
  --packages-select tag_ch2_path_refinement \
  --cmake-args -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
ctest --test-dir /tmp/tag_ch2_e1_closeout_build_1128b/tag_ch2_path_refinement \
  --output-on-failure
```

结果：`16/16 PASS`。`bash -n scripts/e1/run_e1_online.sh` 与 `git diff --check` 通过。

受影响 adapter 子集 13/13 通过，包括 planner contract、action executor、oracle、refreeze、currency JSON、probe support 及 trace 测试。Explorer 8/8 通过。

完整 adapter CTest 的两个失败项为 `test_tag_ch2_c4_3_c2_a_first_slot_gate_patch` 与 `_patch_1`，日志显示容器内不存在 `/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/.../problem_manifest.json`；这是仓库外历史证据缺失，不是本轮源码失败，未修改测试或伪造证据。

未执行真实 ROS 运行；Action、NavigateToPose、bookstore 计数均为 0。

## 剩余强制验收项

- 补齐两个依赖外部历史证据的 adapter 测试输入，或由上层审查决定将其作为外部证据缺失阻断处理。
- 完成 R1.2 真实节点安全阻断的专项行为证据；当前已有核心机会生命周期、R2 DP 身份和 R3 dispatch 上下文回归通过。
- 重新核对报告、开放问题和 Git 依赖覆盖后，才可授权提交推送。

## 边界

本轮未修改算法数学定义、风险公式、预算、查询策略或真实运行协议；未修改 Explorer 仓库以外的任何仓库。两个历史未跟踪报告保持原样。

## Git 检查点

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮正式脚本、生产源码、测试修改、报告和结构化结果均已纳入对应仓库；Docker/ROS 系统库及仓库外历史证据目录按外部依赖记录，后者正是两个完整 adapter 测试的阻断原因。

- 算法仓库提交：`931d6d7`，远端 `origin/main` 已同步。
- Explorer 仓库提交：`1aef0ed`，远端 `origin/tag-ch2-dev` 已同步。
- 本检查点状态：`INCOMPLETE`，不代表 GPT 阶段验收通过；真实 E1 仍保持 `INCOMPLETE`。

## AMENDMENT-2 收尾结果

### A1 历史 C4 测试范围

GPT 已裁决两个依赖 `/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/` 的测试为 `HISTORICAL_FIXTURE_DEPENDENCY_FAILURE`，不阻塞本 E1 收尾；本轮未重跑、未修改测试，也未将 adapter 宣称为 24/24。

### A2 节点安全与 Action 状态

`SUBMISSION_UNCERTAIN:` 现在由真实 `FrontierExplorerCore::goal_response_callback()` 识别并调用安全停止；明确拒绝仍走原有拒绝路径。`test_control_service_and_idle` 的 `TagCh2UncertainActionSubmissionStopsWithoutNewDecision` 实际通过，验证不产生新决策请求。完整 ROS 节点结果订阅注入（ONLINE_SELECTED/NO_VALID_DECISION/迟到结果）尚未形成独立专项夹具，状态 `PARTIAL`。

### A3 DP 身份

`FrozenDecisionContext` 保存冻结候选池的有序身份摘要；最终采用结果继续区分实际 DP 来源与精化资格。`test_tag_ch2_decision_cycle` 新增并通过：工作矩阵有效回退到 `baseline_result()`、`C_work != C_lower`、`DEADLINE_EXPIRED`、`BASELINE_DP_RESULT`/`C_lower` 身份，以及相同规模不同候选身份产生不同 mapping digest。

### A4 决策—派发—UUID

decision→dispatch 上下文、Goal response/terminal stale dispatch 隔离及 Explorer 控制回归通过；当前已有 dispatch identity 测试，但尚未完成 Fake NavigateToPose server 提供真实 goal UUID 的完整链测试，状态 `PARTIAL`。

### A5 Runner

新增 `scripts/e1/runtime_guards.py`、manifest 生成器及 runner 授权/预检门禁。实际通过：manifest 产物摘要篡改拒绝、临时 `sleep` PID 身份和有界终止、无 `--real-execution-authorized` 拒绝、有效 manifest preflight。最终冻结源码构建使用 algorithm `9ba5e8e8d95ec229f0954ffe0a703fea951442d1`、Explorer `c36e88f7ac40d0bf9679543f40387d915d54a39d`；二进制嵌入 revision 与之匹配，三套 compile database 均无 `NDEBUG`。

### A6 测试与状态

最终 Jazzy Debug 联合构建通过；核心专项 5/5、Explorer 2/2、adapter 受影响 9/9、runtime guard Python 2/2 通过。前序 adapter 完整 22/24 的两个历史 fixture 失败保持原样并按 A1 记录。由于 A2-NODE 和 A4-LINK 仍为 `PARTIAL`，本阶段状态保持 `INCOMPLETE`，不能标记 `COMPLETE_PENDING_GPT_REVIEW`。
