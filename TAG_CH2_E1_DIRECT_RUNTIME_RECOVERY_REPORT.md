# TAG_CH2-E1-DIRECT-RUNTIME-RECOVERY

## 状态

`INCOMPLETE（真实运行达到预算门禁，但未形成 3 个 TAG_CH2 成功闭环）`

## 本轮修改

修改正式入口 `scripts/e1/run_e1_online.sh`：

- 使用 `/proc/<PID>/exe` 精确识别 `frontier_explorer`，不再依赖脆弱的 `ps` 参数正则；
- 在 Bookstore 就绪后、Explorer 启动前检查节点/进程为零；
- Start 前检查 Explorer 节点、实际进程、在线节点均唯一；
- 记录 Explorer PID、PPID、exe、启动 tick、cmdline、cgroup 及项目动态库映射；
- 强制 `--source-revision` 为完整 40 位 SHA。

静态验证：`bash -n scripts/e1/run_e1_online.sh` PASS，`git diff --check` PASS。

## 构建与测试

沿用已验证 Jazzy Debug overlay（算法 `9300764...`，Explorer `f3675a7...`）：此前定向 adapter 5/5、Explorer 2/2 CTest 通过。本轮仅修改 Shell runner，未修改 C++；新增 runner 通过 Bash 语法检查。真实 ROS 运行证据另见下节。

## 真实运行

证据目录：`/home/robot/TAG_CH2_E1_DIRECT_RUNTIME_RECOVERY_R1`。

- Docker/Bookstore 启动：1 次；ROS domain：217；
- Explorer Start：1 次，`accepted=true`；
- TAG_CH2 决策请求：15 次，达到生产门禁后自动停止；
- ComputePathToPose 提交：8 次；
- NavigateToPose 日志成功：2 次，但无法将其与有效 TAG_CH2 `ONLINE_SELECTED` 结果建立完整绑定；
- 最终通过 Stop 接口安全停止并删除容器。

决策终态统计：`ACTION_FAILURE=7`、`HARD_INVALIDATION=4`、`PREPARATION_TIMEOUT=2`、`NO_QUERY_CANDIDATE=1`、`QUERY_BUDGET_EXHAUSTED=1`。

可核查的 Level 3 局部证据出现在 decision 14：

```text
query submitted=true, original_b3_status=SUCCESS,
admission_kind=B3_CURRENT, cost_before=0.0157622,
cost_after=0.0191319, matrix_revision=1
```

但该决策最终为 `ACTION_FAILURE:COMPLETED`，没有形成可证明的 TAG_CH2 目标到达；因此不能授予 Level 3 或 Level 4。decision 15 的第二次查询在 post-query currency hard invalidation 后仅为诊断结果，未接纳到工作矩阵。

## 清理证据

- Explorer 达到 15 次决策预算后日志记录停止探索；
- 额外 Stop 返回 `state=idle, accepted=true`；
- 容器已删除；
- 未确认实际 Explorer 子进程 `/proc` 运行身份映射，因此源码—安装—运行的完整身份链仍为 `NOT_VERIFIED`。

## 验收矩阵

| 项目 | 状态 | 证据 |
|---|---|---|
| 进程身份与唯一性 | PARTIAL | runner 新增 `/proc` 门禁；本轮 inventory 在启动前为空，未保留启动后 PID 映射 |
| revision 绑定 | PARTIAL | candidate batch revision 与 Explorer SHA 一致；算法编译期 revision 尚未实现 |
| 超时/取消/清理 | PARTIAL | 本轮预算停止和 Stop 有证据；40s/10s 专项测试未新增 |
| 有界重决策 | NOT_VERIFIED | 未形成第二次同一机会的生产闭环证据 |
| 预算 15/3/45/10 | PARTIAL | 15 决策门禁实际触发；本轮未达到 45/10 上限 |
| Level 1 | PASS | 唯一节点门禁、Start accepted |
| Level 2 | PARTIAL | 有 Nav2 成功日志，但未能绑定到有效 TAG_CH2 选择 |
| Level 3 | NOT_VERIFIED | 有局部 Admission/矩阵变化，但最终未派发可绑定目标 |
| Level 4 | FAIL | 未达到 3 个连续 TAG_CH2 决策—导航成功闭环 |

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式 runner 已纳入 Git；Docker、ROS、Nav2 及原始 Bookstore 日志作为外部环境/原始证据保留在仓库外并在本报告记录路径。

真实 ROS 状态：`REAL_ROS_VERIFIED`（仅限本轮启动、预算门禁及清理事实）；E1 完整闭环：`NOT_VERIFIED`。
