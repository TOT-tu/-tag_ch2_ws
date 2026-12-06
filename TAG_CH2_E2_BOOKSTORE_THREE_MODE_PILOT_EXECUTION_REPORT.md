# TAG_CH2-E2-BOOKSTORE-THREE-MODE-PILOT-EXECUTION

状态：`PARTIAL_COMPLETE_PENDING_GPT_REVIEW`

本轮在冻结的 Jazzy Bookstore 环境中完成了三种模式各一次受控 Pilot（P01 Original、P02 Heuristic、P03 Ours）。运行采用生产 Capture→E2→E1 链，实际 Explorer Start 每个模式一次；没有自动重试模式运行。P01 另有一次启动前部署清单错误尝试（未发送 Start），该尝试单独保留为基础设施失败证据。

## 环境与身份

- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- 算法源码 HEAD/构建身份：`c55a8d5f01feedcaaf536eb55afa2e22dc12e1ab`
- Explorer 源码/运行身份：`87e32da84764c55a178aee89950564b0849d0463`
- Debug 安装：`/home/robot/TAG_CH2_E2_BOOKSTORE_THREE_MODE_PILOT_BUILD_20261206/persistent/install_final`
- 修正后的部署清单：`/home/robot/TAG_CH2_E2_BOOKSTORE_THREE_MODE_PILOT_BUILD_20261206/persistent/deployment_manifest_v2.json`（SHA-256 `08957353155a3ef6549d542a989367c586f7bab92c7e7fd41a08d9aead48be46`）
- G0 R2/R3 preflight、X11/Gazebo 前置检查及稳定 readiness 均通过；实际运行域分别为 226、227、228。

三模式预算配置已落库：Original/Heuristic/Ours 的导航提交上限为 100；在线节点决策上限为 150；Ours 查询预算为 3、Heuristic 为 0、DP 预算为 32。未修改探索器源码、Nav2/controller 配置或原始证据。

构建/回归证据来自同一 Jazzy Debug 安装：`tag_ch2_path_refinement` 16/16 CTest、ROS adapter 受影响集合 20/20、Explorer 8/8；adapter 中另外两个历史 C4 测试因仓库外固定问题文件缺失而未纳入本阶段 PASS（原始首次全集合结果为 22/24，失败原因已保留在构建日志）。构建时 `NDEBUG` 未定义，运行二进制来自上述 `install_final`，不是旧 Release 产物。

## Pilot 结果

| 模式 | 运行证据 | Start | 决策/规划查询 | 导航提交 | Frontier/返航 | 结果 |
|---|---|---:|---:|---:|---|---|
| Original MRTSP | `P01_ORIGINAL_R2` | 已确认 | 0/0 | 12 | `FRONTIER_EXHAUSTED`，`RETURN_SUCCEEDED`，返航 dispatch 12 | metric admission `PASS` |
| Heuristic DP | `P02_HEURISTIC` | 已确认 | 13/0 | 10 | 达到 1200 s 受控运行期限后安全停止；未取得 exhaustion/返航事件 | `NOT_ADMITTED`，保留为真实 bounded failure |
| Ours two-stage | `P03_OURS` | 已确认 | 11/15 | 9 | `FRONTIER_EXHAUSTED`，`RETURN_SUCCEEDED`，返航 dispatch 9 | metric admission `PASS` |

P01 的 12 次导航中，10 次终态为 4，2 次为 6；P03 的 9 次导航中，6 次终态为 4、2 次为 6，返航终态为 4。P03 观察到 14 次 trusted admission、15 次 trusted planning result、13 次工作矩阵更新和 5 次最终工作矩阵决策；同时记录了 3 次 fallback 以及 `POST_QUERY_CURRENCY_CHECK`/`DECISION_CURRENCY_CHECK` 的真实失效路径。P02 的 13 次决策均由真实在线节点产生，Bq=0 时按合同走 baseline fallback/query-budget exhausted；运行期限到达时未伪造返回成功。

仿真时钟关键证据：P01 `EXPLORATION_STARTED=32.75 s`、`FRONTIER_EXHAUSTED=270.92 s`、`RETURN_SUCCEEDED=285.25 s`；P03 `EXPLORATION_STARTED=27.07 s`、`FRONTIER_EXHAUSTED=747.27 s`、`RETURN_SUCCEEDED=772.45 s`。原始日志位于各 episode 的 `frontier_explorer.log`，结构化闭环位于 `decision_navigation_closure_summary.json`。

## 启动错误及边界

P01 首次尝试在 Explorer Start 之前被运行时身份门禁拒绝：manifest 将 Explorer 可执行文件错误写成共享库路径。该次 `start_request_state=NOT_SENT`，没有正式 episode；更正 manifest 后仅进行一次 P01 R2 运行。没有把该诊断尝试计作 Pilot 成功或自动重试。

P02 的 `metric_admission_status=NOT_ADMITTED` 原因是安全停止发生在 frontier exhausted 之前，报告中不把部分决策或导航结果扩大为完整 episode 成功。P03 的真实在线查询、Admission、`C_work`/最终 DP 证据均来自生产入口和当前 Debug 安装，不使用合成候选或伪造路径。

## 证据与清理

完整原始证据保存在仓库外：

`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/bookstore_three_mode_pilot_execution_20261206/`

每个模式目录均包含 runtime fingerprint、部署/进程身份、启动与停止响应、原始 Explorer/benchmark 日志、决策闭环摘要、metrics、observer 及 cleanup 文件。P01/P03 的 `process_cleanup_summary.txt` 全部角色为 `CONFIRMED`；P02 同样全部清理确认，未遗留 Explorer、TAG_CH2、benchmark 或 observer 进程。原始大日志和 MCAP 不提交算法仓库。

`SYNTHETIC_TEST`：G0 离线合同、Debug CTest 与部署身份检查；`REAL_ROS`：P01/P02/P03（P02 为 bounded NOT_ADMITTED）；未执行真实论文正式 episode。

## 验收结论

本轮真实链路已经证明 Original 与 Ours 可完成 frontier exhaustion 和返航，且 Ours 获得真实在线查询/Admission/工作矩阵证据；Heuristic 仅完成受控时长内的真实运行，未完成完整返航闭环。因此当前阶段不能标记 `COMPLETE`，也不自动进入后续阶段。等待 GPT 对三份原始证据和 P02 bounded failure 进行审查。
