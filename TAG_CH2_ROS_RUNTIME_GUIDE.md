# TAG_CH2 真实 ROS 运行指南

策略标记：`TAG_CH2_ROS_RUNTIME_POLICY_V2`

## 0. V2强制运行门禁（G0—G8）

本章是本仓库唯一有效的真实ROS运行策略；原第1—6章保留历史成功配置、入口、故障经验和证据位置。用户当前任务合同决定授权、次数和科研资格；历史成功不自动授予运行或重试权限。纯诊断性探索的自主修复不得扩展为正式科研episode补跑权限。Start送达不明、Action状态不明或清理未确认时禁止重启。

### G0：历史基准与配置对照

开始前完整读取本指南、双仓AGENTS.md、适用入口和任务合同。优先复用已核实的E2/C4成功环境，检查原始配置和证据；缺失项标记`HISTORICAL_RUNTIME_CONFIG_PARTIAL`。生成`runtime_environment_comparison.json`（或等价记录），逐项记录历史值、本次实际值、一致性和差异理由：镜像及实际ID、runc/bridge、1GiB shm、ROS_LOCALHOST_ONLY、ROS_DOMAIN_ID、DISPLAY/Xauthority/X11 socket、LIBGL/NVIDIA/QT环境、GPU请求、工作空间、world/机器人参数。不得把历史值冒充当前值。

### G1：图形与Docker预检

在真实登录桌面确认DISPLAY、Xauthority、X11/Xwayland socket；用同用户`xdpyinfo`或现有显示探针验证连接，不能仅检查变量或文件存在。运行容器与编译容器分离；运行容器必须核对镜像ID、HostConfig、bridge、1GiB shm、只读Xauthority挂载、环境和用户。显示失败标记`BLOCKED_X11_ACCESS`，不得启动Gazebo、消耗Benchmark次数或执行全局`xhost +`。不得打印cookie、上传认证文件、擅自特权或改GPU驱动。

### G2：ROS与部署身份

每个独立Shell先`set +u`后source `/opt/ros/jazzy/setup.bash`、Benchmark overlay和当前部署overlay，再核对`ros2 pkg prefix`。冻结两仓完整40位SHA，核对安装Launch/YAML、node library、可执行文件、Manifest、实际进程和参数；Explorer revision不能只看wrapper。纯文档HEAD变化不得冒充部署源码revision。Ours任务必须回读`tag_ch2_baseline_fallback_enabled=true`及合同预算。

### G3：Benchmark启动

优先使用已验证的`/opt/benchmark_ws/launch.sh bookstore`及原启动顺序；每次独立尝试使用唯一run identity、独立目录和专用运行容器，启动前确认无残留Gazebo/Nav2/SLAM/Explorer/记录器/时钟源。禁止为规避显示错误擅自切换`server-only`、`QT_QPA_PLATFORM=offscreen`、`--headless-rendering`、禁用传感器、改world/URDF/SDF、替换gpu_lidar或重建镜像；只有任务合同明确授权才可评估。

### G4：稳定readiness

用生产readiness程序在同一单调墙钟deadline内检查进程组、机器人、`/clock`持续推进、实际LaserScan新鲜非空、SLAM ACTIVE和OccupancyGrid、map/odom/base TF、Planner/Controller/BT Navigator ACTIVE、global/local/raw Costmap新鲜非空、ComputePathToPose/NavigateToPose服务及唯一性。首次PASS后至少10秒稳定复查；失效记`READINESS_PASS_BUT_UNSTABLE`，不得覆盖原件。单次生命周期ACTIVE不等于就绪，不得静默吞stderr。

### G5：Explorer与记录器

稳定环境后以`autostart=false`启动唯一Explorer及算法节点，核对实际进程嵌入revision、要求revision、构建revision、参数、Control服务和记录器写入状态。保存G0—G5最小门禁记录、运行身份、预算和readiness原件。

### G6：Start授权

仅在G0—G5全部适用门禁通过且当前任务明确授权时发送一次Start。分别记录未发送、确认送达、拒绝和送达不明；送达不明禁止重发。实际Start、Action和科研episode次数必须按合同计数，不能用预检或合成结果替代。

### G7：运行监测

以`/clock`相对Start计时，并以独立单调墙钟保护。执行任务资源上限，区分正常完成、恢复耗尽、资源/时间耗尽、安全阻断和外部停止；不得把失败解释为完成，不得因结果不理想补采正式episode。

### G8：停止、清理与恢复

先应用层Stop，确认会话IDLE、已知Planner/Navigate Action终态和Oracle清理；再按本次PGID/PID/start_ticks终止Explorer、算法、记录器和Benchmark，核对进程消失、记录器关闭、容器删除和无冲突发布源。禁止全局`pkill`、`killall`、`docker prune`或删除共享DDS资源。异常容器不得继续新episode；清理未确认不得重试。

### 故障顺序、证据与自主重试

先定位首个未通过门禁，只修复一个有因果依据的环节并复查；连续两次相同系统性失败且无新依据时停止机械重试，请求用户恢复已验证桌面。诊断性探索仅在Start未送达、Action状态明确且完整清理后可按合同自主复测；正式科研episode、送达不明、Action不明、清理失败不适用。每次记录预检、容器、Benchmark、Start、episode、查询的独立计数、命令、源码/部署SHA、readiness、失败原因和清理证据。证据可上传独立私有仓库但须脱敏；Xauthority/cookie/凭据不入库。未知项保持`NOT_VERIFIED`。

策略版本：`TAG_CH2_ROS_RUNTIME_POLICY_V2`

本指南固化 TAG_CH2 已有真实 Docker、ROS 2、Gazebo、Nav2 与 Explorer 的可核查运行经验。它不是新的运行授权；任何真实环境启动、Explorer Start、导航/规划 Action、恢复重试和正式科研 episode 均须由当前任务合同明确授权。

## 1. 已验证入口及适用范围

Bookstore 单 episode 固定 Problem 采集的当前权威入口为：

- canonical launcher：`scripts/c4/run_c4_3_single_episode_capture.sh`
- production runner：`scripts/c3/run_c4_1_c1_real_capture.py`
- Stop 后离线验证：`scripts/c4/verify_single_episode_capture.py`
- 固定采集配置：`TAG_CH2_C4_3_PILOT_CAPTURE_CONFIGURATION_V3.json`

RUN-3 Attempt 02 的实际调用来自版本化 launcher 与运行时参数，容器 `Config.Cmd` 保存了展开后的 runner 命令；外层 host shell 命令由阶段证据记录。因此完整正式调用属于 `RECONSTRUCTED_FROM_VERSIONED_LAUNCHER`，不是 `ORIGINAL_LOG`：

```bash
bash scripts/c4/run_c4_3_single_episode_capture.sh \
  --real-execution-authorized \
  --output /home/robot/TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_20261126_EP01_RUN3_ATTEMPT_02_200650 \
  --episode-id c4-3-single-episode-ep01-run3-attempt02 \
  --run-id 43002
```

无仿真预检使用同一入口，不消耗正式科研 episode，但仍须遵守当前任务允许的预检次数：

```bash
bash scripts/c4/run_c4_3_single_episode_capture.sh \
  --preflight \
  --output <new-absolute-output-directory>
```

正式模式必须显式传入 `--real-execution-authorized`，且该参数本身不能替代用户授权。不得为绕过入口门禁而手写第二套 Docker 命令。

该入口只作为 Bookstore 固定 Problem 单 episode 采集的成功基准。C2/C3 受控参考环境恢复、参考查询以及未来 E 阶段在线实验，应复用各自已验证入口和合同，不强制套用本脚本，也不得另建第二套 Action 生命周期。

## 2. 成功 Docker 环境与部署身份

权威成功基准：`TAG_CH2-C4-3-SINGLE-EPISODE-CAPTURE-RUN-3` Attempt 02。

| 项目 | 实际值或证据边界 |
|---|---|
| runtime algorithm SHA | `79e7192fd2814a503a013712c88b20d9431eafdc` |
| evidence delivery SHA | `99be6ceef800933e7e9ecb8b74b7417925deb106` |
| image | `autonomous-exploration-benchmark:jazzy-harmonic` |
| image ID | `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| ROS | `jazzy` |
| Docker runtime | `runc` |
| network | `bridge` |
| shared memory | `1 GiB` (`1073741824` bytes) |
| `ROS_LOCALHOST_ONLY` | `0` |
| `ROS_DOMAIN_ID` | `215`（该次运行值；未来是否复用仍由具体入口决定） |
| display | `DISPLAY=:0` |
| Xauthority | host `/run/user/1000/gdm/Xauthority` → container `/tmp/c1_xauth:ro`; `XAUTHORITY=/tmp/c1_xauth` |
| X11 socket | host `/tmp/.X11-unix` → container `/tmp/.X11-unix:rw` |
| graphics env | `NVIDIA_DRIVER_CAPABILITIES=all`, `LIBGL_ALWAYS_SOFTWARE=0`, `QT_X11_NO_MITSHM=1` |
| `QT_QPA_PLATFORM` | 不在保存的 Docker `Config.Env` 中；进程级有效值没有独立快照，`NOT_VERIFIED` |
| GPU acceleration | 容器使用 `runc`，`Devices=[]`、`DeviceRequests=null`；环境变量存在不能证明 GPU 加速，`NOT_VERIFIED` |
| container user | Docker `Config.User` 为空；没有进程内 UID/GID 原始记录，实际用户身份 `NOT_VERIFIED` |

通信边界为 Docker `bridge` 而非 host network；`ROS_LOCALHOST_ONLY=0` 表示 DDS 不限于容器 loopback。保存证据能够确认同一受控容器内的 ROS 图和 `ROS_DOMAIN_ID=215`，但不能独立证明当时 bridge 网络上绝无其他外部 DDS participant；未来运行仍须核对唯一 Explorer 实例和任务规定的隔离条件。

成功运行的固定挂载：

```text
/home/robot/tag_ch2_ws
  -> /workspace/tag_ch2_ws:ro

/home/robot/TAG_CH2_FRONTIER_FROZEN_SOURCE_37db975e
  -> /workspace/frontier_exploration_ros2:ro

/home/robot/TAG_CH2_C4_3_C2_A_SOURCE_GATE_DEPLOYMENT_MmOL
  -> /evidence:ro

/home/robot/TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_20261126_EP01_RUN3_ATTEMPT_02_200650
  -> /episode:rw
```

部署身份必须区分：

- Explorer 开发仓库当时 HEAD：`b56ffa855ab2cfe9ee8143a038672900cb43c3bc`
- 冻结源码及嵌入部署 revision：`37db975e0ec26cba504a194b0d5dad2a22d6d012`
- `frontier_explorer` SHA-256：`10dd0725df160bcb58cf8adfb5ad3f18d413f37a4a8c3d013e69a2124ccda3c4`
- `libfrontier_exploration_ros2_node.so` SHA-256：`60c8129c194b061f5b25c01f9ce641b6b5634f5a7f20cf666be2abe5838b34a6`
- `frontier_exploration_ctl` SHA-256：`4188bb2ee1bdef68700c1297c67cc536f78864b767df28b00ab27a7bae468ae0`
- `tag_ch2_fixed_problem_exporter` SHA-256：`957142c9daffc70721813408180259bc0cce5d81761c5aef4d3f2879c0ae7fd1`
- installed `frontier_explorer.launch.py` SHA-256：`4ef20b6fa28fe753630d7cf507c72d689ea6c70e999f0450d3ce99d18adc554e`
- installed `tag_ch2_fixed_problem_exporter.launch.py` SHA-256：`53727974a7370b86ba8054729c83e38cec79a3f8c99a5c0bd7095a83dbf2e29a`
- Explorer parameters SHA-256：`d79fbd5538737ae46e1a640389b03a4ed8b2d8396bb5e6fdf9a43b66c3651b30`

容器内只设置项目级 Git 信任，不得改成全局通配：

```text
GIT_CONFIG_COUNT=2
GIT_CONFIG_KEY_0=safe.directory
GIT_CONFIG_VALUE_0=/workspace/tag_ch2_ws
GIT_CONFIG_KEY_1=safe.directory
GIT_CONFIG_VALUE_1=/workspace/frontier_exploration_ros2
```

宿主机源码变更不代表部署发生变化；真实任务必须同时核对源码身份、冻结 checkout、安装二进制/库和实际进程命令。

## 3. Shell 初始化与实际启动顺序

已验证的容器 Shell 初始化为：

```bash
set -eo pipefail
set +u
source /opt/ros/jazzy/setup.bash
source /evidence/deployment_ws/install/setup.bash
export PYTHONPATH="/workspace/tag_ch2_ws/scripts/c2:/workspace/tag_ch2_ws/scripts/c3:/workspace/tag_ch2_ws/scripts/c4:/workspace/tag_ch2_ws/scripts/verification:${PYTHONPATH:-}"
```

ROS setup 期间不得启用 `set -u`；如后续需要恢复 nounset，只能在 setup 和依赖环境初始化完成后显式恢复并重新验证。

运行顺序：

1. 核对镜像 ID、冻结源码、部署 manifest、二进制/库和参数身份。
2. 运行同一生产入口的无仿真 preflight；确认 `process_start_count=0`。
3. 启动 Benchmark/Gazebo。
4. 等待 SLAM、Planner、Controller 和 BT Navigator lifecycle ACTIVE。
5. 确认 `/clock` 近期持续推进，OccupancyGrid、raw/global/local Costmap 非空，三段 TF 可用，NavigateToPose server ready。
6. 执行稳定性复查，不能用一次旧消息代替当前就绪。
7. 以 `autostart=false` 启动唯一 Explorer，核对进程和 control service。
8. 由生产读取路径核对 Explorer 实际参数和来源 revision。
9. 启动 Exporter，等待正式候选订阅建立。
10. 通过正式 Trigger 开启采集窗口；环境准备时间不得计入窗口。
11. 仅在当前授权下发送一次 Explorer Start。
12. 按采样合同的时间、导出和目标数量限制停止。
13. Stop Explorer，确认已知 Action 终态与无活动目标，终止受控进程并删除容器。
14. 环境完全停止后逐 Problem 运行严格 C1 loader/validator，再按原始发布顺序执行案例范围判断。

RUN-3 Attempt 02 实际验证了完整 readiness、一个 Explorer Start、3 个 Explorer NavigateToPose 目标、3 个 Problem 导出、Stop PASS、无非终态目标、进程及容器清理。当前源码具备 preflight、参数/来源检查、显式采集窗口和后处理验证，但以下边界仍未充分在线证明或自动完成：

- preflight 与正式入口全部参数的独立一致性证明；
- 地图及 Costmap 输入的完整新鲜度和严格同源证明；
- 自动验证器独立授予最终科研案例资格。

这些边界不得在普通运行指南维护任务中顺带修改。

## 4. 历史故障与已验证处理

| failure signature | 历史任务 | 实际诊断 | 已验证恢复/处理 | 适用边界 | 证据 |
|---|---|---|---|---|---|
| `AMENT_TRACE_SETUP_FILES` 在 nounset 下未定义 | SINGLE-EPISODE 初次运行 | ROS setup 与 `set -u` 不兼容 | setup 前 `set +u`，采用本指南初始化 | Shell 初始化 | 初次失败报告、版本化 launcher |
| Explorer revision=`UNKNOWN` | SOURCE-IDENTITY closeout | 构建源码通过缺少 `.git` 的路径提供，嵌入身份不可验证 | 使用真实 Git checkout/冻结副本，核对 checkout、node library 与部署摘要 | 来源身份 | NP3 诊断与后续 preflight |
| 容器内 `git rev-parse` 空/失败 | RUN-1 / runtime preflight | 挂载路径、`.git` 或 safe.directory 不满足 | 检查 stderr、真实挂载与 `.git`，只设项目级 safe.directory | Git 身份 | RUNTIME-PREFLIGHT |
| executable 本身不呈现 revision | RUN-1 | revision 位于 node library/部署身份而非 wrapper 可执行文件 | 核对 `libfrontier_exploration_ros2_node.so` 和部署摘要，不盲目重建 | Explorer 部署 | RUNTIME-PREFLIGHT、RUN-3 preflight |
| Gazebo GUI/显示异常或 required process shutdown | EXPLORER-READINESS-RECOVERY | 历史日志出现 GUI segmentation fault；并非所有图形告警都等于崩溃 | 继承已验证 X11、Xauthority、bridge 和图形环境；以实际进程/日志判断 | Bookstore 环境 | readiness recovery 原始 benchmark log |
| Explorer CLI 节点发现/参数读取异常 | FIRST-SLOT 系列 | 独立 CLI 路径在运行图中不稳定 | 复用生产 runner 的进程内 ROS 参数读取与身份核查 | 参数核验 | 生产 runner 与 RUN-3 配置验证 |
| Exporter 启动后提前结束 | EXPORTER-RECOVERY | 准备时间被旧流程计入采集窗口 | 显式 Trigger 开启窗口，窗口从 Trigger 后计时 | C1 采集 | engineering episode、RUN-3 |
| `CLOCK_NOT_ADVANCING` 假阴性 | RUN-2 | 低频 readiness 观测间隔略超旧窗口，虽有持续 clock 回调仍判失败 | 在每次 `/clock` 回调记录最后正向推进 steady 时间；首次、重复和回退不伪造新鲜度 | readiness | RUN-3 T1 与 Attempt 02 |
| Nav2 lifecycle readiness timeout | RUN-3 Attempt 01 | `ROS_LOCALHOST_ONLY=1` 时 lifecycle change_state 超时；因果未被单独证明 | 恢复成功基准 `ROS_LOCALHOST_ONLY=0` 后 Attempt 02 完整就绪 | 当前 Bookstore 基准；不得宣称 1 必然失败 | Attempt 01/02 原始 readiness 与 benchmark log |
| 实时严格 C1 验证阻塞采集 | SIMPLIFIED AMENDMENT 1 | 文件复验位于实时窗口会干扰采集 | 实时只保存原始证据，Stop 与安全清理后严格复验 | 单 episode 采集 | RUN-3 3 个 strict C1 Problem |
| 容器路径 `/episode/attempt/...` 在宿主机不可直接读取 | RUN-3 | 原始事件保存容器绝对路径 | verifier 仅映射已知 `/episode/attempt` 到本次 host attempt root，并拒绝越界 | 离线验证 | post-cleanup verifier 与 RUN-3 结果 |
| formal run_id 重复 | EP02 初次 remaining-episode 运行 | `43002` 已由 EP01 使用，却再次用于 EP02；重复身份在 Start 后才被人工发现 | canonical launcher 在 Docker 创建前调用 `scripts/c4/check_and_reserve_run_identity.py`，读取历史目录和持久登记；历史/已登记 ID 拒绝，新 ID 原子保留，失败尝试也不释放 | 所有正式单 episode 入口 | EP02 初次/重试证据、恢复任务专项测试 |

没有充分证据的情况应写为“相关恢复后成功”或 `ROOT_CAUSE_NOT_DETERMINED`，不得将时间相关性升级为必然因果。

## 5. 有界恢复与安全清理

每次报告必须分别计数：

```text
PREFLIGHT_CONTAINER_START_COUNT
FORMAL_CONTAINER_START_ATTEMPT_COUNT
BENCHMARK_START_COUNT
EXPLORER_START_REQUEST_COUNT
FORMAL_EXPLORATION_EPISODE_COUNT
REFERENCE_QUERY_SUBMISSION_COUNT
```

RUN-3 的任务特定示例为：环境正式启动尝试上限 3、Start 前恢复重试上限 2、Explorer Start 上限 1、Start 后重试 0。该数字仅说明已验证的一次授权模式，不是未来默认预算。

只有全部满足时，才可在当前任务授权范围内进行基础设施恢复重试：

- 上一次确定没有发送 Explorer Start，也没有无法确认送达的请求；
- 受控 ROS 进程和容器已经安全清理；
- 已读取本次实际失败证据并形成具体诊断；
- 已采取针对性措施，或有证据支持瞬时故障；
- 累计次数未超过当前任务合同。

发送 Start 或不能排除送达后，不得自动重启环境。不得因候选 M、Problem 数量、风险或参考代价结果不理想而补采。

清理至少核对：Explorer/Exporter/Benchmark 的终态或有界信号退出、已知 Action 无非终态目标、`docker rm` 实际返回码、Docker 服务可用、删除后目标容器不存在。Benchmark 由 runner 有界 SIGINT 结束时返回 130 可以是预期结果，但必须结合清理记录判断，不能无条件接受所有非零退出码。

## 6. 证据边界与维护

RUN-3 Attempt 02 实际取得 3 个严格 C1-valid Problem，M 依次为 1、5、7；均不满足该任务 `2 <= M <= 4`，因此：

```text
SELECTED_CASE_COUNT = 0
SOURCE_MAP_ASSOCIATION = NOT_VERIFIED
REFERENCE_QUERY_SUBMISSION_COUNT = 0
REFERENCE_QUALIFICATION = NOT_RUN
DATASET_ADMISSION = NOT_GRANTED
```

本指南不授予数据资格，也不把成功启动等同于论文方法有效。只有以下事实发生变化时按证据更新：已验证成功环境变化、重要故障取得新诊断、正式入口变化，或旧恢复方法被真实证据否定。普通开发任务无需重复整理全部历史。

权威证据目录：

```text
/home/robot/TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_20261126_EP01_RUN3_ATTEMPT_02_200650
```

关键原件包括 `container_state.json`、`attempt/runtime/environment_ready.json`、`explorer_identity.json`、`effective_capture_configuration_validation.json`、`candidate_and_goal_summary.json`、`real_execution_summary.json`、`process_cleanup.json`、`container_cleanup_status.json` 和 `post_cleanup_verification.json`。原件保留仓库外；指南只保存经核对的最小事实。
