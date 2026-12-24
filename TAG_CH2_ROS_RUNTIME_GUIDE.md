# TAG_CH2 真实 ROS 运行指南

策略标记：`TAG_CH2_ROS_RUNTIME_POLICY_V2`

## 0.0 V2门禁摘要（G0—G8）

### 0.0.1 生产生命周期准入（强制）

TAG_CH2正式ROS运行的Nav2生命周期准入统一采用Persistent GetState机制。E1/E2生产入口默认使用`persistent`，正式Bookstore、Corridor及其它真实探索实验禁止使用反复启动`ros2 lifecycle get`的CLI方式作为生命周期准入依据。生产入口显式选择CLI必须在Gazebo启动前拒绝并输出`CLI_LIFECYCLE_GATE_FORBIDDEN_IN_PRODUCTION`；Persistent失败不得回退CLI、拼接历史ACTIVE响应或放宽Readiness条件。CLI仅可用于离线诊断和低层断言回归，不产生Explorer Start授权。

历史依据（特定实验条件，不代表任何环境下必然结果）：CLI共68次查询，其中16次取得ACTIVE、52次TIMEOUT；Persistent共198次查询，198次取得ACTIVE；既有Bookstore Readiness重复验证通过。Persistent生产组件已经实现，本规则不要求重复开发。

本章是本仓库唯一有效的真实ROS运行策略；原第1—6章保留历史成功配置、入口、故障经验和证据位置。用户当前任务合同决定授权、次数和科研资格；历史成功不自动授予运行或重试权限。纯诊断性探索的自主修复不得扩展为正式科研episode补跑权限。Start送达不明、Action状态不明或清理未确认时禁止重启。

### G0：历史基准与配置对照

开始前完整读取本指南、双仓AGENTS.md、适用入口和任务合同。优先复用已核实的E2/C4成功环境，检查原始配置和证据；缺失项标记`HISTORICAL_RUNTIME_CONFIG_PARTIAL`。生成`runtime_environment_comparison.json`（或等价记录），逐项记录历史值、本次实际值、一致性和差异理由：镜像及实际ID、runc/bridge、1GiB shm、ROS_LOCALHOST_ONLY、ROS_DOMAIN_ID、DISPLAY/Xauthority/X11 socket、LIBGL/NVIDIA/QT环境、GPU请求、工作空间、world/机器人参数。不得把历史值冒充当前值。

### G1：图形与Docker预检

在真实登录桌面确认DISPLAY、Xauthority、X11/Xwayland socket；用同用户`xdpyinfo`或现有显示探针验证连接，不能仅检查变量或文件存在。运行容器与编译容器分离；运行容器必须核对镜像ID、HostConfig、bridge、1GiB shm、只读Xauthority挂载、环境和用户。显示失败标记`BLOCKED_X11_ACCESS`，不得启动Gazebo、消耗Benchmark次数或执行全局`xhost +`。不得打印cookie、上传认证文件、擅自特权或改GPU驱动。

### G2：ROS与部署身份

每个独立Shell先`set +u`后source `/opt/ros/jazzy/setup.bash`、Benchmark overlay和当前部署overlay，再核对`ros2 pkg prefix`。冻结两仓完整40位SHA，核对安装Launch/YAML、node library、可执行文件、Manifest、实际进程和参数；Explorer revision不能只看wrapper。纯文档HEAD变化不得冒充部署源码revision。按实际策略核对回退开关与预算。旧 TWO_STAGE_OURS_ONLINE 和 HEURISTIC_DP_ONLINE 使用 `tag_ch2_baseline_fallback_enabled=true`。V6 FULL_PLANCOST 使用 `tag_ch2_baseline_fallback_enabled=false`，禁用旧决策路径。ORIGINAL_MRTSP 遵循原生合同。详见[方法与版本](TAG_CH2_V6_METHOD_AND_EXPERIMENTS.md)。

### G3：Benchmark启动

优先使用已验证的`/opt/benchmark_ws/launch.sh bookstore`及原启动顺序；每次独立尝试使用唯一run identity、独立目录和专用运行容器，启动前确认无残留Gazebo/Nav2/SLAM/Explorer/记录器/时钟源。禁止为规避显示错误擅自切换`server-only`、`QT_QPA_PLATFORM=offscreen`、`--headless-rendering`、禁用传感器、改world/URDF/SDF、替换gpu_lidar或重建镜像；只有任务合同明确授权才可评估。

### G4：稳定readiness

用生产readiness程序在同一单调墙钟deadline内检查进程组、机器人、`/clock`持续推进、实际LaserScan新鲜非空、SLAM ACTIVE和OccupancyGrid、map/odom/base TF、Planner/Controller/BT Navigator ACTIVE、global/local/raw Costmap新鲜非空、ComputePathToPose/NavigateToPose服务及唯一性。首次PASS后至少10秒稳定复查；失效记`READINESS_PASS_BUT_UNSTABLE`，不得覆盖原件。单次生命周期ACTIVE不等于就绪，不得静默吞stderr。

### G5：Explorer与记录器

稳定环境后以`autostart=false`启动唯一Explorer及算法节点，核对实际进程嵌入revision、要求revision、构建revision、参数、Control服务和记录器写入状态。保存G0—G5最小门禁记录、运行身份、预算和readiness原件。

### G6：Start授权

仅在G0—G5全部适用门禁通过且当前任务明确授权时发送一次Start。分别记录未发送、确认送达、拒绝和送达不明；送达不明禁止重发。实际Start、Action和科研episode次数必须按合同计数，不能用预检或合成结果替代。

E1正式入口在发送 `control_request START` 前必须调用
`scripts/e1/prestart_parameter_gate.py`。该门禁从运行中的正式 ROS 参数服务读取
`/frontier_explorer`，并在 Heuristic 模式同时读取
`/tag_ch2_online_decision_node`；它逐项核对类型、值、节点身份、当前 Run ID、源码
revision 和算法模式。结果写入 `prestart_parameter_readback.json`，并由同一宿主机单调
时钟写入 `prestart_start_gate_audit.json`。只有 `readback_completed_monotonic_ns <
start_attempted_monotonic_ns` 且全部项目 PASS 时才允许唯一 Start；缺失、类型错误、值不符、
服务超时、节点身份错误或旧证据均阻止 Start，并进入原有清理路径。Original 模式不要求
TAG_CH2 在线节点，记为 `NOT_APPLICABLE`；Preflight 不要求运行参数回读，Readiness-only
在已启动节点上执行回读但永不发送 Start。

### G7：运行监测

以`/clock`相对Start计时，并以独立单调墙钟保护。执行任务资源上限，区分正常完成、恢复耗尽、资源/时间耗尽、安全阻断和外部停止；不得把失败解释为完成，不得因结果不理想补采正式episode。

### G8：停止、清理与恢复

先应用层Stop，确认会话IDLE、已知Planner/Navigate Action终态和Oracle清理；再按本次PGID/PID/start_ticks终止Explorer、算法、记录器和Benchmark，核对进程消失、记录器关闭、容器删除和无冲突发布源。禁止全局`pkill`、`killall`、`docker prune`或删除共享DDS资源。异常容器不得继续新episode；清理未确认不得重试。

### 故障顺序、证据与自主重试

先定位首个未通过门禁，只修复一个有因果依据的环节并复查；连续两次相同系统性失败且无新依据时停止机械重试，请求用户恢复已验证桌面。诊断性探索仅在Start未送达、Action状态明确且完整清理后可按合同自主复测；正式科研episode、送达不明、Action不明、清理失败不适用。每次记录预检、容器、Benchmark、Start、episode、查询的独立计数、命令、源码/部署SHA、readiness、失败原因和清理证据。证据可上传独立私有仓库但须脱敏；Xauthority/cookie/凭据不入库。未知项保持`NOT_VERIFIED`。

## 0.1 适用范围、授权与执行顺序

适用于真实Docker、ROS 2 Jazzy、Gazebo Harmonic、Bookstore、SLAM、Nav2、Explorer、规划查询和导航。执行顺序固定为：确认合同与冻结身份；G0—G2无仿真预检；G3独立Bookstore；G4传感器与稳定readiness；G5唯一Explorer和算法/记录器；G6授权Start；G7持续监测；G8应用层Stop、Action闭合和容器清理。任一必需门禁失败不得进入下游。用户合同决定授权和次数，本指南决定安全门禁，技术契约决定算法与资格。

## 0.2 历史成功基准与本次配置对照（G0）

优先读取E2 `PRACTICAL-ONLINE-FALLBACK-CONTINUE-1` attempt_01/03原件；其次读取E2 `OURS-FULL-EXPLORATION` attempt_02、E1受控运行和C4 RUN-3 Attempt 02。若只找到报告而没有Docker原始配置，标记`HISTORICAL_RUNTIME_CONFIG_PARTIAL`。C4环境只作为Docker/图形/ROS初始化基准，不复用旧算法和采集合同。

| 项目 | 历史C4成功值 | 本次强制核查 |
|---|---|---|
| 镜像 | `autonomous-exploration-benchmark:jazzy-harmonic` | 检查实际镜像ID，不能只看tag |
| 镜像ID | `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` | 不同值须在启动前说明并获得授权 |
| runtime/network | `runc` / `bridge` | 不擅自改host network或privileged |
| shm | 1 GiB | 运行容器不得沿用编译容器64 MiB默认值 |
| ROS_LOCALHOST_ONLY | 0 | 所有运行节点一致 |
| ROS_DOMAIN_ID | 历史215 | 使用当前无冲突隔离域，不机械照抄 |
| DISPLAY | 历史`:0` | 读取当前真实桌面会话 |
| Xauthority | 历史`/run/user/1000/gdm/Xauthority`映射`/tmp/c1_xauth:ro` | 实际认证文件可读且只读挂载 |
| X11 socket | `/tmp/.X11-unix:rw` | 对应当前display且探针成功 |
| LIBGL_ALWAYS_SOFTWARE | 0 | 禁止盲目改1 |
| NVIDIA_DRIVER_CAPABILITIES | all | 保持历史值但不得声称GPU已验证 |
| QT_X11_NO_MITSHM | 1 | 保持成功配置 |
| QT_QPA_PLATFORM | 未独立验证 | 禁止擅自设置offscreen/minimal |
| GPU DeviceRequests | 历史为空 | 不擅自加入GPU设备或改渲染引擎 |
| workspace | Jazzy、Benchmark、当前部署 | 现场source并核对包前缀 |
| world/robot | 原Bookstore及原机器人 | 不改传感器、SLAM/Nav2参数掩盖故障 |

动态桌面值、run identity、证据目录和冻结SHA属于预期差异。未知值写`NOT_VERIFIED`，配置差异必须在Gazebo启动前写入`runtime_environment_comparison.json`或等价记录。

## 0.3 图形与Docker强制预检（G1）

在真实登录的Ubuntu桌面核对当前用户、DISPLAY、Xauthority和X11/Xwayland socket。非交互Shell的空变量不能替代桌面实际值；不得猜测认证文件或输出cookie。宿主机和拟运行容器内均须以实际运行用户执行`xdpyinfo`或等价显示探针；有现成工具时记录`glxinfo -B`。只验证变量非空、文件存在或socket存在不算通过。失败标记`BLOCKED_X11_ACCESS`，先修复合法认证挂载，不启动Gazebo且不计Benchmark次数。

运行容器使用已验证镜像、bridge、1GiB shm、X11 socket和只读Xauthority；保存`docker inspect`中的Image、HostConfig、Mounts、Env、Cmd和运行用户。编译容器可以无GUI并持续复用，仿真运行容器必须独立新建。禁止全局`xhost +`、上传Xauthority、安装/切换GPU驱动、增加特权或开放全部设备。

## 0.4 ROS与部署预检（G2）

每个独立Shell执行并核查实际路径：

```bash
set -eo pipefail
set +u
source /opt/ros/jazzy/setup.bash
source /opt/benchmark_ws/install/setup.bash
source "$CURRENT_DEPLOYMENT_INSTALL/setup.bash"
ros2 pkg prefix bme_ros2_navigation
ros2 pkg prefix frontier_exploration_ros2
ros2 pkg prefix tag_ch2_ros_adapter
```

冻结双仓完整40位SHA，使用必要的构建revision override；验证实际node library、可执行文件、安装Launch/YAML、Deployment Manifest、进程命令和参数。报告提交SHA与运行构建SHA分开；纯文档提交不得改写部署身份。

## 0.5 Benchmark启动与稳定readiness（G3—G4）

优先使用`/opt/benchmark_ws/launch.sh bookstore`。每次独立尝试使用新专用运行容器、唯一身份、独立证据目录和无冲突通信域；异常容器不得继续新episode。禁止为绕过显示故障切换server-only、offscreen、minimal、`--headless-rendering`，禁止关闭gpu_lidar、改world/URDF/SDF或重建镜像，除非独立任务明确授权。

readiness使用统一180秒单调墙钟deadline，优先生产脚本`scripts/e1/e1_runtime_readiness.py`，检查：Gazebo/机器人进程存活；`/clock`持续正向推进；LaserScan新鲜非空且含有效测距；SLAM ACTIVE及OccupancyGrid；map→odom、odom→base、map→base TF；Planner/Controller/BT Navigator ACTIVE；global/local/raw Costmap新鲜非空；ComputePathToPose和NavigateToPose可用但不提交goal；无重复Explorer或旧运行伪数据。首次PASS后至少10秒稳定复查。后续失效记录`READINESS_PASS_BUT_UNSTABLE`，保留首次原件。

## 0.6 Explorer启动及Start门禁（G5—G6）

稳定后以`autostart=false`启动当前冻结算法和唯一Explorer。通过实际日志/接口核对Explorer完整嵌入revision、算法要求revision、build revision、参数、Control服务和记录器实际写入。Start前保存G0—G5状态、身份、参数、稳定复查、记录器和预算。仅在全部适用门禁通过且任务授权明确时发送Start一次；区分未发送、确认送达、拒绝和送达不明，送达不明禁止重发。

## 0.7 持续运行与停止（G7—G8）

以`/clock`相对Start计算仿真时间，独立单调墙钟作安全保护；执行资源上限，区分正常完成、恢复耗尽、期限/资源耗尽、安全阻断和外部停止。先应用层Stop，确认会话IDLE、Planner/Navigate Action终态和Oracle清理，再按本次PGID/PID/start_ticks终止节点与Benchmark。核对容器删除、进程消失、记录器关闭及无冲突发布源。禁止全局`pkill`、`killall`、`docker prune`或清除全局DDS共享内存。

## 0.8 故障恢复顺序与自主重试

| 故障 | 优先恢复 | 禁止行为 |
|---|---|---|
| display/xcb失败 | 回G1核对真实桌面、认证和socket | 反复启动、直接headless/offscreen、全局xhost |
| OpenGL/Gazebo段错误 | 保存日志、清理、对照成功图形配置 | 盲改驱动、渲染引擎或传感器 |
| `PackageNotFoundError` | 回G2 source Benchmark overlay并查pkg prefix | 重装ROS或误判算法源码 |
| 时钟有但无激光/地图 | 检查sensor、bridge、scan及SLAM链 | 关闭gpu_lidar或跳过门禁 |
| Nav2 active但readiness失败 | 查时钟、TF、传感器、地图、Costmap和Action | 只凭lifecycle日志认定就绪 |
| TF旧数据、重复实例、时钟回退、DDS锁 | 按所有权清理并使用独立容器/域 | 在异常容器堆叠运行或全局清理 |
| 短SHA/旧参数 | 核对构建revision、overlay和实际参数 | 放宽身份门禁 |

当前任务明确授权的诊断性探索，即使上一独立会话已确认Start，也只有在旧会话明确Stop、全部Action终态可信、Oracle和环境清理完成、证据已保存、存在新诊断/修复且预算剩余时才能新建独立复测。一般默认三次技术恢复不得覆盖任务明确的更大预算；也不得用换目录或任务号重置预算。正式科研episode不得因结果不佳补跑。连续两次相同系统性失败且无新依据时停止机械重试并请求最小桌面协助。

## 0.9 最小充分证据与维护

每次保存脱敏Docker配置、历史对照、G0—G8状态、图形探针、包前缀、完整节点日志、readiness及稳定复查、源码/构建/参数身份、Start/Action/Stop/清理记录、地图轨迹和决策trace。分别计数预检容器、运行容器、Benchmark、Explorer Start、诊断episode、正式科研episode及Action。日志/JSON/CSV优先进入授权的私有证据仓库，大型bag记录大小、SHA-256和远程附件位置。不得上传Xauthority、cookie、SSH私钥、凭据和无关系统信息；证据不足保持`NOT_VERIFIED`。

策略版本：`TAG_CH2_ROS_RUNTIME_POLICY_V2`

本指南固化 TAG_CH2 已有真实 Docker、ROS 2、Gazebo、Nav2 与 Explorer 的可核查运行经验。它不是新的运行授权；任何真实环境启动、Explorer Start、导航/规划 Action、恢复重试和正式科研 episode 均须由当前任务合同明确授权。

## 0.10 2026-12-03 成功 Readiness 配置补充（不覆盖历史值）

`TAG_CH2-E2-RUNNER-DIAGNOSTIC-SAFETY-READINESS-VERIFY` 的 RUN4 是一次已保存、仅完成环境 readiness 的成功配置：镜像
`autonomous-exploration-benchmark:jazzy-harmonic`（ID
`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`）、Jazzy、`runc`/`bridge`、1 GiB shm、
`ROS_LOCALHOST_ONLY=0`、`DISPLAY=:0`、只读 Xauthority、`QT_X11_NO_MITSHM=1`，当前隔离域为
`ROS_DOMAIN_ID=221`。历史成功运行的 `ROS_DOMAIN_ID=215` 仍保留为历史值；域号必须在每次启动前按 G0 实际核对，不能机械继承或把历史值冒充当前值。

该次运行使用 `/opt/benchmark_ws/launch.sh bookstore`，`autostart=false`，并确认 SLAM、Nav2 lifecycle、地图、Costmap、TF、
规划/导航服务和稳定 readiness 均通过；未发送 Explorer Start 或任何 Action。当前标准启动链仍为：G0/G1/G2 预检 → 独立
Bookstore Benchmark → 首次 readiness → 10 秒稳定 readiness → 唯一 Explorer（`autostart=false`）及算法节点 → 任务合同授权的
Start。运行容器与编译容器必须分离，禁止因 RViz/X11 问题切换 `offscreen`、`server-only` 或其他渲染模式；历史中出现的
`RViz` 退出码 `-11` 仅作为图形故障线索，必须按 G1 处理，不能据此修改仿真配置或放宽 readiness。

上述成功配置只证明该次 readiness 环境，不证明历史故障的唯一原因；
`HISTORICAL_STARTUP_ROOT_CAUSE=NOT_DETERMINED`。它不扩大 Explorer Start、规划 Action、正式 episode 或恢复重试授权。

## 0.11 2026-12-04 Bookstore 重复性验证成功配置与证据冻结

`TAG_CH2-E2-BOOKSTORE-READINESS-REPEATABILITY-VERIFY` 在冻结实现
`ed2f7a7fff64c92649508edd111963637ec99e08`、Explorer runtime revision
`7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1` 下完成 R01—R03 三次独立 readiness
运行。三次均使用镜像 `autonomous-exploration-benchmark:jazzy-harmonic`，镜像 ID
`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，
`runc`、`bridge`、1 GiB shm、`ROS_DOMAIN_ID=221`、`ROS_LOCALHOST_ONLY=0`、
`DISPLAY=:0`、只读 Xauthority、`QT_X11_NO_MITSHM=1` 和
`LIBGL_ALWAYS_SOFTWARE=0`。固定入口为
`capture_e2_runner.py → run_e2_experiment.sh → run_e1_online.sh`，显式使用
`--readiness-only --lifecycle-gate-mode persistent`；Explorer `autostart=false`，
三次均未发送 Start 或任何 Action。Persistent 合同为 INITIAL_WAIT=180 s、
FINAL_CONFIRMATION=30 s、单轮请求超时 3 s；首次 readiness 通过后必须等待 10 s
进行稳定复查。

受控镜像查询实际得到 `rmw_fastrtps_cpp`（`source /opt/ros/jazzy/setup.bash`
后调用 `rclpy.utilities.get_rmw_implementation_identifier()`，退出码 0）。这只
证明当前参考镜像的 RMW；历史 R01—R03 未保存容器内直接 RMW 查询，继续标记
`HISTORICAL_RMW_DIRECT_EVIDENCE=NOT_VERIFIED`，不得回填历史身份。

正式运行前的 Pilot checklist：确认 G0—G8、Domain 无冲突、无残留 DDS/Explorer/
Gazebo/Nav2、X11 与部署身份、输出目录所有权及 UID/GID/创建权限；确认实际 RMW
和 runtime fingerprint 会写入证据；确认 lifecycle summary/validation、两次
readiness、runner diagnostics、deployment manifest、runner exit status 和
docker cleanup verification 可读、可哈希并能远程回读。root-only 或不可读日志
不得仅凭历史 Manifest SHA 标记为已交付；发现权限问题时登记
`PILOT_PRESTART_EVIDENCE_PERMISSION_FIX_REQUIRED`，不得用 chmod 777 或启动新
Bookstore 掩盖缺口。已知 RViz exit code -11、Message Filter dropping message
及 EKF 更新率警告保留为 `KNOWN_RUNTIME_WARNINGS`，不等同于根因已解决。

本节是配置和证据规则冻结，不是新的运行授权；不改变 Explorer Start、Action、
正式 episode 或 Pilot 的授权边界。

## 0.12 2026-12-06 Observer速度链与生产运行经验

本节仅记录已由 `TAG_CH2-E2-NAV-STALL-OBSERVER-BOOKSTORE-READINESS-VERIFY`
实际证据确认的复用经验，不构成新的运行授权。

- 冻结运行源码 SHA、开发文档 HEAD、二进制嵌入 revision 和 Deployment Manifest
  必须分别记录；临时构建目录中的安装路径不能默认作为下一次运行身份。
- E2 单独配置检查或 E1 直接 Preflight 不能替代
  `capture_e2_runner → run_e2_experiment.sh → run_e1_online.sh` 完整生产调用链证据。
- Capture 的 `evidence-root` 执行前必须不存在，父目录可以存在；预先创建目标根目录
  会使入口失败，失败应保留并计数，不能用新的 run ID 掩盖。
- `ros2 node info` 与 `ros2 topic info -v` 应在节点仍运行时采集。节点停止后的空输出
  不能解释为运行期间没有该节点；ROS 图端点只能证明静态通信关系，不能证明动态消息流。
- 当前 Bookstore 的 `/cmd_vel_nav`、`/cmd_vel_smoothed`、`/cmd_vel` 三个速度通道
  均为 `geometry_msgs/msg/Twist`。无 Header 的消息使用接收单调时间，不能伪造 Header
  时间戳；三个角色共享配置采样频率但维护独立限频状态。
- Observer 正常关闭必须保留 shutdown、flush 和 output 状态。Docker 删除结论依据
  实际 stop/rm 结果及删除后的检查，不能只依赖删除前的 `docker inspect`。

<a id="长期实验规范"></a>

## 0.13 跨章节仿真实验长期执行与记录规范

适用于后续新增仿真实验，包括第三章复用场景。冻结前以真实入口验证以下能力，手册条款本身不能证明脚本已经实现。沿用各任务的授权、时限、停止与恢复规则。

### 后台串行与批后自动验收

1. 每批使用独立目录、唯一编号和持久后台会话，由一个脚本按清单串行调度。记录 PID、完整日志路径、状态文件及回执目录。启动后确认进程、首局容器和 RUNNING 状态。续跑先核对登记和回执，禁止重复 Start。
2. 由脚本持续执行安全监测、超时保护和熔断。协作端优先等待退出通知，无通知时建议每 5–10 分钟只读状态文件、累计回执和日志尾部。仅在状态变化、异常或用户要求时深入检查，禁止高频空轮询。低频监听不降低控制、传感器或 TF 采样频率。
3. 每局 Start 前逐项比对冻结参数与节点实际读回。批次结束自动复验全部回读、身份、导航终态、记录完整性和清理结果，核对计划数、有效回执、冷启动恢复及缺失编号。输出逐局表、分组汇总和异常清单，列出超时、无进展取消、停滞时长、Nav2 恢复、返航重试和关机告警。缺测标明原因，不填零。科研失败与工程 HOLD 分列，熔断时仅归档检查点，不标整批通过。
4. 写盘结束后自动生成 SHA-256 清单及每批独立 ZIP。清单覆盖原件、配置、轨迹、回执和报告，排除清单自身、压缩包及运行期套接字。逐项回读压缩包核对路径、数量与哈希，另记 ZIP 哈希和验收结果。禁止覆盖旧批次。公开推送另按当次授权执行。

### 每局位姿、地图及绘图证据

1. **Start 前到终态**。旁路连续记录 `map → odom → base_footprint` 两段 TF，保存父子帧、原始 ROS 仿真时间戳、平移和四元数。Start 前确认两段有效且可按时间关联，持续到返航或失败终态并确认刷盘。旁路不得向控制链发布替代 TF。按同局时间戳合成 map 位姿，记录时间覆盖、最大断档、插值方法及缺失区间，不跨时钟重置或无依据外推。
2. **同局归档**。以 run_id 关联实际出生 `world_start_pose`（含时间、来源和朝向）、`alignment.json`（world_to_map 变换方向、平移、旋转、单位、参考时刻与配准结果）及 `exploration_end` 占据栅格原件和元数据（帧、时刻、分辨率、原点、宽高、哈希）。未到探索终点的失败局保留最后有效地图和缺失原因，禁止冒充终图；无探索阶段的任务明确标注不适用及对应阶段末图。
3. **阶段与目标锚点**。逐条保存 Start、探索结束、返航开始与终态、Stop 以及每个导航目标派发、接受、取消和终态事件。记录事件时间、TF 采样时间、map 帧机器人位姿、目标位姿、目标 UUID 或派发编号、状态与来源。保留目标原始坐标系，非 map 目标按事件时刻转换。验收时检查事件关联和 TF 覆盖，缺失项显式标记，禁止用终局变换补齐。
4. **图注与正文**。严禁只用原始 `/odom` 或把终局静态变换套到整段里程计轨迹上叠图。连续 TF 合成结果标为“TF 定位估计轨迹”，经 alignment 转到世界坐标后仍属估计。仅独立逐时刻采集的 Gazebo 实体世界位姿可标为“Gazebo 世界真值”。只有出生真值时不得声称拥有真值轨迹。历史缺少连续 TF 的样本须披露限制，不用于精确贴图或碰撞判定。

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

## 7. E2完整探索新增成功基准（2026-11-30）

`TAG_CH2-E2-RUNTIME-RECOVERY-AND-FULL-EXPLORATION` 在不切换渲染模式的情况下，
复用本指南第0章配置取得一次完整诊断性探索。可复用的新增事实如下：

- 镜像及ID仍为 `autonomous-exploration-benchmark:jazzy-harmonic` / `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`；
- 当前桌面实际使用 `DISPLAY=:0` 和 `/run/user/1000/gdm/Xauthority`，该值只描述本次宿主机，不是未来固定默认值；
- `runc`、bridge、1 GiB shm、`ROS_LOCALHOST_ONLY=0`、`LIBGL_ALWAYS_SOFTWARE=0`、`NVIDIA_DRIVER_CAPABILITIES=all`、`QT_X11_NO_MITSHM=1`；
- 宿主实际X探测通过，运行容器 `glxinfo -B` 成功；renderer为Mesa llvmpipe且`Accelerated: no`，所以只证明X11可用，不证明GPU加速；
- `/opt/benchmark_ws/launch.sh bookstore` 在180秒窗口内首次readiness PASS，并在10秒后稳定复查PASS；
- 唯一Explorer以`autostart=false`启动，正式Start前完成来源revision、二进制、参数、服务和Action检查；
- 一次Start后自然出现`No more frontiers found`，成功返航，应用层Stop返回idle；全部已记录NavigateToPose均有终态；
- 本次运行未使用headless/offscreen/server-only替代入口，也未修改Benchmark、world、Nav2、SLAM或传感器配置。

本次还有一个证据清理注意项：后台启动命令生成的算法、Explorer和bag PGID辅助文件为空，
因此在应用Stop及Action终态确认后，剩余节点由专用容器的有界停止清理；MCAP随后通过
`ros2 bag reindex`恢复metadata。未来同类入口应在Start前验证PGID文件为非空数字，避免
依赖容器级兜底。该缺陷不影响本次Action终态或Stop事实，但不能把容器删除单独当作应用清理证据。

权威原件位于私有仓库
`TOT-tu/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130`（commit
`35ab73e17f432b9ba7168777cd574b25f590c8b9`）及Release `runtime-evidence-20261130`。
该运行仍为诊断性技术验证，不扩大正式科研episode或统计授权。
