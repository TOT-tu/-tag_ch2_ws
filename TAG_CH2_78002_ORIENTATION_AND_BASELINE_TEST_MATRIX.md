# 78002 地图方向与第二章基线冻结：执行矩阵

本矩阵在分析及报告编写前以 `NOT_RUN` 状态建立；以下为执行后的实际观察。本轮只读，证据来源为 78002/76002 原始文件、已冻结源码、配置及部署回读，没有启动 ROS。

|要求|生产入口或证据来源|输入与预期观察|状态|
|---|---|---|---|
|A1 Spawn 与实际初姿|`bookstore_multistart_starts.json`、76002/78002 Benchmark 日志、初始 odom|S1 命令与清单一致且 Gazebo `Entity creation successful`；初始 odom/map 近零；独立 Gazebo 实体位姿 `NOT_RECORDED`|PASS（按原件边界）|
|A2 坐标链与 RViz|Stable Readiness、SLAM/EKF/RViz 静态配置|`map→odom→base_footprint` 可查询，RViz Fixed Frame=map；数值 TF 与 world→map `NOT_RECORDED`|PASS（缺值已限定）|
|A3 刚体配准与形变|76002/78002 完整地图、世界 SDF/墙碰撞网格 SHA、图像和独立拟合|S1→S0 角 25.4054°、平移 (6.2371,0.5301)m、P95 0.0404m，四区结构一致；世界墙网格方向辅助核对 177.200°/151.848°，残差较大；直接 world→map TF `NOT_RECORDED`|PASS（相对地图主证据，世界网格辅助）|
|A4 时间稳定性|78002 gen7/227/375/末期地图|角度 25.348°/25.426°/25.372°/25.405°；无明显漂移，连续 TF 未保存|PASS（地图序列）|
|B Endgame冻结|E2 Runner/Explorer 默认参数和生产源码|`off` 默认，Shadow/Active 与阈值均保留；文档定位 `OPTIONAL_EXPERIMENTAL_MODULE`|PASS|
|C1 Heuristic/Ours配置|E2 配置、双 YAML、78002 正式参数读回|两 YAML 仅策略不同；Bq 0/3、Lightweight false/true；78002 Ours 91/91 回读 PASS，Heuristic 同部署读回 `NOT_VERIFIED`|PASS（静态对照及单组实测）|
|C2 公平条件|运行入口/世界/起点/导航/候选配置|统一项与算法差异均列明；共同 S1、Endgame off 的正式封装尚不存在|PASS（审查），正式入口 `NOT_VERIFIED`|
|C3–C4 指标与覆盖率|现有采集/地图证据、Bookstore模型|给出指标公式、世界掩膜/不可达定义、配准与最小新增采集；实际固定分母尚未实现|PASS（合同），准入 `NOT_VERIFIED`|
|D 准入|以上核查及正式入口现状|逐项 PASS/NOT_VERIFIED；总体 `NOT_VERIFIED`，未启动实验|PASS（诚实判定）|
|G 交付|双仓Git、`tag-ch2-delivery`|本任务文档/只读工具显式暂存并推送；双仓远端 SHA 与本地一致，GitHub 连接可直接读取本轮结果；历史未跟踪文件保留|PASS|

离线分析的正式命令如下；脚本对 S0/S1 地图、世界模型、Spawn 清单/日志及 Readiness 执行原件 SHA/身份检查，输出非空的配准及四象限残差。正式参数由 `prestart_parameter_readback.json` 的 57 项 Explorer 与 34 项 Adapter 逐项核查。地图方向结论不使用用户 RViz 截图的人工角度。

```bash
python3 scripts/e2/analyze_map_orientation_78002.py \
  --s0 /home/robot/TAG_CH2_E2_OURS_ENDGAME_BOOKSTORE_76002_EVIDENCE/attempt_01/episode/ours_endgame_last_occupancy.json \
  --s1 /home/robot/TAG_CH2_E2_WORLD_PROGRESS_SHADOW_78002/episode/ours_endgame_last_occupancy.json \
  --world /home/robot/autonomous-exploration-demo-benchmark/simulation/worlds/bookstore/bookstore.world \
  --wall-mesh /home/robot/autonomous-exploration-demo-benchmark/simulation/worlds/bookstore/models/aws_robomaker_retail_RetailShopWall_01/meshes/aws_RetailShopWall_01_collision.DAE \
  --starts scripts/e2/config/bookstore_multistart_starts.json \
  --series /home/robot/TAG_CH2_E2_WORLD_PROGRESS_SHADOW_78002/episode/ours_endgame_map_7.json \
           /home/robot/TAG_CH2_E2_WORLD_PROGRESS_SHADOW_78002/episode/ours_endgame_map_227.json \
           /home/robot/TAG_CH2_E2_WORLD_PROGRESS_SHADOW_78002/episode/ours_endgame_map_375.json \
  --s0-log /home/robot/TAG_CH2_E2_OURS_ENDGAME_BOOKSTORE_76002_EVIDENCE/attempt_01/episode/benchmark.log \
  --s1-log /home/robot/TAG_CH2_E2_WORLD_PROGRESS_SHADOW_78002/episode/benchmark.log \
  --spawn-manifest /home/robot/TAG_CH2_E2_WORLD_PROGRESS_SHADOW_78002.spawn_override_manifest.json \
  --readiness /home/robot/TAG_CH2_E2_WORLD_PROGRESS_SHADOW_78002/episode/environment_readiness_stable.json \
  --rviz /home/robot/autonomous-exploration-demo-benchmark/simulation/Week-7-8-ROS2-Navigation/bme_ros2_navigation/rviz/navigation.rviz \
  --output TAG_CH2_78002_MAP_ORIENTATION_VERIFICATION_RESULT.json \
  --overlay TAG_CH2_78002_MAP_ALIGNMENT_OVERLAY.png
```

脚本 `py_compile` PASS；结构化结果断言、3,900 以上真实占据格匹配断言及篡改地图 SHA 负例均 PASS。反向 S0→S1 独立全圆搜索得 −25.4065°、P95 0.0371 m，与正向角之和仅 −0.0011°。离线依赖：Python `numpy 1.21.5`、`scipy 1.8.0`、`opencv-python 4.5.4`，绘图 `matplotlib 3.5.1`。`TAG_CH2_78002_MAP_ALIGNMENT_OVERLAY.png` 的 SHA-256 为 `cbe375c6f0b6dd81a860604e28a9538456a1f81fac114c219a391fc92a62fa5a`。78002 Release 下载归档 SHA-256 再核对为 `c371499290bc096e1bc97745227e5ba66c906edf2af576e627224ceec2529ac5`。

交付自审：`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（只读正式入口为本轮 `scripts/e2/analyze_map_orientation_78002.py`；现存起点配置/E2 Runner/双仓生产源码均已在基线 Git，图、报告、结构化结果和本轮补存的 Spawn 清单均显式纳入本轮提交；外部 Benchmark 仓库 HEAD `9dbf7bd869a9da5571c1b004a652e4b7988f348b` 跟踪世界、碰撞网格和 RViz 文件，内容 SHA 另行固定）。`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`（仅对本任务的**相对地图方向**、文档冻结和诚实的正式准入判定；不把 world→map 数值 TF、Gazebo 实体位姿或尚未实现的覆盖率分母记为已验证）。

当前 `tag-ch2-delivery` Skill 活动路径 `/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md` 指向仓库内同名源，SHA-256 `1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`；已读取并核对 `TAG_CH2_ROS_RUNTIME_POLICY_V2` 标记。本轮没有真实 ROS 运行，不触发新的 G0–G8。
