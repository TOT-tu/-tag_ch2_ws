# TAG_CH2-E2-DEPLOYMENT-IDENTITY-RECOVERY-AND-PREFLIGHT

## 状态

`INCOMPLETE`。当前冻结源码、Debug 构建、安装包和 Manifest 身份均已恢复并通过验证；E2 的 `--preflight` 入口只生成 E2 请求文件，不向 E1 转发 `--preflight`，因此固定的 `capture_e2_runner → run_e2_experiment.sh → run_e1_online.sh` 完整生产 preflight 尚未得到验证。未启动仿真或任何导航动作。

## 冻结源码

- Algorithm runtime SHA：`5eeef4e3d54002d4df325a5c626aa99b0a9d9ccb`
- Explorer runtime SHA：`87e32da84764c55a178aee89950564b0849d0463`
- 冻结目录：`/home/robot/TAG_CH2_E2_FROZEN_RUNTIME_20261206/{algorithm,explorer}`
- 两个目录均有独立 `.git/` 目录，生产源码 diff 为空，冻结目录只读挂载。
- 开发仓库文档 HEAD 与运行源码 SHA 分开记录；开发工作区原有两个未跟踪 E1 历史文件未修改。

## Debug 构建与测试

使用镜像 `autonomous-exploration-benchmark:jazzy-harmonic`，实际 ID 为：
`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。

构建目录为容器内 `/tmp/tag_ch2_deploy_build_20261206`，配置为 `Debug`、`BUILD_TESTING=ON`、导出 compile commands；同时使用：

```text
-DTAG_CH2_BUILD_SOURCE_REVISION_OVERRIDE=5eeef4e3d54002d4df325a5c626aa99b0a9d9ccb
-DFRONTIER_EXPLORATION_SOURCE_REVISION_OVERRIDE=87e32da84764c55a178aee89950564b0849d0463
```

最终 overlay 下的结果：核心 `16/16 PASS`，ROS adapter `24/24 PASS`，Explorer `8/8 PASS`。首次 adapter/Explorer 失败是未 source 本轮 overlay 导致的 typesupport 缺失；source 新 overlay、提供既有离线 fixture 后重新执行全部通过。三个 CMakeCache 均为 Debug，关键 compile commands 未发现 `NDEBUG`。

## 新部署与 Manifest

- Host install：`/home/robot/TAG_CH2_E2_DEPLOYMENT_20261206/install`
- Runtime install：`/deployment/install`
- Manifest：`/home/robot/TAG_CH2_E2_DEPLOYMENT_20261206/deployment_manifest.json`
- Git 证据副本：`deployment_identity_recovery_and_preflight_20261206/NEW_DEPLOYMENT_MANIFEST.json`
- Manifest 验证输出：`MANIFEST_VALID`
- Explorer executable SHA：`ca61d57c514dcfbcac2842b0145ace252875109585f7cf8cf3cf7a476978a75d`
- Explorer node library SHA：`0718dcc7ff453f5b36ab97e50487568da196d60f07ff5edbe74c1a42882e2d75`
- TAG_CH2 executable SHA：`9a4f0df8541d29fee0f99c490daf00be3f8139f3d80a037850a0c0eaa42976e6`

六个 Manifest 反例（旧算法身份、错误算法 SHA、错误 Explorer SHA、Artifact 摘要、嵌入 revision、缺失 Artifact）均实际返回非零并被拒绝。新安装库嵌入 Explorer SHA，TAG_CH2 可执行文件嵌入 Algorithm SHA；完整结果见 `EMBEDDED_REVISION_VERIFICATION.json`。

## 无仿真 Preflight

- E2 生产入口 `--preflight`：PASS，但实际只生成 `episode_request.json`，没有调用 E1。
- E1 生产入口直接 `--preflight`：PASS；`preflight_result.json` 为 `PASS`，Observer request 为 `runtime_started=false`。
- 因 E2 未转发 preflight，完整固定链路状态为 `NOT_VERIFIED`，不能把两个独立 PASS 合并宣称为完整 E1/E2 chain PASS。
- Bookstore、Gazebo、SLAM、Nav2 production、Explorer process、Explorer Start、NavigateToPose、ComputePathToPose 和正式 episode 均为 0。

## 证据

证据目录：
`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/deployment_identity_recovery_and_preflight_20261206/`

包含冻结身份、差异审计、只读挂载计划、构建环境、Debug/CTest 日志、CMake/NDEBUG 审计、Manifest、Artifact 摘要、嵌入 revision、反例验证、E1/E2 preflight 输出、运行路径映射及 SHA manifest。构建目录和安装产物未纳入 Git；安装包保留在本机登记路径。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮没有新增正式运行脚本或生产依赖，仅使用已有已跟踪入口；新安装包属于外部构建产物，路径、来源 SHA 和摘要已记录。

## 结论

旧 P01 部署的算法身份问题已解决；新部署满足 Manifest、Artifact 和嵌入 revision 门禁，且无仿真 E1 直接 preflight 已通过。但在修复或明确授权 E2→E1 preflight 转发前，不具备宣称“固定生产链完整 preflight PASS”的条件，也不自动申请 Bookstore Readiness-only。真实 Bookstore readiness、Observer Clock/Odometry、速度 Topic 图和 P01 物理根因仍为 `NOT_RUN/NOT_VERIFIED`。

