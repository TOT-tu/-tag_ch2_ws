# TAG_CH2-E2-DEPLOYMENT-IDENTITY-FIX-AND-ORIGINAL-VERIFY

状态：`COMPLETE_PENDING_GPT_REVIEW`

## 1. 部署身份修复

上一轮阻断原因是把离线工具 `tag_ch2_risk_export_worker` 填入了
`expected_tag_ch2_executable`。该工具不会由 Bookstore Original 生产链加载，且不含当前
Algorithm SHA。修复后 Manifest 使用实际生产可执行文件：

`tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_online_decision_node`

Original 仍通过 E2 自动加入 `--skip-tag-ch2`，因此该节点在本次 Original episode 中不启动；它仅作为统一部署身份合同中的合法 TAG_CH2 生产产物。离线风险 Worker 不再列入关键运行产物。Explorer 关键动态库改为实际加载的
`libfrontier_exploration_ros2_node.so`，而不是未加载的 core 库。

最终 Manifest 实际通过：

```text
python3 scripts/e1/runtime_guards.py validate-manifest ...
MANIFEST_VALIDATION=PASS
```

Manifest：`/home/robot/TAG_CH2_E2_DEPLOYMENT_IDENTITY_FIX_20261207/deployment_manifest_original.json`

Algorithm SHA：`31ced2a2a3ad4f970608d8b53ef19e76ddea8d2a`

Explorer SHA：`b22ad1a905b647eac65c2733e8b9d71b92f84c39`

镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
（`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`）。

## 2. 回归和无仿真 Preflight

使用当前冻结 SHA 的 Jazzy Debug 构建，显式传入：

```text
-DFRONTIER_EXPLORATION_SOURCE_REVISION_OVERRIDE=b22ad1a905b647eac65c2733e8b9d71b92f84c39
-DTAG_CH2_BUILD_SOURCE_REVISION_OVERRIDE=31ced2a2a3ad4f970608d8b53ef19e76ddea8d2a
```

CTest：Explorer 10/10、Path Refinement 16/16、ROS Adapter 24/24，全部 PASS；`compile_commands.json` 未定义 `NDEBUG`。测试中依赖的固定问题与小型 JSON 配置来自算法仓库或已验证外部固定问题目录，未将构建产物提交。

E1 生产入口无仿真 Preflight 已通过，输出位于：
`/home/robot/TAG_CH2_E2_DEPLOYMENT_IDENTITY_FIX_20261207/e1_preflight/`。

## 3. 原作者语义核对

镜像内实际 Benchmark 源码的 Visible Gain 分支在低可见增益后直接
`request_active_goal_cancel(...)`；当前 Explorer 则保留该 TAG_CH2 可信终态门禁，并对 Native MRTSP 的替换候选使用现有
`has_stable_replacement_candidate()` 防抖后再取消/替换。这是本项目为避免单次观测造成目标抖动而做的**有意修改**，不是“完全原生等价”声明；MRTSP 选择数学未修改。Benchmark 的其余关键参数与当前 Original 配置一致，除自动实验所需 `return_to_start_on_complete=true`（镜像手动配置为 false）外，均按原生值冻结。

## 4. 唯一 Original 真实验证

证据目录：
`/home/robot/TAG_CH2_E2_DEPLOYMENT_IDENTITY_FIX_20261207/bookstore_original_verify/`

实际结果：

- G4 readiness：PASS，`/clock`、Laser/地图、TF、SLAM 和 Nav2 lifecycle 均有效；Start 前 Action 提交数为 0。
- Explorer Start：1 次，确认送达。
- `NavigateToPose`：11 次；未启动 P02/P03，未提交 `ComputePathToPose`。
- 真实前沿探索：`FRONTIER_EXHAUSTED`，`episode_complete=true`。
- 返航：`dispatch_id=11`，Goal UUID `3b7d196bc253c2d2b2e1c06a149f5506`，`STATUS_SUCCEEDED`。
- 应用层 Stop：CONFIRMED；Explorer、Benchmark、metrics collector、control session 均完成身份化清理；容器由 `--rm` 删除。

关键原始证据 SHA-256：

| 文件 | SHA-256 |
|---|---|
| `episode/frontier_explorer.log` | `9d53f64a4e63aa97c780c2572e1a793c88fcf31c88f4e85d8ea5702695140693` |
| `episode/decision_navigation_closure_summary.json` | `02cc5ba96288a9a09206f33d0b5677089f5cb76a2826d8f59ac826ec184d4fea` |
| `episode/process_cleanup_summary.txt` | `a805c2074e3dd0d8844396c3aa69b1d29e9b548014c7de7780e7869c30cb5a3a` |
| `episode/runtime_stop_timeline.json` | `b289d44f6599be9f1d072f5ea058e542316aa10731e7979c6c6102c89f952c1f` |

## 5. 交付自审

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。正式入口、配置、Manifest 生成器、身份门禁和测试均来自 Git；Docker、ROS、Gazebo、Nav2 与真实地图属于已记录外部依赖。历史未跟踪 E1 文件未纳入本轮。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`。本轮身份检查、Debug 构建、无仿真 Preflight 和唯一 Original 运行均对应上述冻结源码；原始证据未覆盖，未启动 Heuristic、Ours 或 Corridor。
