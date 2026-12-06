# TAG_CH2-E2-CURRENCY-RECOVERY-AND-STABLE-DECISION-FIX

状态：`INCOMPLETE / RUNTIME_FAILURE`（等待GPT审查）

## 1. 修改与身份

本轮算法提交：`5e0642c05313bedf130e7ebfa7c7da80d46fb40a`。
本轮探索器提交：`5e8a3ea46c7869b8b62d08c21ee7996f2342357d`。

算法修改增加了冻结/当前 OccupancyGrid 与 Costmap 的几何诊断字段，并补充在线Admission测试；探索器将连续输入恢复失败计数与正常决策attempt分离，成功派发后清零恢复失败计数，但不重置查询预算。未修改风险、DP、统一访问代价、原生前沿搜索、Preemption判据或Nav2配置。

## 2. 构建与离线验证

在 `autonomous-exploration-benchmark:jazzy-harmonic` 的持续编译容器中使用Debug配置构建三个包。安装目录为 `/tmp/tagch2_e2_currency_fix_install_20261207_v2`。compile_commands和CMakeCache确认 `CMAKE_BUILD_TYPE=Debug`，三个包均未定义 `NDEBUG`。安装二进制嵌入SHA分别为算法 `5e0642c...`、探索器 `5e8a3ea...`。

聚焦回归：Explorer `test_preemption_flow`、`test_control_service_and_idle`，以及 adapter `test_tag_ch2_online_admission` 均在最终增量构建中通过；后者包含 Costmap 几何诊断断言。完整核心16/16通过，Explorer完整10/10通过。ROS adapter完整集合中3项历史测试因本次隔离工作区缺少旧夹具文件而未通过（`graph_discovery_probe.cpp`、`TAG_CH2_C4_3_SELECTION_PROTOCOL_V2.json`），不是本轮源码编译错误，已保留原始输出，不将其标为PASS。

Manifest生成并完成容器内E1/E2无仿真Preflight，结果为 `PREFLIGHT_ONLY` / `MANIFEST_VALID`。宿主机直接校验因 `/workspace/deploy/install` 仅为容器路径而不适用。

## 3. 真实运行边界与结果

X11预检通过。按授权仅启动1次Heuristic运行容器；容器在产生任何审计文件前立即退出，`heuristic_run`目录为空，且容器使用 `--rm`，没有可回收的容器日志。因此无法确认Benchmark、Gazebo或Explorer是否真正启动，不能把该次归因于算法失败。未启动Ours；未执行重试、Original、Corridor或正式科研episode；未提交可确认的NavigateToPose/ComputePathToPose证据。

该运行不满足真实Heuristic成功标准，T1—T12完整专项矩阵也尚未全部实现并实际执行，故 `ACCEPTANCE_EVIDENCE_INTEGRITY=FAIL`，不得进入Ours或报告在线恢复完成。证据目录：`/home/robot/TAG_CH2_E2_CURRENCY_RECOVERY_FIX_20261207/`。

## 4. 交付边界

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮项目自有源码、测试和配置均在对应仓库；Docker镜像、编译产物和外部证据目录按运行规范留在仓库外并记录路径。

本报告与结构化结果仅记录实际构建、测试和运行状态；不把缺失历史夹具、空运行证据或静态检查扩大解释为真实在线能力。旧未跟踪E1文件保持原样。
