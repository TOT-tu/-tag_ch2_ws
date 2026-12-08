# TAG_CH2-E2 THREE-MODE PRESTART GATE CORRECTION AND OURS READINESS P0

状态：`IN_PROGRESS（开发中，尚未交付）` — 代码与离线验收已完成，等待 GPT review；真实 Bookstore/Gazebo/Explorer Start/Action/正式 episode 未执行。

## 1. 范围与基线

- Algorithm repo：`main`, baseline `9b2cfc3e65400c4d06b47c556c5d7409cad45c47`。
- Explorer repo：`tag-ch2-dev`, baseline `afb52e1cac7e3374589ba6c2ae09d2201c6feade`；本任务未修改。
- 三种模式：Original MRTSP、Heuristic DP Online、Two-stage Ours Online。
- 禁止项计数：Real ROS Start 0；NavigateToPose 0；ComputePathToPose 0；正式 episode 0。

## 2. 已实现修正

1. E2 将显式 `--algorithm-id` 传入 E1；E1 对未知 ID、Algorithm ID/`--skip-tag-ch2` 不一致直接拒绝。
2. Prestart gate 按三种模式分别验证独立合同，覆盖 selection strategy、query budget、candidate/horizon、DP budget、alpha、fallback/export/legacy 及公共安全参数；不再以 YAML 自相等作为唯一依据。
3. ROS 参数响应数量必须与请求数量相等，缺项、重复项、空结果和结果集合不完整均失败。
4. Gate 读回必须同时满足 schema、run/algorithm/source identity、PASS、全部 required flags、非空完整结果和三时间戳顺序；Runner 在 START 前再次核对审计文件 SHA 与时间顺序。
5. Gate 失败或审计损坏时，生产 Runner 不发送 START，并继续执行既有清理路径。

## 3. 测试矩阵

| 验收项 | 状态 | 实际证据 |
|---|---|---|
| 三模式合同单测、错配/未知/错误 budget 拒绝 | PASS | E1 gate unit tests，9/9 |
| 参数响应不截断 | PASS | `test_incomplete_parameter_response_is_rejected` |
| 审计 SHA/身份/时间戳篡改拒绝 | PASS | `test_readback_audit_is_hash_and_timing_bound` |
| Runner PASS 仅一次 START，FAIL 零 START | PASS | production shell fragment integration，2/2 |
| E1 persistent gate/退出诊断/运行身份 | PASS | E1 selected Python suite，41/41 |
| E2 identity forwarding/preflight/readiness contracts | PASS | E2 selected Python suite，16/16 |
| Jazzy Fake ROS 三模式实际参数读回 | PASS | 3/3；Original、Heuristic、Ours |
| Explorer preemption/control | PASS | Debug CTest，11/11 |
| Path refinement / DP | PASS | Debug CTest，16/16 |
| Planner/action/admission/currency/refreeze selected adapter tests | PASS | 8/8 |
| Debug/NDEBUG | PASS | Debug build；`NDEBUG_COUNT=0` |
| ROS adapter full CTest | QUALIFIED | 24/26；2 个 C4 测试仅因缺少外部 `problem_manifest.json` fixture 失败 |
| 真实 Bookstore/正式 episode | NOT_RUN | 当前 P0 明确禁止 |

上述 `PASS` 只证明对应生产入口和离线/合成依赖行为；不等价于真实地图来源、真实 Nav2 运行或论文方法的完整有效性。

## 4. Ours 生产流审计结论

当前 Ours 与 Heuristic 共用冻结快照、planner action、currency/admission、fallback 和清理主链；差异由 `two_stage_ours` 与 `heuristic_dp` 选择策略以及 query budget 3/0 参数化。未发现 Ours 绕过身份、冻结、currency 或 admission 的独立生产分支。历史 Ours 报告只作为诊断和风险证据，不作为当前完整 Bookstore 成功证据。

风险 R6（risk/sensitivity 对候选优先级的独立端到端影响）仍为 `NOT_VERIFIED`；当前测试证明风险资格和统一代价输入，不夸大为完整方法验证。风险登记见 `TAG_CH2_E2_OURS_BOOKSTORE_PRELAUNCH_RISK_REGISTER.md`。

## 5. 就绪判定

`OURS_BOOKSTORE_OFFLINE_READINESS: READY_PENDING_GPT_REVIEW`

理由：当前离线必要门禁、三模式参数合同、Fake ROS 读回、Runner fail-closed、关键 Debug 回归均通过；不存在已确认的当前 P0 实现缺陷。由于完整 adapter CTest 有两个外部 fixture 缺口，且风险优先级影响尚未独立证明，不能标记无条件 READY，也不能授权真实运行。

## 6. Git 交付状态

当前检查点已提交，待推送；最终 SHA 以交付命令核对结果为准。用户原有未跟踪文件已保留，未纳入本次提交。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本任务正式入口及测试依赖均为仓库内已跟踪的 E1/E2 Python/Shell 文件和已跟踪配置；本轮新增报告/CSV/JSON 与修改后的脚本将显式纳入提交。ROS Jazzy、Docker 镜像、Explorer 仓库和外部 C4 fixture 属外部依赖，身份与缺口已在本报告记录；未依赖仓库外自编写运行脚本。

`ACCEPTANCE_EVIDENCE_INTEGRITY: INCOMPLETE`：本任务的离线 gate 修正、生产入口接线和必要回归已由实际断言支持；但真实 Bookstore 未获授权且未运行，风险优先级影响仍 `NOT_VERIFIED`，完整 adapter CTest 为 `QUALIFIED 24/26`，因此不能宣称 `COMPLETE`。
