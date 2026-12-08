# TAG_CH2-E2-NAV-PREEMPTION-CROSS-REPO-REGRESSION-RECOVERY

状态：`COMPLETE_PENDING_GPT_REVIEW`

本轮没有修改 Algorithm 或 Explorer 生产代码、Currency、Preemption、导航参数或测试断言。恢复措施是纠正测试构建身份并隔离 A/B ROS domain；前置 `afb52e1...` 抢占修改保留。

## 根因结论

`FIRST_REJECTION_ROOT_CAUSE: CONFIRMED_TEST_ENVIRONMENT_CROSS_DOMAIN_CONTAMINATION`

此前 A/B 测试并行运行在同一个默认 ROS domain。两组使用相同节点名、话题、session、batch 和 decision identity，导致 A 收到 B 的 Request、B 收到 A 的 Request。Algorithm 的拒绝门禁实际命中：

- R8：`request.source_revision != source_revision_`
- R9：`request.batch.source_revision != source_revision_`

首个请求中 R1/R2/R3/R4/R5/R6/R7/R10 均为 false；随后出现 stale-result 是跨组结果串扰的后果。Algorithm 没有错误放宽门禁，也没有发现真实 single-inflight 回归。

上一轮单组构建还存在独立身份配置问题：Explorer 没有设置 `FRONTIER_EXPLORATION_SOURCE_REVISION_OVERRIDE`，运行日志为 `source_revision=UNKNOWN`，而测试期望旧 revision。该问题通过显式、真实的 A/B revision 配置纠正。

## A/B 受控对照

两组使用相同 Algorithm 源码 `a1799065e7bf1b9dc1ddbe332ff2657afbf0c706`、相同 Jazzy 镜像、Debug、`BUILD_TESTING=ON`、相同测试输入和独立 build/install 目录。A 使用旧 Explorer，B 使用抢占修改后 Explorer；唯一代码差异是 Explorer revision。

| 组 | Explorer SHA/嵌入 SHA/Expected SHA | ROS domain | 初始 Freeze 链 | 连续两次 Currency 链 |
|---|---|---:|---|---|
| A | `c6ddb1b594bf92793f451ccc876302fcaf796623` / 同值 / 同值 | 231 | PASS | PASS |
| B | `afb52e1cac7e3374589ba6c2ae09d2201c6feade` / 同值 / 同值 | 230 | PASS | PASS |

完整对照见 [AB comparison](TAG_CH2_E2_EXPLORER_AB_REGRESSION_COMPARISON.md)，身份逐行表见 [diagnostic CSV](TAG_CH2_E2_CROSS_REPO_IDENTITY_GATE_DIAGNOSTIC.csv)。

## 测试与实际断言

| Requirement | Entrypoint / assertion | Observation | Status | Evidence |
|---|---|---|---|---|
| G1 | 双仓 `git rev-parse/status/remote` | HEAD 与远端一致；既有未跟踪文件保留 | PASS | terminal capture |
| G2 | A/B 独立 worktree/build/install | A=`c6ddb1...`，B=`afb52e1...`，无共享 build tree | PASS | `/home/robot/TAG_CH2_E2_CROSS_REPO_REGRESSION_RECOVERY_20261208/{A,B}` |
| G3 | `handle_request` gate + polluted run | 首个跨组 Request 命中 R8/R9；decision=100,batch=42 | PASS | `A/ctest.log`, `B/ctest.log`, diagnostic CSV |
| G4 | R1–R10 分解 | R8/R9 true；R1–R7/R10 false for first rejection | PASS | diagnostic CSV + source line 224–231 |
| G5 | Explorer CMake/strings/runtime log | A/B Embedded revision 与各自 SHA 一致 | PASS | A/B CMakeCache, build libraries, isolated CTest logs |
| G6 | Algorithm CMake/test definition | Expected revision 与各组 Explorer SHA 一致 | PASS | A/B `tag_ch2_ros_adapter/CMakeCache.txt` |
| G7 | `ldd` after group overlay source | Test binary resolves group-specific Explorer node library | PASS | recorded `ldd` output |
| G8 | two-group same-test A/B | A PASS/B PASS for both chains | PASS | A/B isolated CTest logs |
| G9 | comparison + gate predicates | Environment contamination, not production lifecycle defect | PASS | comparison report |
| G10 | scope review | No production fix made; only test invocation/identity corrected | PASS | both Git diffs |
| G11 | `test_tag_ch2_deterministic_ros_chain` | refresh→new batch→new decision→zero-query DP→Fake action | PASS | A/B `ctest_isolated_valid_domain.log` |
| G12 | `test_tag_ch2_two_consecutive_currency_recovery` | refresh→refresh→new decision→zero-query DP→Fake action | PASS | A/B isolated logs |
| G13 | `test_tag_ch2_decision_ros_bridge` T2 / revision checks | wrong frozen identity rejected | PASS | B regression log |
| G14 | online admission/refreeze negative cases | identity mismatch, invalid batch, endpoint/currency mismatch rejected | PASS | B regression log |
| G15 | `test_tag_ch2_real_refreeze` | delayed/late work preserves single-inflight safety | PASS | B regression log |
| G16 | deterministic chains | post-cleanup legal request accepted; both chains complete | PASS | A/B isolated logs |
| G17 | `test_preemption_flow` | 38/38, including active-goal preservation and stable replacement | PASS | B regression log |
| G18 | Explorer safety regression | blocked/near-goal/trusted-terminal behavior covered and passed | PASS | B regression log |
| G19 | Original dispatch regression | `test_unified_navigation_dispatch` 5/5 | PASS | B regression log |
| G20 | source diff review | Currency and Preemption production files unchanged this task | PASS | `git diff` |
| G21 | Jazzy Debug build/CTest | A/B builds complete; cross chains 2/2 each; Explorer 4/4; adapter safety 3/3 | PASS | build/CTest logs |
| G22 | Git/evidence | reports, JSON, CSV, comparison committed; large logs external with SHA-256 | PASS | Git status/log and report |

## Build and environment identity

- Container: `autonomous-exploration-benchmark:jazzy-harmonic`
- `CMAKE_BUILD_TYPE=Debug`, `BUILD_TESTING=ON`; active flags were `-g` without `-DNDEBUG`.
- Algorithm build identity: `a1799065e7bf1b9dc1ddbe332ff2657afbf0c706`.
- Explorer A: `c6ddb1b594bf92793f451ccc876302fcaf796623`.
- Explorer B: `afb52e1cac7e3374589ba6c2ae09d2201c6feade`.
- No real Bookstore, Gazebo, Explorer Start, NavigateToPose or ComputePathToPose was run. Fake NavigateToPose was used only by the deterministic tests.
- `RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`.
- `ACCEPTANCE_EVIDENCE_INTEGRITY: PASS` for this recovery task; all forced tests passed under the corrected, isolated environment.

## Evidence SHA-256

| Evidence | SHA-256 |
|---|---|
| A build log | `0661c3b35e0b1274c6791d8c79e15f2e259e5256cb7b6214da23ff3445cdc1ac` |
| B build log | `3a4e125eb6d4d06a9b39b41f22b7254c22c54759d250d856be48ce728ddefbf9` |
| A isolated CTest | `6b495d419e7213f916d49fffe01b8ebbf1323ade51c357bc8a2f516cfe005d56` |
| B isolated CTest | `877dabf6a511c0b86a138eb8b3edf7549aa64bff6dac6c960b1c4ee9d4c5ea06` |
| B regression log | `45141846a878cbf23737c16ad26948ece8c954373422d5ea0a71b616aa5f4568` |

下一步仅等待 GPT 独立审查；本报告不授权真实 Bookstore 运行。
