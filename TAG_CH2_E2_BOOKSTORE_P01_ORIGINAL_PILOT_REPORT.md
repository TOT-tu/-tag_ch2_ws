# TAG_CH2-E2-BOOKSTORE-P01-ORIGINAL-PILOT-RUN

## 状态

`P01_ORIGINAL_PILOT_INCOMPLETE_WITH_EVIDENCE`（单次正式运行已结束；不具备继续重试授权）

本报告只记录一次经授权的 Bookstore 原始 MRTSP pilot。运行未达到自然探索完成和返航成功条件，且 Oracle 清理状态未确认；因此不授予正式数据资格，不建议自动进入 P02/P03。

## 运行身份与边界

- 算法源码：`fc51fd52718491e12b1fa45e21930020af087b25`
- Explorer 源码：`87e32da84764c55a178aee89950564b0849d0463`
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- ROS：Jazzy；实际 RMW：`rmw_fastrtps_cpp`；ROS_DOMAIN_ID：`221`
- 部署配置：Debug；部署清单：`bookstore_p01_original_pilot_20261205/deployment_manifest.json`
- 运行算法：`ORIGINAL_MRTSP`；场景：`bookstore`；episode：`E2-PILOT-P01-ORIGINAL`
- 证据根目录：`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/bookstore_p01_original_pilot_20261205`

部署清单在运行容器内通过 `runtime_guards.py` 验证为 `MANIFEST_VALID`。运行期间未修改生产源码，未启动 TAG_CH2 在线决策节点，因此没有 `ComputePathToPose` 提交。

## G0—G8 门禁

| 门禁 | 结果 | 证据 |
|---|---|---|
| G0 运行身份/唯一性 | PASS | `runtime_environment_comparison.json`, `deployment_source_identity.json` |
| G1 图形与容器预检 | PASS | `xdpyinfo_runtime.txt`, runtime fingerprint；容器内 `glxinfo -B` 为 Mesa llvmpipe（无硬件加速声明） |
| G2 部署身份 | PASS | `deployment_manifest.json`、manifest validation=`MANIFEST_VALID` |
| G3 基础设施启动 | PASS | `capture/episode/environment_readiness.json` |
| G4 稳定 readiness | PASS | `capture/episode/environment_readiness_stable.json` |
| G5 Explorer 唯一实例/控制服务 | PASS | `control_service_identity.json`、`explorer_process_identity.json` |
| G6 Start 送达与确认 | PASS | `runtime_stop_timeline.json` 的 `START_RESPONSE.accepted=true` |
| G7 自然完成/返航 | INCOMPLETE | `runtime_stop_trigger.json`: `TIME_LIMIT_REACHED`; `episode_complete=false` |
| G8 有界清理 | PARTIAL/FAIL | 命名进程均确认终止，但 `oracle_cleanup=UNCONFIRMED` |

## 实际执行计数

- Benchmark 启动：1
- Explorer 启动请求：1；确认：1
- 正式 episode：1
- 自动重试：0
- `NavigateToPose` 提交：8（dispatch 1—8）
- 终态：dispatch 1—5 为 status 4；dispatch 6、7 为 status 6/error_code 105；dispatch 8 在 Stop 时为 status 5
- TAG_CH2 `ComputePathToPose`：0（Original 模式按合同跳过）
- Planner/决策提交：0

## 运行结果

Explorer 在 `EXPLORATION_STARTED` 后完成前五个目标；第六、七个目标以取消/错误状态结束；第八个目标在时间上限触发 Stop 时仍在途，随后以 status 5 结束。`runtime_stop_trigger.json` 明确为 `TIME_LIMIT_REACHED`，并记录 `validation_target_met=false`、`exploration_phase_complete=false`、`termination_confidence=NOT_CONFIRMED`。

`decision_navigation_closure_summary.json`：

- `episode_complete=false`
- `return_success=false`
- `termination_reason=NOT_CONFIRMED`
- `navigate_submission_count=8`
- `planner_submission_count=0`

`metrics/episode_metric_admission.json`：

- `metric_admission_status=NOT_ADMITTED`
- `episode_final_admission=NOT_GRANTED`
- `raw_time_measurement_status=NOT_MEASURED`
- `raw_distance_measurement_status=NOT_MEASURED`
- 原始边界事件只有 `EXPLORATION_STARTED` 一条；返航 dispatch/UUID/终态均为空
- 拒绝原因包含 `CLEANUP_NOT_CONFIRMED`、`RAW_BOUNDARY_EVENTS_INCOMPLETE`、`RETURN_IDENTITY_MISMATCH`

因此本次没有可用于论文正式统计的有效 episode 时间、距离、覆盖率或返航指标。

## 清理

`process_cleanup_summary.txt` 显示 Benchmark、Explorer 进程/launch、metrics collector、control session 均为 `CONFIRMED`，Explorer Stop 返回码为 0；但 `oracle_cleanup=UNCONFIRMED`。该不确定性被保留为失败证据，未通过重跑或手工改写修复。

## 证据与复现

原始证据和机器可读摘要均保存在证据仓库目录；关键文件 SHA-256 见同目录 `P01_RUN_SUMMARY.json`。原始日志类型为 `ORIGINAL_LOG`，汇总 JSON 为 `STRUCTURED_TEST_RESULT`，本报告为 `REPORT_SUMMARY`。未提交 Docker 镜像、构建产物、认证凭据或大型外部日志。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式入口 `capture_e2_runner.py`、`run_e2_experiment.sh`、`run_e1_online.sh`、配置及部署身份工具均来自算法仓库 Git；Bookstore/ROS/Nav2/Docker 为外部依赖，身份和复现条件已记录。证据原件留在独立证据仓库，不是算法运行依赖。

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`：真实运行确已触及正式入口并产生可追溯证据，但自然完成、返航成功、完整指标和 Oracle 清理等强制条件未满足，不能标记 COMPLETE。

## 结论

本轮是一次真实、单次、无重试的失败/不完整样本，保留用于 GPT 审查和后续诊断。不得将其描述为成功 pilot、有效数据集或论文统计结果；不得自动启动 P02/P03。
