# TAG_CH2-E2-OURS-PREPARATION-OBSERVABILITY-GATE-AND-BOOKSTORE-DIAGNOSTIC-PILOT

## Status

`INCOMPLETE（阶段A完成；阶段B未启动正式Explorer Start）`

阶段A通过。阶段B的三次允许环境准备尝试均未进入Explorer Start，正式Start送达次数为0；因此没有真实Ours探索、Action或Planner查询结果，不能声称探索成功或方法参与。

## 冻结身份

| 项目 | 实际值 |
|---|---|
| Algorithm production SHA | `ec1fdc5b560655d30dd93b86606d6e67dd9273bf` |
| Algorithm build/source checkout SHA | `b677ad670760696f9f9641e0f8d8b106b3e145fd` |
| Explorer source/embedded SHA | `ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5` |
| Image digest | `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| Formal run ID | `TAG_CH2-E2-OURS-PREPARATION-DIAGNOSTIC-PILOT-74001` |
| Deployment manifest | 外部证据目录 `..._74001_DEPLOYMENT/deployment_manifest.json` |

`b677ad6` 是包含阶段A小型交付报告的当前仓库HEAD；生产二进制的算法实现来自 `ec1fdc5`，本次重新以当前HEAD嵌入构建身份，避免使用旧二进制冒充当前仓库。

## 阶段A

阶段A正式结果为 PASS，详见 [TAG_CH2_E2_PREPARATION_OBSERVABILITY_GATE_REPORT.md](TAG_CH2_E2_PREPARATION_OBSERVABILITY_GATE_REPORT.md)。多Decision确定性ROS链、连续六次Input Refresh、Observer边界/预算/A-B和完整回归均已实际运行。阶段A未执行真实Gazebo。

## 阶段B尝试与首个异常

| Attempt | 结果 | 首个异常 | Start |
|---|---|---|---|
| 01 | FAIL | `controller_server/change_state` 超时；Persistent GetState在180秒内保持 `unconfigured/inactive`；Benchmark同时记录 `glx: failed to create dri3 screen`、`nvidia-drm`未加载 | 未发送 |
| 02 | FAIL | 加入已验证GPU运行时后，Persistent Lifecycle和两次Readiness PASS，但E1挂载变量错误，实际找不到 `tag_ch2_ros_adapter`，Explorer未进入合法Cold Idle | 未发送 |
| 03 | FAIL | GPU和挂载修正后，Lifecycle、两次Readiness、进程身份、Control服务和Metrics均PASS；进入正式话题预检查后退出，未生成参数回读/门禁文件；E1在`set -e`下未保留该命令的结构化失败原因 | 未发送 |

Attempt 03 的实际 Explorer 日志证明其已合法冷启动：`autostart=false`、Control service ready、`CONTROL_STATE idle`。同时 TAG_CH2 节点已报告 ready，且所有进程均由 E1 cleanup 确认终止。由于参数服务门禁没有形成 PASS 证据，不能绕过生产入口发送 Start。

直接停止原因：E1 在正式参数门禁前的 `ros2 topic info` 预检查返回非零并因 `set -e` 退出（根据阶段文件顺序和缺失的 `prestart_parameter_gate.log` 定位）。后续无法恢复的原因是本合同规定的环境准备尝试已耗尽，且不得在没有参数门禁证据时手工Start或新增试跑。

## 证据边界

阶段B未产生真实Decision、Currency、Planner或Navigation记录。所有对应交付索引明确标为 `NOT_RUN`，不得用阶段A合成/确定性数据代替真实ROS证据。原始证据保留在仓库外：

`/home/robot/TAG_CH2_E2_OURS_PREPARATION_DIAGNOSTIC_PILOT_74001_ATTEMPTS/`

其中 `preflight_attempt_01` 的无Gazebo Preflight PASS；`readiness_attempt_01..03` 保存了每次原始日志、Persistent GetState、Readiness、身份和Cleanup证据。部署Manifest及其容器内验证保留在：

`/home/robot/TAG_CH2_E2_OURS_PREPARATION_DIAGNOSTIC_PILOT_74001_DEPLOYMENT/`

## 结论

本轮不能判定真实Ours探索完成，不能判定 `OURS_METHOD_PARTICIPATION`，也不能声称诊断Pilot解释了Currency恢复耗尽。阶段A是有效完成结果；阶段B是有边界、有清理证据的启动前失败。任务在当前合同预算下停止，等待独立审查，不自动启动下一轮。
