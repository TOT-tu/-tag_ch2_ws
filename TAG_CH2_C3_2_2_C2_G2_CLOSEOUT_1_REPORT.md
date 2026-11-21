# TAG_CH2-C3-2-2-C2-G2-CLOSEOUT-1

## 状态

`COMPLETE（正式交付，等待 GPT 源码审查）`

本轮只修复 G2 离线验收机制；未修改 G2 受控 ROS 入口、Planner、Context、原始证据或探索器。

## A. 审查问题与修复

原验证器存在五类缺口：T4 仅检查 64 字符长度；T5 接受调用方退出码且缺少编译数据库时可能误判；T12 只检查摘要非空；负例未调用正式验证逻辑；运行目录硬编码为 `preflight6`。

本轮修改 `scripts/verification/check_c3_2_2_c2_g2.py`：

- T4 复用 `reference_context.validate_context()` 与 `reference_context.identity()`，严格验证 C1/C2 绑定、Context manifest、implementation 内容身份、Planner 配置身份、镜像身份及正式 `tag_ch2_controlled_query_probe` SHA。
- T5 实际解析 CTest 日志，要求核心包 15/15、ROS adapter 18/18；检查两个包的 CMakeCache 为 Debug、compile database 存在且编译命令不含 `-DNDEBUG`。
- T12 交叉核对 Context manifest、Costmap、probe、Docker inspect、deployment identity、G2 源码 SHA 和 Context ID。
- 增加显式 `--run-directory`，拒绝目录逃逸和不安全符号链接。
- N1–N7 在隔离副本调用同一正式验证函数；N2 另外直接调用同一 implementation identity predicate，确认错误身份被拒绝。

## B. 实际验证

```bash
python3 scripts/verification/check_c3_2_2_c2_g2.py \
  --evidence /home/robot/TAG_CH2_C3_2_2_C2_G2_VERIFY_20261121 \
  --run-directory preflight6 \
  --problem /home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02/problem_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478 \
  --algorithm-sha e9364aa61663fdf27c3d31c8ae003c07daaae05c \
  --frontier-sha 37db975e0ec26cba504a194b0d5dad2a22d6d012 \
  --ctest-log /home/robot/TAG_CH2_C3_2_2_C2_G2_VERIFY_20261121/ctest_closeout.log
```

退出码：`0`。本轮重新执行了对应 CTest（固定 Jazzy 镜像、未重建工作区、未启动 Planner）：核心 15/15、adapter 18/18，容器退出码 0；64 条相关编译命令可解析且没有 `-DNDEBUG`。

## C. 专项结果

- T4：`PASS`。严格 Context 验证通过，`identity(runtime.implementation)` 等于记录身份，probe SHA 为 `b18d5f54275b32b258b2fe7bbad9c5f1f24bbb4ecf1d3f2dfe7688ec54df2700`。
- T5：`PASS`。真实 CTest 日志、Debug CMakeCache、compile database 与退出状态均有证据。
- T12：`PASS`。Context manifest SHA 为 `bac3fd6b1c533e6a019104cfd04001538285cb82c469e5a07b704366d99d9c2c`，Costmap SHA 为 `3d890a225af79a9725679056f1c6e43e5578d910154b848bdb35238d5196b069`，并与部署和 Context 身份一致。

T1–T12：全部 `PASS`。

N1–N7：全部 `PASS`，且均由正式验证器拒绝；N2 还满足 `direct_identity_rejected=true`：

| 负例 | 篡改 | 结果 |
|---|---|---|
| N1 | Docker image ID | 正式验证拒绝 |
| N2 | Planner implementation identity | 正式验证及直接 identity predicate 均拒绝 |
| N3 | H0 Costmap 内容 | 正式验证拒绝 |
| N4 | cleanup 状态 | 正式验证拒绝 |
| N5 | CTest 日志缺失 | T5 正式验证拒绝 |
| N6 | compile_commands 缺失 | T5 正式验证拒绝 |
| N7 | Context manifest SHA | T12 正式验证拒绝 |

机器可读证据：[TAG_CH2_C3_2_2_C2_G2_CLOSEOUT_1_TEST_RESULT.json](TAG_CH2_C3_2_2_C2_G2_CLOSEOUT_1_TEST_RESULT.json)。验证器源码 SHA 记录于该 JSON 的 `closeout_validator_source_sha256`。

## D. 历史证据与边界

- `source_sha_at_g2=e9364aa61663fdf27c3d31c8ae003c07daaae05c`；本轮 `validator_sha_at_closeout` 单独记录，不要求等于历史构建 SHA。
- 原始 G2 Context、部署身份、probe 和测试结果未修改；本轮未重新建立 Context、未重建 probe。
- 未启动 ROS Planner，未发送任何 `ComputePathToPose`、`NavigateToPose` 或 Clear Costmap 请求。
- `original_evidence_modified=false`、`real_action_submitted=false`、`l3_granted=false`。

## E. Git 与依赖覆盖

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式依赖为本阶段验证器、结构化结果和报告，均纳入本次提交。Docker、ROS、历史 Context、构建产物及大型日志保留在 `/home/robot/TAG_CH2_C3_2_2_C2_G2_VERIFY_20261121`，并已记录身份和复现命令。

## F. G3 交接

G2 Context ID：`0920e0f836a0fe42e225b65ffbe6a8a1984b2bf114b56241d0043fb5b6f84b9c`。

G2 正式 probe SHA：`b18d5f54275b32b258b2fe7bbad9c5f1f24bbb4ecf1d3f2dfe7688ec54df2700`。

G2 受控环境已经关闭。G3 必须重新建立在线 Planner 会话并重新取得当次查询前资格、Action 终态、H0 恢复和 attempt 证据；G2 零 Action 预检不能替代真实 Action 验证，也不授予 L3。
