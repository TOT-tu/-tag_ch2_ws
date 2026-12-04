# TAG_CH2-E2-BOOKSTORE-STARTUP-REPEATABILITY-DIAGNOSTIC

状态：`PARTIAL_COMPLETE_WITH_EVIDENCE`

本轮目标是诊断性 Bookstore Readiness 重复性，不是正式科研 episode；Explorer Start、ComputePathToPose、NavigateToPose 和三模式 Pilot 均未执行。

## 1. 身份与环境

- 算法仓库运行源码：`89e3c001be0c2ce3503bb003e30ec34df896c5c3`
- Explorer 冻结源码：`7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1`
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- ROS 2 Jazzy、`runc`、`bridge`、1 GiB shm、`ROS_DOMAIN_ID=221`、`ROS_LOCALHOST_ONLY=0`、`:0`、只读 Xauthority、`QT_X11_NO_MITSHM=1`；未切换 offscreen/headless，未修改 Benchmark、SLAM、Nav2 或传感器配置。
- 当前部署 manifest：`/home/robot/TAG_CH2_E2_BOOKSTORE_STARTUP_REPEATABILITY_20261204_DEPLOYMENT_MANIFEST.json`，其 SHA 记录在私有证据清单中。

本次 Debug 构建使用已验证 Jazzy 镜像和隔离 `/tmp` 工作区。核心 CTest 构建成功；ROS adapter 中依赖仓库外历史 fixture 的若干旧测试因 fixture 不存在而失败，未将其误报为本次脚本故障：`test_tag_ch2_fixed_problem_io`、`test_tag_ch2_action_evidence_python`、`test_tag_ch2_fixed_problem_validation`、`test_tag_ch2_controlled_environment`、`test_tag_ch2_currency_diagnostics_json` 及两个 C4 历史 gate 测试。生产脚本离线专项测试均通过。

## 2. 离线修复与测试

时间域修复位于 `scripts/e1/run_e1_online.sh`：查询和 Benchmark→Active elapsed 使用 Python `time.monotonic_ns()`；Unix 墙钟字段单独保存，未用 `time.time()` 与单调时间混算。诊断仍复用原有三节点查询，不增加 ROS CLI 次数；180 秒初始等待、30 秒最终确认、Active 正则、cleanup 和安全门禁不变。

实际测试：

- `python3 scripts/e1/test_lifecycle_query_diagnostics.py -v`：4/4 PASS（ACTIVE、INACTIVE、TIMEOUT、NONZERO、EMPTY/MALFORMED、单调时间、剩余期限及有界记录）。
- `python3 scripts/e1/test_runner_exit_diagnostics.py -v`：7/7 PASS（cleanup、set-u、Episode ID 传播/回退）。
- `python3 scripts/e2/test_capture_e2_runner.py -v`：3/3 PASS。
- `bash -n scripts/e1/run_e1_online.sh scripts/e2/run_e2_experiment.sh`、JSON 解析和 `git diff --check`：PASS。

## 3. 三次实际 Benchmark 启动

| 运行 | Benchmark | 首次 Readiness | 稳定 Readiness | Lifecycle 结果 | 清理 |
|---|---|---|---|---|---|
| `BOOKSTORE-STABILITY-R01B` | 启动 | PASS | PASS | 81 次查询；首次三者全 Active 为启动后 194.951 s；超时59、非零7、Active15 | PASS，容器已删除 |
| `BOOKSTORE-STABILITY-R02` | 启动 | 未产生 | 未产生 | 27 次查询；曾短暂全 Active（21.965 s），最终确认阶段出现超时/无响应，Planner/Controller 未保持 Active | PASS，容器已删除 |
| `BOOKSTORE-STABILITY-R03` | 启动 | 未产生 | 未产生 | 93 次查询；超时61、非零9、非 Active23；未观察到三者同时 Active | PASS，容器已删除 |

R01 的 `environment_readiness.json` 与 `environment_readiness_stable.json` 均确认 clock、OccupancyGrid、Costmap、map/odom/base TF、SLAM/Nav2 lifecycle、规划/导航服务可用，Action 提交数为零。R02/R03 在 Runner 最终 lifecycle 门禁前退出，因此对应 readiness 文件标记 `NOT_PRODUCED`，不能用 Benchmark 日志替代 readiness 资格。

## 4. 故障诊断

R02 的最早可确认故障是 `NAV2_LIFECYCLE_QUERY_TIMEOUT`/`QUERY_NONZERO_EXIT` 的间歇性 lifecycle 服务发现或响应不稳定：初始阶段先出现 `Node not found` 和超时，随后曾全部 Active，但最终确认窗口内 Planner/Controller 查询超时，Runner 保守拒绝进入 readiness。没有证据证明是 Gazebo 崩溃、TF 根因或 DDS 根因。

R03 的最早可确认故障是 `NAV2_NOT_ACTIVE` 与 `NAV2_LIFECYCLE_QUERY_TIMEOUT`：最终确认中 Planner/Controller 返回 `inactive [2]`，BT Navigator 查询超时。保持 `ROOT_CAUSE_NOT_DETERMINED`，不能仅凭相关日志归因于图形或 TF。

TF：R01 readiness 的三个 TF 均有效；R02/R03 未进入 readiness，未产生独立 `/tf`、`/tf_static`、`/odom` 原始消息捕获，报告为 `NOT_PRODUCED`。Benchmark 日志中的早期“Invalid frame ID”仅是启动过程相关输出，不能证明最终 TF 根因。

图形：R01 出现 RViz 插件/GLSL 警告和 cleanup 阶段 `exit code -11`，但 readiness 已 PASS，归类为 `RVIZ_CLEANUP_PHASE_CRASH`，不是运行期 readiness 失败；R02 RViz 正常结束；R03 cleanup 阶段再次出现 RViz `-11`，同样不证明其为首因。Gazebo 两次出现 `failed to create drawable` 日志，但 R01 仍完成 readiness，R02/R03 的最早失败仍是 lifecycle 门禁，故 Gazebo drawable 仅记为相关警告，`SUSPECTED_NOT_CONFIRMED`。

## 5. 证据与交付

每次运行的原始日志、结构化 lifecycle JSONL、summary、readiness（或 `NOT_PRODUCED` 标记）、cleanup、脱敏 Docker inspect、环境 fingerprint 和 SHA 清单已上传私有证据仓库：

`TOT-tu/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130`，提交 `a6aa0a9fd2a3a99bb9107a58dcc23c6b82da33b0`，已完成远程 read-back。

算法报告引用的本地原始目录：

- `/home/robot/TAG_CH2_E2_BOOKSTORE_STARTUP_REPEATABILITY_20261204_R01B_*/BOOKSTORE-STABILITY-R01B`
- `/home/robot/TAG_CH2_E2_BOOKSTORE_STARTUP_REPEATABILITY_20261204_R02_*/BOOKSTORE-STABILITY-R02`
- `/home/robot/TAG_CH2_E2_BOOKSTORE_STARTUP_REPEATABILITY_20261204_R03_*/BOOKSTORE-STABILITY-R03`

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式入口和诊断测试均为算法仓库已跟踪文件；Docker、ROS、Benchmark 及真实运行原始日志作为外部环境/证据仓库依赖，均记录了身份和复现条件。未上传 Xauthority、Cookie 或其他凭据。

## 6. 结论

三次有效 Benchmark 启动中 1 次完成稳定 Readiness、2 次在 lifecycle 最终确认阶段失败；因此结论为 `PARTIAL_COMPLETE_WITH_EVIDENCE`，可确认存在启动重复性问题但尚未确定唯一根因。不要写成 `ISSUE_PERMANENTLY_RESOLVED`，也不建议基于本轮结果自动进入三模式 Pilot。科学边界保持：`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`COVERAGE_REFERENCE=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。
