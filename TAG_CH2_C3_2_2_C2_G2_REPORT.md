# TAG_CH2-C3-2-2-C2-G2

## 状态

`COMPLETE（正式交付，等待 GPT 审查）`

本阶段仅完成真实 Docker/Jazzy 受控部署身份核查、正式 probe 构建、Controlled Context 建立和零 Action 预检。没有发送 `ComputePathToPose`、`NavigateToPose` 或 `ClearEntireCostmap`，没有发布 C3 batch/ledger/attempt，也没有授予 L3 资格。

## 1. 身份与环境

- 算法仓库 HEAD：`e9364aa61663fdf27c3d31c8ae003c07daaae05c`
- 探索器仓库 HEAD：`37db975e0ec26cba504a194b0d5dad2a22d6d012`
- Docker 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- 预检容器 ID：`42c3c3932e68422fac3bc69aaadd5bd2988012f0d6f3152f5184ed49c27212f6`
- 容器镜像 ID 与镜像检查结果一致；`network=none`、`ROS_DISTRO=jazzy`、`ROS_DOMAIN_ID=190`、`ROS_LOCALHOST_ONLY=1`。
- C1 问题：`2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`。

Docker `create → inspect → start → inspect` 原始证据保存在仓库外证据目录的 `preflight6_container_inspect.json`、`preflight6_container_state.json` 及 `preflight6.log`。

## 2. 构建与实现身份

使用只读挂载的当前算法/探索器源码，在隔离工作区完成 Jazzy Debug 构建：

```bash
colcon --log-base /evidence/deployment_ws/log build --executor sequential \
  --packages-up-to tag_ch2_ros_adapter \
  --build-base /evidence/deployment_ws/build \
  --install-base /evidence/deployment_ws/install \
  --cmake-args -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
```

此前一次构建命令在加载 overlay 时因 `set -u` 下的 `COLCON_TRACE` 未定义退出；该次三个包已经完成编译。最终证据使用随后独立容器加载同一安装空间，并通过 CTest 验证。该环境问题没有被当作源码失败。

正式 probe：

- 路径：`deployment_ws/install/tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_controlled_query_probe`
- SHA-256：`b18d5f54275b32b258b2fe7bbad9c5f1f24bbb4ecf1d3f2dfe7688ec54df2700`
- `planner_runtime_configuration.json` 中记录了该 probe、Planner Server 和动态库身份；实现身份：`13a78c8d127b95110f11a5825bd2c91d2cee69262cc44752275efd98d00ca3f2`。
- Planner Server 二进制 SHA-256：`f884d9aae7b1697c7b776dfa021ecf9f080993111a8e60e4a4ed5aba4cc87b74`。
- CTest：`tag_ch2_path_refinement` 15/15，`tag_ch2_ros_adapter` 18/18；`ctest.log` 为原始输出。
- Debug `compile_commands.json` 未发现 `-DNDEBUG`。

## 3. Controlled Context 与 H0

本次从严格 C1 冻结问题启动固定地图/TF 和 `/reference` Planner Server，未复用历史 Context。新 Context：

`reference_context_0920e0f836a0fe42e225b65ffbe6a8a1984b2bf114b56241d0043fb5b6f84b9c`

Context 记录的实现身份与本次运行一致，`_controlled_pre_query_qualification()` 返回 `PASS`，Planner 参数和服务/节点所有权通过。建立后再次通过 `GetCostmap` 读取两次，原始栅格、geometry、frame 和 content ID 均与 H0 一致：

- Context manifest SHA-256：`bac3fd6b1c533e6a019104cfd04001538285cb82c469e5a07b704366d99d9c2c`
- `controlled_costmap.bin` SHA-256：`3d890a225af79a9725679056f1c6e43e5578d910154b848bdb35238d5196b069`

## 4. 零 Action 预检

仅在内存中调用 `create_batch_plan`、`build_frozen_controlled_request`、`adapt_controlled_request` 和 `validate_c3_bound_request` 的第一条合法关系。预览文件标记为 `NON_EXECUTED_PREFLIGHT`；没有创建 batch 目录、ledger、`QUERY_INTENT` 或 attempt。

- `compute_path_action_submitted=false`
- `real_action_submitted=false`
- `navigate_action_submitted=NOT_VERIFIED`
- `clear_costmap_called=NOT_VERIFIED`
- `ZERO_ACTION_CODE_PATH_VERIFIED=true`
- `INDEPENDENT_ACTION_TRAFFIC_OBSERVED=NOT_VERIFIED`

这些字段严格区分代码路径证明与独立 Action 流量观测；本阶段不把前者描述成后者。

## 5. T1–T12 与负例矩阵

| 项目 | 结果 | 实际证据 |
|---|---|---|
| T1 Docker 身份 | PASS | `deployment_identity.json`、容器 inspect |
| T2 Debug 构建 | PASS | `build_retry4.log`、安装空间 |
| T3 正式 probe | PASS | probe SHA 与可执行权限 |
| T4 实现依赖身份 | PASS | `planner_runtime_configuration.json` |
| T5 CTest/断言 | PASS | `ctest.log`、compile commands |
| T6 唯一受控 Planner | PASS | `pre_query_qualification`、graph |
| T7 新 Controlled Context | PASS | Context manifest |
| T8 H0 一致性 | PASS | `zero_action_result.json` |
| T9 C3 冻结请求 | PASS | `non_executed_frozen_request.json` |
| T10 零 Action | PASS | 零查询运行产物、无 query audit/ledger |
| T11 ROS 清理 | PASS | `cleanup_audit.json`，状态 PASS |
| T12 证据身份 | PASS | `deployment_identity.json`、Context SHA |
| 负例：镜像不一致 | PASS | 隔离临时证据拒绝检查 |
| 负例：probe SHA 不一致 | PASS | 隔离临时证据拒绝检查 |
| 负例：Context/H0 不一致 | PASS | 隔离临时证据拒绝检查 |
| 负例：缺少 cleanup PASS | PASS | 隔离临时证据拒绝检查 |

机器可读结果：`TAG_CH2_C3_2_2_C2_G2_TEST_RESULT.json`。离线核查命令：

```bash
python3 scripts/verification/check_c3_2_2_c2_g2.py \
  --evidence /home/robot/TAG_CH2_C3_2_2_C2_G2_VERIFY_20261121 \
  --algorithm-sha e9364aa61663fdf27c3d31c8ae003c07daaae05c \
  --frontier-sha 37db975e0ec26cba504a194b0d5dad2a22d6d012 \
  --ctest-exit 0
```

## 6. 清理与边界

`cleanup_audit.status=PASS`：Planner、固定地图进程组均有界退出，地图/TF 发布者和受控服务清零。所有本阶段创建的 Docker 容器已在保存 inspect/退出证据后清理；原有用户容器未触碰。大型构建空间、Context、ROS 日志和 Docker 原始证据均保留在仓库外：

`/home/robot/TAG_CH2_C3_2_2_C2_G2_VERIFY_20261121`

`REAL_ACTION_SUBMITTED=false`，`REAL_ROS_VERIFIED=false`（本阶段是受控零 Action 证据，不是路径查询证据），`M2_REAL_QUERY=NOT_VERIFIED`，`L3=NOT_GRANTED`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。正式入口为本报告中的两个 G2 Python 脚本及其报告/机器结果；ROS/Docker/C1 原始问题属于外部依赖，版本、镜像、路径和 SHA 已在报告及仓库外证据中记录。构建产物和大型原始日志未纳入 Git。

## 7. G3 前置条件

G3 仍需在新的、独立授权的真实查询阶段重新获得查询前资格，明确关系、Action 审计、Costmap 恢复和 attempt 证据；本 G2 预检不能替代 G3 的 `pre_query_qualification.json`，也没有证明任何真实路径代价或 L3 资格。
