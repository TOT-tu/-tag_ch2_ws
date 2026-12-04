# TAG_CH2-E2-NAV2-LIFECYCLE-SERVICE-RELIABILITY-DIAGNOSTIC

状态：`DIAGNOSTIC_COMPLETE_MECHANISM_CONFIRMED`（服务生命周期机制已复现；更底层DDS/资源根因仍开放）

## 范围与身份

- 算法源码：`1d00ea1b10059c37b6542cc7842cbfedc7314d0d`
- Explorer源码：`7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1`
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- RMW（持久探针实际报告）：`rmw_fastrtps_cpp`
- 本轮有效运行：一次 readiness-only；Explorer Start=0，Navigate/ComputePath Action=0。

## A-D 离线验证

新增持久只读探针 `scripts/e1/persistent_lifecycle_probe.py` 使用三个长期节点和 `lifecycle_msgs/srv/GetState`，每节点至多一个在途请求；不调用 `ChangeState`。离线矩阵覆盖 service available/unavailable、active/inactive、timeout/late/exception/shutdown。

已实际通过：

```text
test_persistent_lifecycle_probe.py       3/3
test_runner_exit_diagnostics.py          7/7
test_lifecycle_query_diagnostics.py      4/4
test_capture_e2_runner.py                3/3
bash -n run_e1_online.sh run_e2_experiment.sh
Jazzy Debug CTest (oracle, probe_support) 2/2
```

测试为合成/离线证据，不能替代真实导航验证。

## 历史分析

`TAG_CH2_E2_LIFECYCLE_HISTORICAL_TIMELINE.json` 汇总了 R01B/R02/R03。R01B 首次全 Active 为 194.951 s；R02 首次全 Active 为 21.965 s 后最终确认失败；R03 未达到全 Active。R02 只证明 `Node not found`、超时、后续 Active 等查询序列，未证明 Active→Inactive。R03 记录了 `change_state` response timeout 及随后 inactive/unconfigured，故可确认一次生命周期转换未完成，但不能仅据此归因于 DDS 或图形资源。

## 本轮真实 readiness-only

证据目录：`/home/robot/TAG_CH2_E2_LIFECYCLE_SERVICE_R01_VALID_PARENT_20261204/TAG_CH2-E2-LIFECYCLE-SERVICE-R01`；可提交小型归档：
`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/lifecycle_service_diagnostic_20261204/`。

关键结果：

- `environment_readiness_stable.json`: `PASS`；clock advancing、三 Nav2 lifecycle、TF、planner service 均通过。
- `readiness_only_result.json`: `READY_NO_START`，`explorer_start_sent=false`，`action_submission_count=0`。
- CLI 生命周期查询：78 条，`ACTIVE_CONFIRMED=17`、`QUERY_TIMEOUT=54`、`QUERY_NONZERO_EXIT=7`。
- 持久探针：216 条（每服务72），204 次响应、12 次 `SERVICE_NOT_AVAILABLE`；状态 `active=201`、`inactive=3`；timeout=0、late response=0；实际 RMW 为 `rmw_fastrtps_cpp`。
- 首次全 Active：benchmark 启动后约 188.857 s（`nav2_lifecycle_summary.json`）。
- 清理：`process_cleanup_summary.txt` 为 `PROCESS_TERMINATED`，Explorer stop 未发送；探针状态文件在进程组终止前仍为 `RUNNING`，因此不把它误报为优雅 STOPPED。

首次预检尝试因部署清单缺少标准身份字段在运行时门禁被阻断，Benchmark 未启动；该原始小证据保存在归档 `preflight_manifest_block/`，不计入有效 ROS 运行结果。随后使用标准 `create_deployment_manifest.py` 生成清单并完成上述唯一有效 readiness-only 运行。

## 结论与开放问题

持久客户端在同一 ROS 节点内获得了稳定的 204/216 服务响应，而短生命周期 CLI 仍产生大量超时/非零退出；这确认“CLI 进程发现/请求生命周期不稳定”是可复现机制。R03 的转换响应超时及非 Active 状态确认了更高层 lifecycle transition incomplete 机制。现有证据尚不足以区分 DDS 服务发现、服务端线程/资源调度或启动时序的单一根因，故根因保持 OPEN。未修改 Readiness 标准、Nav2/SLAM/Gazebo 配置或算法。

完整文件及 SHA-256 见私有证据仓库的 `evidence_manifest.json`。大型日志未复制进算法仓库。
