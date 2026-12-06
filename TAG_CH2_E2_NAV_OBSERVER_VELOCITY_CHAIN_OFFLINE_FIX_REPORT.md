# TAG_CH2-E2-NAV-OBSERVER-VELOCITY-CHAIN-OFFLINE-FIX

状态：`COMPLETE_PENDING_GPT_REVIEW`

本阶段只修复 Observer 的 Bookstore 速度链采集并完成离线/隔离 Jazzy 验收。未启动
Bookstore、Gazebo、Explorer Start、ComputePathToPose、NavigateToPose 或正式科研 episode。

## 1. 修复前问题

1. `/cmd_vel` 在已核实的 Bookstore 图中是 `geometry_msgs/msg/Twist`，生产 Observer
   却将末端角色绑定为 `TwistStamped`。
2. `observe_velocity()` 使用 `velocity:<role>` 查找采样频率，而配置只提供共享的
   `sampling_hz.velocity`，导致角色限频配置不生效。
3. 正常关闭写入 `PASS_SYNTHETIC`，混淆了证据来源和 Observer 完成状态。

## 2. 实际修改

- `scripts/e2/nav_stall_observer.py`
  - 三个速度角色均以 `geometry_msgs/msg/Twist` 建立生产 DDS 订阅。
  - 无 Header 的速度记录 `header_stamp_ns=null`，使用接收单调时间；不伪造消息时间戳。
  - 三个角色共享 `sampling_hz.velocity`，但保留独立 `last_sample` 状态。
  - 正常关闭状态改为 `PASS`；保留 shutdown/flush/output/truncation/dropped 字段。
  - 配置验证支持并校验显式速度消息类型。
- `scripts/e2/nav_stall_observer_bookstore_velocity_v1.json`
  - 新增 Git 跟踪的 Bookstore 专用配置，明确绑定 `/cmd_vel_nav`、`/cmd_vel_smoothed`、
    `/cmd_vel` 和三路 `geometry_msgs/msg/Twist`。
  - `source_status=BOOKSTORE_STATIC_TOPIC_GRAPH_VERIFIED`，动态流仍为
    `DYNAMIC_VELOCITY_FLOW_NOT_YET_VERIFIED`。
- `scripts/e2/test_nav_stall_observer.py`
  - 增加配置角色/类型、非法类型拒绝及三角色独立限频测试。
- `scripts/e2/test_nav_stall_observer_production_ros.py`
  - 使用生产 `NavStallObserverNode` 入口和隔离 Jazzy DDS；三路均发布真实 `Twist`，
    检查非空 JSONL、角色值、类型、数值、接收时间语义、关闭状态和既有 stall/goal 证据。
- `TAG_CH2_ROS_RUNTIME_GUIDE.md`
  - 新增 0.12 节，记录已验证的速度链、采样、证据时机和关闭/容器清理经验。

配置 SHA-256：
`60fff55155be6bd3b527d74a1b0163469b1a3f5d2225b610172d39e99966e444`

## 3. 测试矩阵

| 项目 | 实际命令/环境 | 结果 | 证据范围 |
|---|---|---|---|
| T1 配置与类型 | `python3 -m unittest scripts.e2.test_nav_stall_observer.ObserverTest.test_bookstore_config_roles_types_and_invalid_type_rejection`（Jazzy 容器） | PASS | `SYNTHETIC_TEST` |
| T2 三通道生产 DDS | `python3 -m unittest scripts.e2.test_nav_stall_observer_production_ros -v`，镜像 `autonomous-exploration-benchmark:jazzy-harmonic` | PASS | `SYNTHETIC_INPUT_WITH_REAL_JAZZY_DDS` |
| T3 采样与既有 Observer 回归 | `python3 -m unittest scripts.e2.test_nav_stall_observer scripts.e2.test_nav_stall_observer_ros_transport scripts.e2.test_nav_stall_observer_production_ros -v` | 18/18 PASS | `SYNTHETIC_TEST` + `SYNTHETIC_INPUT_WITH_REAL_JAZZY_DDS` |
| 核心 CTest | `ctest --test-dir /deployment/build/tag_ch2_path_refinement --output-on-failure` | 16/16 PASS | `SYNTHETIC_TEST` |
| ROS adapter 受影响 CTest | `ctest --test-dir /deployment/build/tag_ch2_ros_adapter --output-on-failure -E test_tag_ch2_c4_3_c2_a_first_slot_gate_patch` | 22/22 PASS | `SYNTHETIC_TEST` |
| T4 Manifest | `runtime_guards.py validate-manifest` | PASS | `STATIC_REVIEW` |
| T4 完整无仿真 Preflight | `capture_e2_runner.py → run_e2_experiment.sh --preflight → run_e1_online.sh` | PASS，E2/E1/outer=0 | `REAL_ROS_VERIFIED`（无仿真，仅身份/入口预检） |

三通道 DDS 测试实际生成并验证：

- `velocity_upstream.jsonl`：`linear_x=0.40`
- `velocity_collision_input.jsonl`：`linear_x=0.30`
- `velocity_collision_output.jsonl`：`linear_x=0.10`
- 三者均为 `geometry_msgs/msg/Twist`，`header_stamp_ns=null`，
  `time_basis=receive_monotonic_ns`，Run/Episode 身份一致。

隔离 adapter CTest 中两个 `first_slot_gate` 历史测试依赖仓库外的旧 Problem 证据，
在本次独立工作区中明确失败并未纳入本阶段受影响测试通过数；未修改其预期或伪造输入。

## 4. 新部署与 Preflight 身份

- 算法源码提交：`253ad936a201a08b57b800ecb4915ea9ca0dbd2b`
- Explorer：`87e32da84764c55a178aee89950564b0849d0463`
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- 部署目录（仓库外）：`/home/robot/TAG_CH2_E2_NAV_OBSERVER_VELOCITY_CHAIN_OFFLINE_FIX_R2/install`
- Manifest（仓库外）：`/home/robot/TAG_CH2_E2_NAV_OBSERVER_VELOCITY_CHAIN_OFFLINE_FIX_R2/deployment_manifest.json`
- Manifest SHA-256：`d36c85aa7f1d7de5f0debdc9e8d1441e22959556630c81c3b2f73c4e47a21158`
- Preflight 证据：`/home/robot/TAG_CH2_E2_NAV_OBSERVER_VELOCITY_CHAIN_OFFLINE_FIX_R2/preflight_parent4/run/`
- Preflight：`preflight=PASS`、`runtime_started=false`、Explorer Start/Action=0。

实际安装产物 SHA-256 已写入 Manifest；二进制嵌入 revision 和算法/Explorer 身份均由
`runtime_guards.py validate-manifest` 核验通过。

## 5. 交付自审

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式入口、Observer、Bookstore 配置、测试和运行指南均已纳入算法仓库 Git；Docker、ROS
Jazzy、构建目录和大型日志保留在仓库外并记录了镜像、部署目录、Manifest 和复现命令。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`

本阶段没有真实动态速度流或导航行为证据；`DYNAMIC_VELOCITY_FLOW_NOT_YET_VERIFIED`、
真实导航与非零速度仍保持未验证。不得据此自动进入有界导航诊断。

