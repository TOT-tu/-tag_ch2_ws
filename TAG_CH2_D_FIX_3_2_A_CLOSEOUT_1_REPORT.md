# TAG_CH2 D-Fix-3.2-A CLOSEOUT-1 报告

## 范围与环境

- 算法仓库基准：`0e07960d2a8cfc55f0778761f4272f95c3951362`。
- 探索器源码仅以只读方式参与构建，保持
  `43c2d60b926190d615670d38f7d765124f42b037`，未修改。
- 验证环境：`autonomous-exploration-benchmark:jazzy-harmonic`，镜像 ID
  `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，
  `ROS_DISTRO=jazzy`。在容器 `/tmp` 的独立 Debug 工作区构建三个包，未写入
  benchmark 工作区或探索器仓库。

## 修复 1：总期限后的 B3 Action 清理

根因是 `tag_ch2_single_edge_query.cpp` 的总期限分支只反复调用
`request_stop()` 并返回；查询已进入 `CLEANUP` 后没有后续
`PlannerActionExecutor::tick()` 来推动 cleanup deadline。

新增 B3 专用的薄调度函数 `drive_b3_total_deadline_cleanup()`，且 B3 的实际
总期限分支调用它。每次定时器触发时，该函数先以幂等方式请求停止，再驱动
执行器 tick；只有执行器报告无活动查询后才结束批次。因而：

```text
total deadline -> request_stop -> CLEANUP -> later timer tick
               -> confirmed terminal / UNCONFIRMED -> bounded batch finish
```

查询从清理期限到达而未确认时，B3 将停止原因记录为
`UNCONFIRMED_ACTION_CLEANUP`，并保持执行器门禁；没有通过清空活动查询跳过
确认。

## 修复 2：真实 ROS Transport 回调生命周期

`RclcppPlannerActionTransport` 不再让 Goal/Result 回调捕获原始 `this`。
Transport 使用受互斥保护的共享状态保存 `alive` 标记和 query-ID 到 Goal handle
的映射；回调只捕获该状态的 `weak_ptr`。析构时状态关闭并清理 handle，迟到
回调检测到失效状态后直接返回，不访问已释放的 Transport 成员。

Goal handle 的登记、取消查询、结果释放均在同一互斥锁保护下进行；还处理
result 先于 goal-response 的极端顺序，避免迟到 handle 被重新登记。没有增加
第二个 Nav2 客户端，也没有保留 Transport 来掩盖生命周期问题。

## 修复 3：发送异常

删除了错误的 `if (!error.what())` 分支。`send_goal()` 抛出异常时，执行器一律
视为无法证明未发送：完成状态标记 `SUBMISSION_UNCERTAIN`，此前已发出的唯一
提交事件保持有效，单在途门禁继续生效，并进入有界清理。若清理期限内无终态，
结果为 `CLEANUP_UNCONFIRMED`，不能启动下一条查询。当前 Transport 接口未提供
“确定未发送”的证明，因此没有把异常降级为 `NOT_SUBMITTED`。

## 验证结果

证据类型：`SYNTHETIC_TEST`（Fake Transport 生命周期/时序测试）和
`STATIC_REVIEW`（真实 ROS Transport 的共享状态与锁保护）。真实 Nav2 Action
烟测未执行：`NOT_VERIFIED`。

容器内 Debug 构建命令：

```bash
colcon build --packages-select frontier_exploration_ros2 \
  tag_ch2_path_refinement tag_ch2_ros_adapter \
  --cmake-args -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
```

结果：

- `test_tag_ch2_planner_action_executor`：11/11 PASS。
  - T9 覆盖 B3 外层总期限调度：停止、进入 cleanup、后续 timer tick、
    `UNCONFIRMED` 和有界结束；
  - T10 覆盖 `SUBMISSION_UNCERTAIN`：单次提交事件、预算事实保持和门禁；
  - T11 覆盖执行器销毁后的 Transport 模拟迟到回调：无完成事件、无已释放访问。
- ROS adapter CTest：7/7 PASS，包含
  `test_tag_ch2_planner_query_contract`、`test_tag_ch2_online_admission`、
  `test_tag_ch2_decision_ros_bridge`。
- D-Fix-2 关键决策循环回归：4/4 PASS：`competition`、`online_decision`、
  `query_selection`、`decision_cycle`。

构建期间仅出现既有测试代码的编译警告（候选契约的临时引用提示及
`split_csv` 未使用）；本任务修改未产生编译或测试失败。

## 对 D-Fix-3.2-B 的影响

本次三项源码问题已消除，没有新增阻断性源码问题。真实 Nav2/bookstore 的
Transport 通信仍为 `NOT_VERIFIED`，不能由合成测试替代。D-Fix-3.2-B 仍须自行
处理既有前置约束：完整 currency 准入、冻结 planner 配置身份与实际请求一致、
以及同一逻辑决策内的 `DecisionContext` 与预算累计；本次没有实现或关闭这些工作。
