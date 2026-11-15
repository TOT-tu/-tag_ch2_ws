# TAG_CH2-C0-CLOSEOUT-1

状态：`COMPLETE（正式交付）`。本轮测试工具清理与单地图来源检查通过；轻量级恢复实际通过，证据结论为 `CONTROLLED_PER_QUERY_BASELINE_VERIFIED`。历史 C0 的 F2 不改为 PASS，在线严格地图同源仍为 `NOT_VERIFIED`。

## 基准与范围

算法 main 基准 `3677651a2619ef283eb462b3138379419f2a80de`；探索器 tag-ch2-dev `37db975e0ec26cba504a194b0d5dad2a22d6d012`。开始时双仓本地/远程一致且工作区干净。Git 仅新增本报告；脚本、地图、配置和运行日志全部在仓库外。

新证据目录：`/home/robot/TAG_CH2_C0_CLOSEOUT_1_20261115`。历史目录以 `/history:ro` 挂载；63 个原始文件的前后 SHA-256 检查全部通过，清单为 `validation/historical_sha256_before.txt`，检查结果为 `validation/historical_integrity_check.txt`。

镜像 `autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。独立容器 `tag-ch2-c0-closeout-1`，`--network none`、ROS_DOMAIN_ID=174、ROS_LOCALHOST_ONLY=1，无正式探索器或真实传感器。ROS Jazzy，Nav2 1.3.13。

实际 Planner Server SHA-256 为 `f884d9aae7b1697c7b776dfa021ecf9f080993111a8e60e4a4ed5aba4cc87b74`；NavFn 库为 `b7ee3d2a5b5eead91b501a129c52bd983e5e8aa434f114dd305b842b1eec3e2f`，与 C0 相同。完整依赖身份在 `runtime/identity_and_coordinate_implementation.txt`。

## 1. 清理根因及修复

历史首次脚本使用错误生命周期转换关闭 inactive 节点，随后对 `ros2 run` 包装进程发信号，子进程未被完整回收。后续脚本虽建立进程组，但只在组长仍存活时处理整组；SIGINT 等待超时后只 terminate 包装进程，也没有检查组内残留、ROS 发布端及服务端。

修复代码在新目录 `run_closeout.py`，历史脚本未覆盖：

- 直接启动 `/opt/ros/jazzy/lib/...` 下的 Map Server、TF 和 Planner 可执行程序，避免 ros2 CLI 包装进程及 daemon；每个进程建立独立 session，记录 PID/PGID。
- 正常与异常共用 context-manager 清理入口；按实际生命周期状态执行 deactivate、cleanup、shutdown，再对本次拥有的进程组 SIGTERM、有界等待，必要时 SIGKILL，最后 wait 回收。
- 即使组长已退出仍检查拥有的进程组，最终核查 `/proc`、ROS 节点、地图发布端和实际服务端数量；不使用全局 pkill，不操作其他容器。
- 每次正式 Action 前检查唯一 map_server、planner_server、global_costmap、TF 发布进程，以及唯一固定地图发布端；异常即阻断提交。Nav2 自身的一个 generated-name TF listener 按实际节点记录允许存在，退出后也必须消失。

零 Action 回归实际完成：正常启动、参数读取、正常退出；Planner active 后参数读取、注入 `EXPECTED_PRE_ACTION_HARNESS_FAULT`、finally 清理；随后重启无旧节点。最终两项回归的 Map Server、TF、Planner 各自 returncode=0，生命周期错误为空，进程组无残留，地图发布端=0，远端实际服务端数量=0。

工具修正过程也保留：首次图检查把 Nav2 内部 TF listener 当作外部节点而阻断，记录在 `initial_graph_guard_attempt/`，无 Action；随后正式运行末尾曾将服务名称列表中的**本地参数客户端**误判为残留服务端。该时刻的进程均已退出，节点列表仅剩客户端。原始 FAIL 与日志没有改写；改用 `node.count_services()` 后，重新实际执行带参数客户端的正常/异常清理回归，均通过。独立新客户端最终再次核查无服务端残留。这里只重跑受影响的零 Action 清理测试，未重复四次规划。

## 2. 单地图来源

正式各查询前 `runtime/formal_query_01..04_graph.json` 均只有一个 `/map` 发布端，节点 `/map_server`，类型 `nav_msgs/msg/OccupancyGrid`，RELIABLE、TRANSIENT_LOCAL。GID、QoS、节点名称和拥有的实际 Map Server PID 对应记录在 `runtime/map_source.json` 及 `formal_*_processes.json`。

地图仍采用 benchmark 的 `my_map.yaml/pgm`；使用 C0 保存的原固定参数文件，不修改 footprint、inflation、GridBased、tolerance=.5、allow_unknown=true 或起终点。输入完整 OccupancyGrid SHA-256=`a06ac1b79d921414dc21e5aea8318ef944f6e4e69e266cb4c5ee2ee6bbb7a5b0`。历史地图与 bookstore 世界的对应关系不新增认证。

正式环境仅 Static+Inflation，无 Obstacle/Voxel、SLAM、动态传感器输入；TF 为固定 map→base_link。本轮没有额外清图调用端或地图重载来源，唯一恢复操作是下述客户端明确记录的服务调用。

## 3. NavFn 起点格定位

仓库外 `probe/navfn_coordinates.cpp` 通过小型派生类公开现有 protected worldToMap，链接**已安装 NavFn 库**，只在进程内私有 Costmap 对象上提供保存的几何，未连接或写入实时 master Costmap。Debug 构建命令在下节。

本地二进制反汇编显示 NavFn worldToMap 使用 `round((world-origin)/resolution)`，区别于常见 floor 转换。直接库调用使用服务元数据 resolution≈.05000000074505806 与实际参数 .05 分别核算，均得到：

| 字段 | 实际结果 |
|---|---|
| requested_start_pose B | (1.1850000867992643, -2.9749998953193426, yaw=0) |
| origin / width | (-4.64,-10) / 265 |
| NavFn_start_cell | (117,141) |
| historical_changed_cell | (117,141) |
| linear_index | 141×265+117=37482 |
| historical cost before / after | 67 / 0 |
| coordinate_match | true |

结果在 `validation/historical_navfn_start_cell.json`。新的单地图环境中，第 3、4 次 B→C 查询均只改变该格 67→0；A→B 两次无变化。全部差分在 `map/costmap_diffs.json`。结合库的 makePlan→clearRobotCell→setCost(0) 机制，结论为 `NAVFN_START_CELL_CLEARING_SUPPORTED`；未声称具有逐指令运行插桩证明。

## 4. 轻量恢复与四次真实规划

先阅读本地 ClearEntireCostmap 接口、头文件和安装库实现；反汇编显示 clearEntirely 对 Costmap 加锁并调用 resetLayers，resetLayers 重置 master 并调用层 reset。没有据此预判成功，最终以完整数据判定。审计在 `runtime/recovery_implementation_audit.txt`。

从实际服务发现中选出的唯一 Global ClearEntireCostmap 接口为 `/global_costmap/clear_entirely_global_costmap`，GetCostmap 为 `/global_costmap/get_costmap`。每次 Action 可信终态后实际调用恢复服务一次，共 4 次。响应为 empty，故另记录 service_completed，不能把返回空响应单独认定为恢复成功。

M0 是初始化稳定后两次读取一致的完整 Costmap。哈希口径沿用 C0：canonical JSON 的 frame、resolution、size_x/y、origin 和完整 data，排除时间字段。地图为 265×261，frame=map，origin=(-4.64,-10)，yaw=0。

```text
H0 = a73f89b9efb1b264c7af2bcc13a55a57712543685ac5ec4edf204bccd00fd80e
H1 = 0eec60ce95c8c92e9363a06a35fd1d6e881642513088e9226b46ef8e8bcde50a
```

H0 与历史 C0 初始摘要相同，但本轮从实际服务重新读取得到。每次恢复后两次读取间隔至少 .4 s，均将**完整几何与栅格数组**和 M0 比较，所有差分为空；不是只比较返回值或文件名。Planner/Costmap 全部参数实值前后相等。

| query | 关系 | 前摘要 | 后摘要 / 变化格数 | 恢复摘要（两次） | 状态/错误码 | 长度 m | planning ms | Action ms |
|---|---|---|---|---|---|---:|---:|---:|
| 1 | A→B | H0 | H0 / 0 | H0、H0 | SUCCEEDED / 0 | 7.225972966293357 | 3.794304 | 12.932370 |
| 2 | A→B | H0 | H0 / 0 | H0、H0 | SUCCEEDED / 0 | 7.225972966293357 | 2.094285 | 9.357987 |
| 3 | B→C | H0 | H1 / 1 | H0、H0 | SUCCEEDED / 0 | 8.925487882745546 | 3.958341 | 29.555791 |
| 4 | B→C | H0 | H1 / 1 | H0、H0 | SUCCEEDED / 0 | 8.925487882745546 | 3.875817 | 12.691761 |

恢复含等待两次稳定读取的耗时依次约 1.014、1.014、1.095、1.014 s。同关系两次路径长度差=0，路径 pose 几何也一致；这些事实与哈希恢复分别验证。

A/B/C 完全沿用 C0 已保存点；每条 request 包含显式 map-frame start/goal、yaw=0、planner_id=GridBased、use_start=true。实际发送、接受并取得四次可信终态，未追加 Action。每次提交前都读取 H0，因此第 3 次修改没有累积到第 4 次。末次也恢复并确认 H0。

轻量机制已通过，无须执行隔离重新初始化备选实验：`ISOLATED_REINITIALIZATION=NOT_RUN`，没有伪造备选成功文件。

## 5. 实际命令与验收证据

以下命令在上述 Jazzy 容器内执行，临时参数与历史输入只读：

```bash
source /opt/ros/jazzy/setup.bash
export ROS_DOMAIN_ID=174 ROS_LOCALHOST_ONLY=1
cmake -S /closeout/probe -B /closeout/probe_build -DCMAKE_BUILD_TYPE=Debug
cmake --build /closeout/probe_build
python3 /closeout/run_closeout.py --output /closeout --history /history
# 修正服务端计数检查后，只重跑受影响的清理测试，零 Action：
python3 /closeout/run_closeout.py --output /closeout/cleanup_regression \
  --history /history --cleanup-only
python3 /closeout/verify_evidence.py
```

正式执行先完成两项清理回归才创建 ActionClient；末尾服务名称误判导致最初 `closeout_summary.json` 如实保留 INCOMPLETE。最后一条验证命令根据四条原始 Action、全部地图、参数与修正后实际回归重新计算结果，生成最终 `validation/validated_closeout_summary.json`。没有人工传入 PASS。

| 验收 | 实际结论 | 证据位置（相对新目录） |
|---|---|---|
| HARNESS_CLEANUP / NORMAL_CLEANUP | PASS | cleanup_regression/runtime/normal_cleanup.json |
| EXCEPTION_CLEANUP | PASS | cleanup_regression/runtime/exception_cleanup.json |
| SINGLE_MAP_SOURCE | PASS | runtime/map_source.json、formal_query_*_graph.json |
| NO_OWNED_PROCESS_LEAK | PASS | runtime/final_process_inventory.json、final_os_processes.txt |
| NAVFN_MUTATION_DIAGNOSIS | SUPPORTED | validation/historical_navfn_start_cell.json、map/costmap_diffs.json |
| LIGHTWEIGHT_BASELINE_RESTORE | PASS | recovery/service_attempts.json、map/query_*_restored_*.json |
| ISOLATED_REINITIALIZATION | NOT_RUN（无需备选） | 最终机器摘要 |
| CONTROLLED_PER_QUERY_BASELINE | VERIFIED | validation/validated_closeout_summary.json |
| 前后参数不变 | PASS | runtime/before_parameters.json、after_parameters.json |
| 严格 JSON 解析 | PASS，72 个输入 JSON | validation/strict_json_validation.json |
| 历史证据未变 | PASS，63/63 文件 | validation/historical_integrity_check.txt |

均为当前安装 Nav2 的真实 ROS 受控验证；无生产代码改动，不执行无关 D-Fix 门禁。最终独立客户端确认只有自身节点、无地图发布端、无远端服务端，OS 清单无 map_server/Planner/TF。随后本轮容器正常停止并移除，未触碰另外两个历史停止容器。

## 6. C2 建议与边界

推荐 C2 采用本轮验证的顺序：唯一固定地图来源→初始化 M0→每边提交前核验 H0→串行规划→记录 NavFn 内部起点清格→调用 ClearEntireCostmap→有界等待至少两次完整 M0 相等→才允许下一条边。保持 planner/footprint/inflation/unknown 参数不变；恢复失败时阻断，不能移动 H0 或补填参考代价。

该方案约增加每边 1 s 的稳定确认开销；正式 M² 规模尚未测量。后续需单独审查服务等待/Action 超时与取消、不同地图/起点和批量性能，不能从两条边推广到任意配置。

证据仅证明“每次相同基准 + 已识别的规划器内部处理”，不证明查询内部地图从未变化。因此不自动提升历史 F2 或修改数据合同；C 阶段 V1.1 应明确这项新的基准语义，经 ChatGPT 审查后决定。严格在线地图同源仍 NOT_VERIFIED。

C1 只读联合地图/候选采集在技术上可以独立开展，不依赖 C2 批量规划完成；仍需正式阶段授权。历史地图和候选数据不足的问题没有在本轮消失。正式参考数据采集仍需 C2 方案/合同审定及 C1 完整固定问题导出；本轮没有启动 C1、实现 C2 完整系统或生成参考矩阵。

脚本含 C0 专用历史输入接口，保留在上述证据目录，未作为通用生产工具提交。遵循 tag-ch2-delivery 显式暂存，仅交付本报告；最终完整提交 SHA、远程 HEAD 和双仓工作区状态在交付回复中记录，避免将父提交写成当前提交。
