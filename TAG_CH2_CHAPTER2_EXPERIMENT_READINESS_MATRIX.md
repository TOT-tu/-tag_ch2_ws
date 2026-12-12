# 第二章正式 Heuristic/Ours 对照实验准入矩阵

更新任务：`TAG_CH2-CH2-FORMAL-COMPARISON-PREFLIGHT-AND-COVERAGE-REFERENCE`。`OFFLINE_PREFLIGHT_COMPLETE`；`FORMAL_EPISODE_AUTHORIZED=false`。`PASS` 只代表列出的证据等级，现场资格一律单列。78002 Shadow 仍为诊断运行，不计正式样本。

|准入项|离线准备|正式 Episode 现场|依据与尚需条件|
|---|---|---|---|
|1 Ours 生产算法冻结|PASS|NOT_VERIFIED|78002 部署 Algorithm `e2df99342c441cccd83447fdaa145c56776c05e1`、Explorer `11bf6c2a542d05c924d1902e1e72588f9932ece2`；未来仍须回读部署及进程。|
|2 Lightweight 配置冻结|PASS|NOT_VERIFIED|Ours true、Heuristic false，主机门禁和生产期望参数均已检查；现场参数未回读。|
|3 Endgame off|PASS|NOT_VERIFIED|两组正式主机入口锁定 off，生产期望参数检查；历史 78002 Shadow 不作为 off 证据。|
|4 Heuristic 配置|PASS|NOT_VERIFIED|策略 heuristic_dp、M12/K8/Bq0/Bdp32/alpha.4；无现场参数或完整正式 Episode。|
|5 Ours 配置|PASS|NOT_VERIFIED|策略 two_stage_ours、M12/K8/Bq3/Bdp32/alpha.4；Lightweight true；无 off 模式现场参数。|
|6 S1 起点|PASS|NOT_VERIFIED|两模式同一 S1，真实世界/Launch SHA 的离线覆盖与无 Gazebo 容器覆盖均通过；实体位姿现场回读缺失。|
|7 世界参考区域|NOT_VERIFIED|NOT_VERIFIED|生成 39,522 格静态候选；镜像内 48 个 SDF/碰撞资源与宿主逐项 SHA 一致；包围盒仍可能过度排除可达自由区。|
|8 覆盖率固定分母|NOT_VERIFIED|NOT_VERIFIED|候选 98.805 平方米可复算，尚未获得正式分母资格，不可用于正式百分比。|
|9 地图配准门禁|PASS（合成逻辑）|NOT_VERIFIED|预注册刚体/四区域/双向残差门禁；真实 world→map 来源和残差均未通过。|
|10 双算法正式运行入口|PASS（无 Gazebo Preflight）|NOT_VERIFIED|共用 Capture→E2→E1；79013/79014 E1 到达、退出和清理通过；真实模式因参考未准入在 Docker 创建前拒绝。|
|11 两组数据采集口径|PASS（定义/共同链）|NOT_VERIFIED|共同 E1/E2/Capture 指标及终态定义；完整地图、数值 TF、Gazebo 位姿和剩余前沿尚未采集/验证。|
|12 Prestart 参数门禁|PASS（期望构造）|NOT_VERIFIED|两组各 80 项期望；现场 ROS 参数服务回读和 `readback_completed < start_attempted` 未运行。|
|13 Action 终态分类|PASS（合成/生产解析器）|NOT_VERIFIED|状态 5 取消不计 Nav2 成功；两组正式 Action 序列未运行。|
|14 Episode 身份与清理|PASS（预检）|NOT_VERIFIED|持久 Run ID、证据不覆盖、预检容器清理已验证；真实 Stop/Action/Oracle 清理未运行；seed 已记录但仿真应用未验证。|
|15 Git/镜像/部署追溯|PASS（预检）|NOT_VERIFIED|档案原件远端一致；镜像、Debug Manifest、冻结运行源码和当前文档 HEAD 分开；未来现场二进制/参数/资源须复核。|

**准入结论：NOT_VERIFIED，禁止正式比较 Start。** 首要方法学门禁为 `REFERENCE_REGION_NOT_VERIFIED`；其后必须完成统一完整地图/TF/实体位姿采集、真实配准、随机种子和现场 G0–G8。下一阶段只建议 `TAG_CH2-CH2-COVERAGE-TRUTH-AND-FORMAL-EVIDENCE-GATE-CLOSEOUT`；任何真实正式 Episode 仍须独立合同授权。
