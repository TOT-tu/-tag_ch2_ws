# TAG_CH2-E2-PRESTART-TOPIC-CHECK-ROOT-CAUSE-AND-RECOVERY

## Status

`COMPLETE（局部根因确认、可观测性修复和零Start确定性验证完成；未执行新的真实Ours Episode）`

本任务没有发送新的 Explorer Start，也没有启动新的真实Ours Bookstore Episode。完成的是上一轮启动前故障的证据分层、E1局部修复和拒绝语义回归。

## 身份与边界

| 项目 | 实际值 |
|---|---|
| Algorithm 当前提交（修复后） | 由本任务提交记录 |
| Algorithm 上一轮基准 | `d643b573d093465bc1d27978e32ce1f6df6e29c9` |
| Algorithm 生产C++ SHA | `ec1fdc5b560655d30dd93b86606d6e67dd9273bf` |
| Algorithm 上一轮构建二进制身份 | `b677ad670760696f9f9641e0f8d8b106b3e145fd` |
| Explorer SHA | `ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5` |
| Image digest | `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| ROS Domain | `222` |
| Actual RMW | `rmw_fastrtps_cpp` |
| Formal previous run | `TAG_CH2-E2-OURS-PREPARATION-DIAGNOSTIC-PILOT-74001` |
| New real Explorer Start | `0` |

本任务只修改 E1 预启动话题检查及其确定性测试；未修改 Currency、参数门禁字段/规则、Nav2、Explorer Start、算法C++或Benchmark源码。

## T1：上一轮原始证据

原始证据目录：

`/home/robot/TAG_CH2_E2_OURS_PREPARATION_DIAGNOSTIC_PILOT_74001_ATTEMPTS/readiness_attempt_03/`

关键证据：

- `outer_capture/runner_stderr.log` 明确包含：`Unknown topic '/explore/tag_ch2/decision_request'`。
- `outer_capture/runner_stdout.log` 最后成功事件为 `SERVICE_IDENTITY_VALID`；没有 `PRESTART_PARAMETER_GATE` 结果。
- `episode/runner_invocation_status.json` 的 E1 exit code 为 `1`，未超时。
- `episode/runner_exit_diagnostics.jsonl` 显示 Persistent Lifecycle final PASS 后进入 `ENVIRONMENT_READINESS`，随后 Cleanup。
- `episode/environment_readiness.json` 和 `environment_readiness_stable.json` 均为 PASS，且 Navigate/Planner goal submission count 为 `0`。
- `episode/explorer_process_identity.json`、`tag_ch2_process_identity.json`、`metrics/collector_ready.json` 证明节点、二进制映射和记录器均已就绪。
- `episode/prestart_parameter_readback.json`、`prestart_start_gate_audit.json`、`prestart_parameter_gate.log` 均不存在，直接证明参数门禁尚未运行。
- `episode/process_cleanup_summary.txt` 证明 Explorer、Algorithm、Metrics、Benchmark 和 Control session 均已清理。

### 两条命令的历史结果边界

| 检查 | 历史实际证据 | 结论 |
|---|---|---|
| `/explore/tag_ch2/decision_request` | E1 原始 stderr：`Unknown topic ...decision_request`；独立返回码未在旧JSON中保存，但外层 E1/E2 exit code 为1 | `FAILED; HISTORICAL_COMMAND_RESULT_NOT_CAPTURED` |
| `/explore/tag_ch2/decision_result` | 第一条失败后脚本因 `set -e` 退出，没有该命令的执行记录 | `NOT_EXECUTED` |

不能从旧日志虚构两条命令的精确历史返回码、耗时或 stderr 文件路径。

## 根因判断

### 已确认的局部根因

`ROOT_CAUSE_CONFIRMED：E1预启动话题检查的错误传播/可观测性缺陷。`

原脚本在 `set -eo pipefail` 下直接执行两条 `timeout 10 ros2 topic info ...`。第一条返回非零后，Shell直接退出；没有保存命令级返回码、超时分类、stdout/stderr路径，也没有给出结构化失败事件。这个机制与原始 stderr、E1 exit code、缺失参数门禁文件和 Cleanup 顺序完全一致。

### 未确认的更深层原因

`ROOT_CAUSE_UNDETERMINED：当时为什么 decision_request 话题不可见。`

原始证据只证明 ROS CLI 在该时刻报告 Unknown topic，不能区分端点确实不存在、DDS发现尚未完成、CLI daemon图缓存、或节点端点创建/发现异常。没有新的真实Bookstore授权，本任务不通过重新启动环境追求区分。

## 历史问题对照

| 历史问题 | 本轮是否重现 | 证据 | 判断 |
|---|---|---|---|
| ROS Domain串扰 | NO（现有证据范围） | runtime fingerprint中 Domain=222；同一容器的 Lifecycle、Readiness和节点身份一致 | 无支持证据 |
| ROS发现时序 | UNKNOWN | `Unknown topic`，但没有旧命令级图快照/发现时序记录 | 可能但未确认 |
| 参数服务异常 | NOT_REACHED | 没有参数回读、audit或gate log；失败发生在其之前 | 不是本次已执行故障 |
| Overlay环境错误 | NO（Attempt 03） | 实际 Explorer/Algorithm executable 均来自 `/deployment/install`，Manifest/进程身份通过 | Attempt 02 是独立的已修复挂载错误，不是 Attempt 03 根因 |
| E1错误处理缺陷 | YES | 源码直接命令+`set -e`；原始stderr和exit顺序；无结构化命令记录 | 已确认 |

## 最小修复

新增 `scripts/e1/prestart_topic_check.sh`，由 [run_e1_online.sh](scripts/e1/run_e1_online.sh) 在原位置调用：

- 分别检查 `decision_request` 和 `decision_result`；
- 保存每条命令的 topic、command、单调时钟起止、耗时、exit code、timeout、stdout/stderr路径和状态；
- `124` 独立分类为 `TIMEOUT`，其他非零分类为 `COMMAND_FAILED`；
- 任一失败仍返回非零并拒绝继续；不使用 `|| true` 掩盖；
- 只有两项检查都 PASS 才进入原有参数门禁；Start调用位置未改变。

## 测试与验证

实际运行：

```text
python3 -m unittest scripts/e1/test_prestart_topic_checks.py -v
python3 -m unittest scripts/e1/test_runner_prestart_gate_integration.py \
  scripts/e1/test_lifecycle_query_diagnostics.py \
  scripts/e1/test_persistent_lifecycle_probe.py -v
bash -n scripts/e1/run_e1_online.sh scripts/e1/prestart_topic_check.sh
git diff --check
```

结果：专项5/5 PASS；受影响Runner/生命周期回归9/9 PASS；Shell语法 PASS；差异检查 PASS。

专项反例覆盖：第一条失败、第二条失败、超时；每个反例都验证失败身份、返回码/超时、stderr文件、后续拒绝。通过路径验证两条检查均记录 PASS。Runner集成测试验证参数门禁失败不会发送 Start，参数门禁成功才允许唯一 Start。

这些是隔离Shell替身/确定性入口测试，不是新的真实ROS Readiness证据；本任务真实 Explorer Start 仍为 `0`。

## 交付结论

`topic_check_observability=PASS`，`prestart_gate_semantics_preserved=true`，`GATE_RECOVERY_VERIFIED` 仅表示局部检查错误可观测性与拒绝语义已验证；不表示真实ROS话题根因或真实Ours探索已验证。

上一轮原始Evidence继续保留在仓库外：

`/home/robot/TAG_CH2_E2_OURS_PREPARATION_DIAGNOSTIC_PILOT_74001_ATTEMPTS/`

本任务停止，不自动进入新的零Start Readiness或真实Ours探索。
