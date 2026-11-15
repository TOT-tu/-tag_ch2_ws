# C2-1 受控环境最小复现

本工具只建立、记录并关闭L1环境，不创建Action客户端，不调用清图服务。C1目录只读；不启动bookstore、SLAM或探索器。依赖既有Jazzy镜像及其中的Nav2/rclpy/tf2_ros，不安装额外依赖。

## 运行

仓库根目录执行，PROBLEM指向现有完整C1问题，输出目录必须尚不存在：

```bash
bash scripts/c2/run_c2_1.sh "$PROBLEM" "$NEW_OUTPUT"
```

入口核查实际镜像ID，创建独立network-none容器、ROS domain184，只读挂载当前仓库及指定C1目录；容器内直接执行已跟踪的Python源码。无须镜像内的旧算法/探索器overlay，不修改 `/opt/benchmark_ws`。输出仅写入指定仓库外目录。环境内部新建 `run/`，保存进程、实际参数、地图/TF来源、基准、context与退出审计；退出后容器移除。

正式环境的正常输出位于 `run/contexts/reference_context_<id>/`。L1记录的是采集时已认证的环境，进程随后关闭；它不是下一阶段可直接消费的活实例许可。重新启动及逐查询基准/恢复由C2-2另行实现和验收。

保持C1地图header/load时间；系统时钟运行Planner。实际ROS消息回读保留全部字节和字段。当前几何支持判据为planar quaternion、`|yaw|, |origin_yaw|, |origin_z|, |qx|, |qy| <= 1e-12`（rad/m），quaternion平方模误差不超过1e-9；仅拒绝，不改写。静态TF采用C1冻结机器人x/y/yaw、z=0和 `c2_reference_base`。

## 验收与证据边界

Debug构建、E1—E5及受影响C1/地图CTest：

```bash
bash scripts/verification/verify_stage.sh --stage c2_1_controlled_environment \
  --output-dir "$NEW_DEBUG_OUTPUT"
```

该门禁仅证明已注册的确定性检查与回归，不自动证明E6/E7或整阶段完成。使用现有C1生产writer生成的fixture，测试真实C2加载、ROS消息、身份、发布及离线验证路径；不把fixture称为真实C1采集。

E6/E7必须另外实际执行。一次正常环境建立后，再使用新的输出目录进行一次最小异常清理验证：

```bash
bash scripts/c2/run_c2_1.sh "$PROBLEM" "$NEW_EXCEPTION_OUTPUT" \
  --inject-duplicate-map-source
PYTHONDONTWRITEBYTECODE=1 python3 scripts/c2/check_c2_1_runs.py \
  --normal "$NEW_OUTPUT" --exception "$NEW_EXCEPTION_OUTPUT" \
  --problem "$PROBLEM" --output "$REAL_CASES_JSON"
```

异常模式在原环境认证后创建第二个地图发布端，实际图检查必须拒绝 `DUPLICATE_MAP_SOURCE`，随后使用同一finally路径清理，不发布L1目录。检查器重新验证正常context、当前实现文件哈希、两次退出的真实进程/端点证据及零操作记录。缺失、失败或陈旧证据不能通过。E1—E7全部实际通过且正式依赖纳入Git后，才允许交付。

## 独立离线验证

无需ROS：

```bash
PYTHONDONTWRITEBYTECODE=1 python3 scripts/verification/validate_c2_context.py \
  "$CONTEXT_DIRECTORY" --problem "$PROBLEM"
```

验证文件SHA、C1关联、地图与配置子身份、完整context ID、稳定读取间隔、来源及生命周期记录、双Costmap比较和L1等级。它只能核对已保存证据的结构、计算和交叉一致性，不能独立证明历史ROS调用真实发生；应同时保存正式运行日志及源/镜像身份。

所有文件不原地覆盖。context先暂存、独立验证、fsync，再以Linux renameat2 NOREPLACE发布；同ID但不同来源/运行审计也拒绝覆盖，应选择新输出父目录。失败保留明确日志，不修改C1。Costmap不可比较时记录NOT_COMPARABLE_GEOMETRY，差分不填零；可比较时记录全局、类别和0.5m端点方形邻域差分，完整走廊分析留待后续。

## C2-2接续接口

已实现：`read_c1_problem()`、`restore_occupancy()`、`frozen_transform()`、`ControlledPlannerEnvironment.start()/get_costmap()/parameters()/graph()/close()`、`content_payload()/identity()`、`publish_context()/validate_context()`。当前监督入口只运行一次L1采集；没有查询或恢复接口。

C2-2仍需独立授权实现受控请求描述、执行器最小来源适配、每查询H0凭据、Action结果与清理、ClearEntireCostmap恢复及双次H0确认。不得向旧执行器传空在线snapshot；本轮未修改ActionExecutor，也未授予L2/L3或严格在线地图同源资格。
