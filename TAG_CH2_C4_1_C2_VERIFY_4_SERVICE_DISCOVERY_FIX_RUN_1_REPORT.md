# TAG_CH2-C4-1-C2-VERIFY-4-SERVICE-DISCOVERY-FIX-RUN-1

## 状态

`COMPLETE（正式运行与证据交付完成，等待 GPT 审查）`。最终分类为 `C4_REFERENCE_COMPLETE_NOT_GRANTED`：完整 Batch 已执行，但 0→1 的可信终态为 `NO_VALID_PATH`，因此不满足全部有限参考代价资格；未生成或发布正式参考矩阵，不授予 L3。

## 1. 身份与部署

- 算法源码冻结/运行 SHA：`22c1bbaf6ba85e85063ae76729a0c84cf8ce6baa`，`origin/main` 同 SHA。
- 探索器 SHA：`37db975e0ec26cba504a194b0d5dad2a22d6d012`，本轮未修改。
- Docker：`autonomous-exploration-benchmark:jazzy-harmonic`，`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- 本轮正式 probe：Controlled `34d364c2780ced2896f4f7574fa5ae2d6e240cc3a1daaed78a9ab6ecfd7ac2db`；Passive `26314abcd6ef63807a7c0f13aa6d7ef1e048c6435d57f1107c9f6ed3e2424e8b`。
- 部署预检：PASS；`ROS_DISTRO=jazzy`、镜像身份、两个 Git safe.directory、C1 问题文件、probe 可执行性及 `rclpy/yaml` 均检查通过。正式容器退出码为 0，网络模式为 `none`，ROS domain 为 198。
- 上一轮缺少 `TAG_CH2_IMAGE_ID` 的失败运行被保留为 `prior_failed_deployment_*` 证据；本次仅进行一次经授权的部署修复重启。

## 2. 运行结果

正式命令为：

```bash
scripts/c3/run_c4_1_c2_verify_4_service_discovery_fix_run_1.sh \
  --problem <fixed-C1-problem>/problem_5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126 \
  --deployment-root /home/robot/TAG_CH2_C4_1_C2_VERIFY_4_SERVICE_DISCOVERY_FIX_RUN1_DEPLOY_20261124_R1 \
  --output /home/robot/TAG_CH2_C4_1_C2_VERIFY_4_SERVICE_DISCOVERY_FIX_RUN1_REAL_20261124 \
  --algorithm-sha 22c1bbaf6ba85e85063ae76729a0c84cf8ce6baa \
  --controlled-probe-sha 34d364c2780ced2896f4f7574fa5ae2d6e240cc3a1daaed78a9ab6ecfd7ac2db \
  --passive-probe-sha 26314abcd6ef63807a7c0f13aa6d7ef1e048c6435d57f1107c9f6ed3e2424e8b
```

结果：`batch_id=897e08b0-f2a5-44cf-831f-1714da323e9f`，`reference_context_id=5b353533b2a28bd2a4bb8bc0663a2dd48129046f55cd5d4553d711544ce075f0`，9/9 relations committed，9/9 Action 终态确认，0/9 retries，`NavigateToPose` 提交数为 0。

| relation | result | L2/query validity | cost |
|---|---|---|---:|
| 0→1 | `NO_VALID_PATH` | `L2_BASELINE_VERIFIED` | null |
| 0→2, 0→3, 1→2, 1→3, 2→1, 2→3, 3→1, 3→2 | `SUCCESS` | `L2_QUERY_VALID` | 8 finite values |

全部 9 条关系的 H0 恢复为 `PASS`，`recovery_required=false`，清理状态为 `PASS`。0→1 的 `NO_VALID_PATH` 是可信失败，不被解释为不可达证明，也不以启发式代价补全。

## 3. Graph 与进程证据

生产 `zero_action_graph_result.json` 的 Graph 确认版本为 `SERVICE_DISCOVERY_V2`，37 次观察、1819 ms，最终 `GRAPH_VALID`。派生统计为：publisher 数量 0/1 分布为 28/9；状态计数 `GRAPH_NOT_YET_DISCOVERED=28`、`GRAPH_SOURCE_METADATA_PENDING=2`、`GRAPH_SERVICE_NOT_YET_DISCOVERED=4`、`GRAPH_VALID=3`；完整 publisher 曾出现，Publisher GID 唯一且未变化；服务计数从 `(0,0,0)` 变为 `(1,1,1)`，服务身份随后确认。统计来源和原始文件均见 `TAG_CH2_C4_1_C2_VERIFY_4_SERVICE_DISCOVERY_FIX_RUN1_ARTIFACTS/`。

每条 Attempt 的 before/after liveness 记录 `fixed_map_source` 与 `planner_server` 存活；清理审计显示两者收到 SIGTERM 后无残留进程，不能据此推断外部系统状态。

## 4. 独立资格与边界

`c3_formal_batch_cost.verify_formal_batch` 对 C1 relation identity、Context、Batch ledger、Attempt/Action/Execution Proof、镜像与 probe 身份、H0 恢复及独立路径代价复算均返回 PASS。8 条 SUCCESS 的 path/polyline/unified/reference cost 均为有限并通过独立复算；失败关系保留 null cost。因存在 `NO_VALID_PATH`，`relation_accounting_complete` 可成立，但 `all_reference_costs_valid=false`，不生成 `reference_matrix.csv`，不授予 L3。

严格同源地图等价仍为 `NOT_VERIFIED`；本次仅证明指定 Controlled Context 下的真实 ROS 查询证据。没有启动 Explorer，没有提交 `NavigateToPose`，没有执行 C4-3-C。

## 5. 测试矩阵

| 项目 | 结果 | 证据 |
|---|---|---|
| SF-T1—SF-T6 离线回放 | PASS | `TAG_CH2_C4_1_C2_VERIFY_4_SERVICE_DISCOVERY_FIX_OFFLINE_TEST_EVIDENCE.json` |
| Jazzy Debug 构建 | PASS | `...RUN1_BUILD_20261124_R1`，`NDEBUG_NOT_FOUND` |
| 必要 ROS adapter CTest 5/5 | PASS | `test_tag_ch2_planner_query_contract`, `test_tag_ch2_planner_action_executor`, `test_tag_ch2_graph_confirmation`, `test_tag_ch2_c4_1_c2_fix_1`, `test_tag_ch2_c4_1_c2_fix_1_patch_1` |
| 部署预检 | PASS | `deployment_preflight.json` |
| Passive Graph | PASS | `zero_action_graph_result.json`, `graph_independent_check.json` |
| 完整 M=3 Batch | PASS | `run_result.json`, `c3_full_m2_query_diagnostic.json` |
| 正式来源/独立代价复核 | PASS | `formal_batch_cost_verification.json` |
| 完整参考矩阵/L3 | NOT_ELIGIBLE | 0→1 `NO_VALID_PATH` |

## 6. 证据与 Git 覆盖

原始大型运行目录保留在仓库外：`/home/robot/TAG_CH2_C4_1_C2_VERIFY_4_SERVICE_DISCOVERY_FIX_RUN1_REAL_20261124`。仓库只提交报告、机器结果、关系摘要和必要的小型结构化证据；`TAG_CH2_C4_1_C2_VERIFY_4_SERVICE_DISCOVERY_FIX_RUN1_ARTIFACTS/artifact_sha256_inventory.json` 记录其 SHA-256。`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式 runner、验证逻辑、测试和本报告均已纳入算法仓库；Docker、ROS 系统库、固定 C1 问题输入和原始运行目录作为外部依赖记录身份与路径。

## 7. 结论

本轮已完成经授权的一次部署修复后真实运行，达到真实 ROS L1 及 9 条关系的 Action/清理证据闭环，并对 8 条成功路径完成独立代价复核。由于 0→1 为可信 `NO_VALID_PATH`，不能声明完整参考数据或 L3。任务停止于此，等待 GPT 审查；不自动进入 C4-3-C。
