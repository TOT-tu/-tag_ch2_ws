# TAG_CH2-C3-2-2-A-CLOSEOUT-1 报告

状态：`COMPLETE`（`C3_2_2_A_ACTION_EVIDENCE_INTERFACE_CLOSED`）

## 1. 基准、范围与修改文件

开发基准为算法仓库 `4fbb5bf270590b44be8dcdc5d057c548913c6afc`；探索器仓库保持 `37db975e0ec26cba504a194b0d5dad2a22d6d012`，未修改。本轮修改：

- `scripts/c3/c3_controlled_request_adapter.py`
- `scripts/c3/batch_attempt_contract.py`
- `scripts/c3/tests/test_c3_controlled_request_adapter.py`
- `scripts/c3/tests/test_batch_attempt_contract.py`
- `scripts/verification/run_c3_2_2_a_checks.sh`
- `src/tag_ch2_ros_adapter/test/check_c3_action_evidence.py`
- `TAG_CH2_C3_2_ATTEMPT_SCHEMA_V1.md`
- 本报告

没有修改C++ Action生命周期、C1/C2历史证据、参考矩阵、统一代价算法或探索器。

## 2. F1：冻结请求来源验证

`adapt_controlled_request()`和`validate_c3_bound_request()`现在必须显式接收C1 problem目录和C2 Context目录，并共同调用 `verify_frozen_controlled_request()`。该入口执行：

1. `validate_batch_plan(plan, problem_dir, context_dir)`；
2. `read_c1_problem(problem_dir)`及其source fence；
3. `reference_context.validate_context(context_dir, problem_dir, controlled=True)`；
4. 从C1 relation表和已验证Context文件独立重建可信字段后逐项比较；
5. 返回前再次执行 `problem.assert_source_unchanged()`。

字段来源如下：

| 请求字段 | 可信来源 |
|---|---|
| 节点、relation identity、start/goal/yaw/frame、Planner ID/use_start、收益、启发式代价 | C1正式relation表 |
| `w_d/r_s/gamma/epsilon` | C1 `configuration.values` |
| action名称 | C1冻结Planner action加受控`/reference`命名空间 |
| baseline hash/frame/geometry | C2 `controlled_costmap_identity.json` |
| Planner配置身份 | C2 `planner_runtime_configuration.json` |
| Context ID | C2 `context_manifest.json` |

冻结浮点使用已有 `reference_data.binary64_equal()` 的IEEE-754 binary64精确比较；嵌套geometry同时严格检查JSON类型、键和值。只有历史C2 query ID允许被确定性替换为 `planned_sequence+1`。历史C2请求仍可由原C2 probe处理，但不能通过正式C3冻结验证入口而缺少可信源目录。

## 3. F2：正式attempt身份闭环

`validate_attempt_contract()`除原有batch/problem/Context/relation/query身份外，现强制要求：

```text
manifest.attempt_id = request.attempt_id = audit.attempt_id
manifest.attempt_sequence = request.attempt_sequence = audit.attempt_sequence
request.c3_attempt_binding_schema = audit.c3_attempt_binding_schema
                                  = tag_ch2_c3_attempt_binding_v1
```

`attempt_sequence`必须是非负整数且不能是boolean；`attempt_id`必须是小写SHA-256。正式C3验证器不为历史C2证据提供缺字段绕过。C3-2.1合成fixture已补齐相同正式身份字段，未改变attempt ID算法、ledger或原子发布。

## 4. F3：跨语言正式合同

`test_tag_ch2_action_evidence`仍调用生产C++序列化函数生成 `c3_action_evidence_cases.json`。`check_c3_action_evidence.py`将每个C++生成的Action对象原样放入带完整C3身份的合成audit，使用实际request/audit字节生成SHA和manifest，并实际调用 `validate_attempt_contract()`。

SUCCESS、NO_VALID_PATH、Planner TIMEOUT和客户端锁定TIMEOUT均PASS且资格保持 `NOT_GRANTED`；未观察终态/cleanup未确认被拒绝。将C++ SUCCESS错误码改为208、或修改audit attempt ID并同步更新文件SHA后仍被正式合同拒绝。

## 5. 验收矩阵

证据类型均为 `SYNTHETIC_TEST`。

| 验收项 | 结果 | 实际入口/证据 |
|---|---|---|
| F1真实C1/C2冻结合法正例 | PASS | `run_c3_2_2_a_checks.sh`；`/tmp/tag_ch2_c3_2_2_a_closeout_1/r5_c3_2_2_a_final.log` |
| F1-N1 start.x | PASS（拒绝） | 同上 |
| F1-N2 goal.yaw | PASS（拒绝） | 同上 |
| F1-N3 unified_cost.w_d | PASS（拒绝） | 同上 |
| F1-N4 Planner配置身份 | PASS（拒绝） | 同上 |
| F1-N5 baseline hash/geometry | PASS（拒绝） | 同上 |
| F2-N1 request attempt ID不同 | PASS（拒绝） | R4/R5日志 |
| F2-N2 sequence不同 | PASS（拒绝） | R4/R5日志 |
| F2-N3 request/audit同步错误ID及同步SHA | PASS（拒绝） | R4/R5日志 |
| F2-N4 audit schema缺失 | PASS（拒绝） | R4/R5日志 |
| T12四类C++生产Action进入正式Python验证器 | PASS | `/tmp/tag_ch2_c3_2_2_a_closeout_1/r6_debug_ctest.log` |
| T12未观察终态及两个篡改反例 | PASS（拒绝） | 同上 |
| C3-2.1 T1–T10、C1–C12 | PASS | `/tmp/tag_ch2_c3_2_2_a_closeout_1/r4_c3_2_1_final.log` |
| C3-2.2-A T9–T11 | PASS | R5日志 |
| Jazzy Debug构建、两项必要CTest | 2/2 PASS | R6日志 |
| `NDEBUG` | 未定义 | R6构建命令对`compile_commands.json`的检查 |

实际命令：

```bash
bash scripts/verification/run_c3_2_1_checks.sh <C1_problem_dir> <C2_context_dir>
bash scripts/verification/run_c3_2_2_a_checks.sh <C1_problem_dir> <C2_context_dir>
ctest --test-dir <jazzy_debug_build>/tag_ch2_ros_adapter \
  -R '^test_tag_ch2_action_evidence$|^test_tag_ch2_action_evidence_python$' \
  --output-on-failure
```

ROS构建环境为 `autonomous-exploration-benchmark:jazzy-harmonic`，镜像ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，只读挂载当前算法和探索器源码，使用独立 `/tmp` Debug工作区。本仓库没有本阶段对应的 `verify_stage.sh` stage配置，因此未虚构stage ID。

## 6. Git依赖覆盖与边界

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式入口为两个C3 Python合同模块、两项Python测试、C++生产序列化CTest/Python消费者以及 `run_c3_2_2_a_checks.sh`。所有本轮修改的项目自有运行依赖均纳入本提交；C1/C2真实冻结输入、Docker镜像、ROS系统依赖和 `/tmp`日志留在Git之外，路径、身份及复现方式已记录。不存在正式流程依赖但未纳入Git的本地自编写脚本。

最终提交SHA以包含本报告的Git提交及交付回复为准。

```text
REAL_ROS_VERIFIED = false
M2_BATCH_SCHEDULER = NOT_IMPLEMENTED
L3 = NOT_GRANTED
STRICT_ONLINE_MAP_COHERENCE = NOT_VERIFIED
```

C3-2.2-B只能在本提交经GPT源码审查后另行授权；本阶段不自动进入后续开发。
