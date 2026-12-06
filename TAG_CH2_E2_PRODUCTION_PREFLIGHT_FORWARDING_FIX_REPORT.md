# TAG_CH2-E2-PRODUCTION-PREFLIGHT-FORWARDING-FIX

状态：`COMPLETE_PENDING_GPT_REVIEW`

本阶段修复 E2 生产入口的 `--preflight` 转发。此前 `scripts/e2/run_e2_experiment.sh` 只写入 E2 请求文件并直接退出，未调用 E1 的 `--preflight`。现在 E2 在三种执行模式中只接受一个显式模式，`--preflight` 会调用固定的 `run_e1_online.sh --preflight` 链，并验证 E1 退出码及生产预检证据；readiness 和 real-execution 分支保持原有参数语义。

## 修改文件

- `scripts/e2/run_e2_experiment.sh`
- `scripts/e2/test_e2_online_readiness_closeout.py`
- `scripts/e2/test_preflight_forwarding.py`

生产源码冻结身份（构建和完整链验证使用）：

```text
algorithm: daea4ce6669bd74052175d7bdcc6d9dda7717622
explorer:  87e32da84764c55a178aee89950564b0849d0463
```

## 验收映射

| 要求 | 生产入口/实现 | 实际测试与断言 | 状态 |
|---|---|---|---|
| T1 转发和模式隔离 | `run_e2_experiment.sh` preflight 分支及 `mode_flags` | `PYTHONPATH=scripts/e2 python3 -m unittest scripts.e2.test_preflight_forwarding...`；检查 E1 参数、`PREFLIGHT_ONLY`、零 Action、冲突拒绝 | PASS |
| T2 失败和证据传播 | E2 `runner_invocation_status.json`/`preflight_forwarding_status.json` | fake E1 非零返回、缺证据；实际 E1 错误 manifest 退出非零且状态为 FAIL | PASS |
| T3 新部署身份 | Jazzy Debug 构建和 manifest | 新算法 SHA 构建，manifest 验证及算法摘要/产物摘要负例；二进制嵌入 SHA 检查 | PASS |
| T4 完整生产预检链 | `capture_e2_runner -> run_e2_experiment.sh -> run_e1_online.sh` | Jazzy 容器中实际执行完整链；E1 `PASS`、observer `runtime_started=false`、外层退出码 0 | PASS |
| T5 受影响回归 | E2 既有测试、三包 CTest | 23 项宿主专项测试、核心 16/16、adapter 24/24、Explorer 8/8 | PASS |

## 实际测试证据

宿主专项测试：

```bash
bash -n scripts/e2/run_e2_experiment.sh
PYTHONPATH=scripts/e2 python3 -m unittest \
  scripts.e2.test_preflight_forwarding \
  scripts.e2.test_e2_online_readiness_closeout \
  scripts.e2.test_capture_e2_runner
```

结果：`23 tests`, `OK`。证据：`production_preflight_forwarding_fix_20261206/host_specialized_tests.log`。

Jazzy 容器：`autonomous-exploration-benchmark:jazzy-harmonic`，镜像 ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，`ROS_DISTRO=jazzy`，Debug 构建，编译数据库未发现 `-DNDEBUG`/`/DNDEBUG`。

```bash
colcon --log-base /tmp/tag_ch2_preflight_fix_ws/log build --executor sequential \
  --packages-up-to tag_ch2_ros_adapter \
  --cmake-args -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
    -DTAG_CH2_BUILD_SOURCE_REVISION_OVERRIDE=daea4ce6669bd74052175d7bdcc6d9dda7717622 \
    -DFRONTIER_EXPLORATION_SOURCE_REVISION_OVERRIDE=87e32da84764c55a178aee89950564b0849d0463
```

- `tag_ch2_path_refinement`: 16/16 PASS (`core_ctest.log`)
- `tag_ch2_ros_adapter`: 首次运行因容器未挂载历史 C1 fixture 的环境性缺失为 2 项 FAIL；补齐只读 fixture 后同一 Debug 构建重跑 24/24 PASS (`adapter_ctest_rerun.log`)。
- `frontier_exploration_ros2`: 8/8 PASS (`explorer_ctest.log`)

完整生产链命令（无仿真、无 Start、无 Action）：

```bash
python3 scripts/e2/capture_e2_runner.py --run-id E2-PREFLIGHT-FORWARDING-20261206 \
  --evidence-root <evidence>/full_chain_preflight --timeout-s 120 \
  --require-runtime-fingerprint -- bash scripts/e2/run_e2_experiment.sh --preflight \
  --algorithm-id ORIGINAL_MRTSP --episode-id E2-PREFLIGHT-FORWARDING-20261206 \
  --output <evidence>/full_chain_preflight/episode \
  --configuration scripts/e2/e2_pilot_configuration.json --scene bookstore \
  --source-revision 87e32da84764c55a178aee89950564b0849d0463 \
  --deployment-manifest <evidence>/deployment_manifest.json \
  --lifecycle-gate-mode persistent --enable-nav-stall-observer \
  --nav-stall-observer-config scripts/e2/nav_stall_observer_config_v1.json
```

实际结果：外层退出码 0；`preflight_result=PASS`；`e1_exit_code=0`；`runtime_started=false`；`real_action_submission_count=0`。证据目录为：
`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/production_preflight_forwarding_fix_20261206/`。

T2 的实际 E1 manifest 身份错误链返回非零，`preflight_forwarding_status.status=FAIL`，未被 E2 请求文件冒充成功。

## 边界与交付自审

- `REAL_ROS_VERIFIED`: 未执行；本阶段仅验证无仿真生产预检链。
- `NOT_VERIFIED`: Bookstore/Gazebo/SLAM/Nav2、Explorer Start、ComputePathToPose、NavigateToPose。
- 真实 ROS start 次数：0；真实 Action 提交次数：0。
- `RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式入口及测试脚本均在算法仓库 Git 中；Docker/Jazzy、历史 C1 fixture 和构建产物作为外部复现条件记录在证据中，未提交大型产物。
- `ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`：测试实际执行生产入口，未手工设置 E1 资格结果；负例由 manifest 门禁和证据完整性检查触发。
- 首次 adapter CTest 的两项失败是容器未提供历史 C1 fixture；补齐只读 fixture 后未修改源码并重跑通过，原始日志保留。

本报告提交后等待 GPT 源码/证据审查，不自动进入真实 E2 运行。

## Git 交付记录

- 算法仓库运行源码冻结提交：`daea4ce6669bd74052175d7bdcc6d9dda7717622`
- 算法仓库报告初始提交：`2ab81ed3c12f03ed74e40f02af094b362c3bfd4f`（最终文档元数据提交见交付回复）
- 证据仓库提交：`a758fffc2990262cb571c42ca546395f650d27fd`
- 两个提交均已推送对应 `origin/main`。本地工作区仅保留此前用户已有的两个未跟踪 E1 文件；本任务未修改或纳入它们。
