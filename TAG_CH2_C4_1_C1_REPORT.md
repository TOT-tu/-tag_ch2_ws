# TAG_CH2-C4-1-C1 真实 M=3 固定问题采集报告

状态：`COMPLETE（C4_1_C1_REAL_M3_PROBLEM_READY，等待 GPT 审查）`。

## 1. 范围与身份

开发基准为算法仓库 `cd50862ec03d59896971668ee69af7ff500bbde3`、探索器仓库 `37db975e0ec26cba504a194b0d5dad2a22d6d012`。正式运行入口先作为独立提交 `50fbfe04a734dac6a4d7a970df5ec82eb227cb81` 推送，再用于真实采集；运行时 runner SHA-256 为 `efa7f2b82efd76c98fc4a7ed34dae6c8433d7c954bce5ddcf9389f8a7fb95c97`。探索器仓库未修改。

环境为 `autonomous-exploration-benchmark:jazzy-harmonic`，镜像 ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`、ROS 2 Jazzy。独立 Debug overlay 从上述源码重建，编译数据库未发现 `NDEBUG`。Explorer 二进制 SHA-256 为 `5af4d0b431b9f242b9c1ef75d665305963b7b4ed4fe38294ba68665e238ca21b`；C1 exporter 为 `908e19e2aba892efbf80cf04a48f1b21e988cc744c0e04c4b112827d5d43fbf4`；安装 Launch 为 `ef3bd9afe0e3ac0aa96b1b38d7f3b5bc79a1fa9de0aad55778d7cba99a9b4763`；安装 validator 为 `4c418a9f12bba511ab77a724bfda7ddb27ada88036cbd920b791741052c98e70`。

## 2. 环境与控制门禁

唯一正式 episode 使用 ROS domain 191、run 6411。运行前 Domain 图只有审计节点；脚本持有唯一 Explorer PID、唯一 `/frontier_explorer` 节点及唯一 `/control_exploration` 服务端。SLAM lifecycle 为 ACTIVE（3）、Planner 为 ACTIVE（3），真实 `/map` 与 `/global_costmap/costmap_raw` 已接收。Exporter 对三类正式输入的订阅均已建立。

Explorer 最终生效参数已保存至 `attempt_01/runtime/explorer_parameters.yaml`：`autostart=false`、`control_service_enabled=true`、`tag_ch2_candidate_export_enabled=true`，resolved 发布/订阅话题为 `/explore/tag_ch2/frontier_batch`。历史算法参数保持 `min_frontier_size_cells=5`、最小候选目标距离 0.8 m、`sigma_s=2`、`sigma_r=30`、膨胀半径 1、`occ_threshold=65`、suppression disabled；没有为制造 M=3 改阈值或地图。

C1 采用 planning horizon 3、max candidates 12、最多 3 个导出、90 s 上限；统一代价、风险、Planner 及 freshness 实值写入正式问题的 query/planner configuration。required source revision 为探索器正式 SHA，不使用 UNKNOWN。

## 3. 真实采集结果

全部门禁通过后，脚本只调用一次正常 Start。第一批正式候选已有 3 个候选；Exporter 在控制器观察周期内依次对三个合法联合地图快照完成原子发布，因此本 episode 完整保留三个 M=3 问题：

| 顺序 | problem ID | map snapshot | occupancy/cost content version | 严格重载 |
|---|---|---:|---|---|
| 1（C4-1-C2 推荐输入） | `5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126` | 1 | 1 / 11 | PASS |
| 2 | `2bcdd12009ae71fa8c52c5c9f96cfd18012aca0c076d387d38d12dc339f84f2a` | 2 | 1 / 12 | PASS |
| 3 | `d9070892780bd458404a2f3d6e34a17d45bab6fe092d2230fdbe1bb66c93a088` | 3 | 2 / 12 | PASS |

三者均来自同一 Explorer session/batch，但各自拥有独立完整联合冻结身份；没有拼接不同冻结对象。三者 schema 1、M=3、effective horizon 3、9 条关系且 `frozen_roundtrip_verified=true`。因首轮已满足目标，没有执行 Episode 2。

推荐输入的候选信息增益分别为 142、5、49，九条关系为 `0→1, 0→2, 0→3, 1→2, 1→3, 2→1, 2→3, 3→1, 3→2`，每条恰好一次。严格 loader 还独立检查机器人/候选端点、yaw、收益、配置、文件 SHA 及 problem identity。该问题 OccupancyGrid SHA-256 为 `0fdd6c67c361d957e0f80ed1b0ce486e271575e4dc2a547a211c79c2393e2b96`，raw Costmap 为 `82aee64c0e70dc2245f282959cdd58ba5b9119557f2e9650ec2d813c356ba542`。

## 4. Action、Stop 与清理

Explorer 日志记录 1 次实际派发和 1 次 accepted callback；Nav2 `/navigate_to_pose/_action/status` 独立观察到同一个唯一 Goal UUID。达到严格 M=3 后立即 Stop，Goal 进入 CANCELED（status 5）终态，无非终态活动目标，额外 1 s 观察没有停止后新 Goal。Exporter Action client 在运行前及运行中均为空：`C1_EXPORTER_ACTION_SUBMISSIONS=0`；未启动 C3 入口：`C3_FORMAL_REFERENCE_QUERY_SUBMISSIONS=0`。

Explorer 和 exporter 正常退出码均为 0；本轮 benchmark 进程收到受控 SIGINT 后退出码 130。专用容器已停止并删除，宿主只保留原有两个历史 hello-world 容器。本轮没有修改 benchmark、探索器源码或任何历史 C1/C2/C3 数据。

## 5. 验收矩阵

| 测试 | 实际执行与证据 | 结果 |
|---|---|---|
| C1-T1 | Jazzy Debug 重建；Git revision、镜像与六项部署文件 SHA；runner 固定提交 | PASS |
| C1-T2 | `pre_start_gate.json`、`environment_ready.json`、完整参数 dump、唯一进程/节点/服务 | PASS |
| C1-T3 | 正常 ctl Start、正式 batch 1、capture events 与三个原子问题目录 | PASS |
| C1-T4 | 容器内及停止后的宿主 loader 对三个问题均 PASS；目标 3 候选、9/9 边 | PASS |
| C1-T5 | 三条正式事件均记录 `frozen_roundtrip_verified=true`，manifest 文件 SHA 全部重算一致 | PASS |
| C1-T6 | Explorer 派发日志与唯一 Action UUID 交叉计数为 1；立即 Stop、CANCELED、无新派发 | PASS |
| C1-T7 | 新目录不可覆盖；完整 SHA inventory；C4-1-B 九个历史正式文件摘要逐一保持一致 | PASS |
| C1-T8 | runner/checker、报告、结构化结果、门禁证据及 C2 readiness 显式 Git 覆盖 | PASS |

主要命令：

```bash
python3 scripts/c3/run_c4_1_c1_real_capture.py --self-test

# 容器内，在已 source Jazzy、benchmark 和独立 overlay 后：
/usr/bin/python3 /workspace/tag_ch2_ws/scripts/c3/run_c4_1_c1_real_capture.py \
  --attempt-root /evidence/attempt_01 --run-id 6411 \
  --explorer-executable /evidence/deployment_ws/install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_explorer \
  --control-executable /evidence/deployment_ws/install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_exploration_ctl \
  --explorer-params-file /workspace/frontier_exploration_ros2/config/params.yaml \
  --validator /evidence/deployment_ws/install/tag_ch2_ros_adapter/share/tag_ch2_ros_adapter/scripts/validate_c1_problem.py \
  --capture-duration-s 90 --max-navigate-goals 3 --max-exported-problems 3

python3 scripts/verification/validate_c1_problem.py <each-problem-directory>
python3 scripts/c3/check_c4_1_c1_capture.py <recorded arguments>
```

## 6. 证据与交付完整性

仓库外原始证据根目录：`/home/robot/TAG_CH2_C4_1_C1_REAL_M3_CAPTURE_20261122.HkiXyB`。Explorer 原始日志 SHA-256 为 `dbcbf8c5f331b6d8994d6beed91463567699563067b9e119910e0139676b0c40`，benchmark 日志为 `9ae705f438883a351e1bee5149074ce0a65103c5a47819c32b47e14b8d52d920`，真实 summary 为 `30764b1665e4f4daf027d5f898ba862fb6cea6065e1fc0f67e7716ab3e3903b4`。完整小型文件清单及 SHA 保存为根目录 `source_inventory.json`，结构化独立复验保存为仓库内测试结果。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。正式运行入口与独立验证器、报告、小型门禁证据和 C2 readiness 均由 Git 跟踪并显式暂存；仓库外仅保留真实地图、完整 C1 数据、ROS/Gazebo 日志、构建/安装产物及 Docker 外部环境，路径、镜像/二进制/文件摘要和复验命令已记录。不存在正式流程依赖但未纳入 Git 的项目自编写脚本。

## 7. 科学边界与下一阶段

保持 `SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`CONTROLLED_PLANNER_MAP_CONSISTENCY=NOT_TESTED`、`REFERENCE_COST_MATRIX=NOT_GENERATED`。本阶段没有调用 `ComputePathToPose`、没有生成 C3 Batch/矩阵、没有授予新 L3，也没有证明风险模型或规划策略优越。

C4-1-C2 当前仅为 `READY_FOR_SEPARATE_REVIEW`，`ACTION_AUTHORIZATION=NOT_AUTHORIZED`。本任务完成后停止，不自动执行九条规划查询。

最终交付提交为包含本报告的当前任务提交；完整 SHA 由交付回复给出，避免在提交内容中形成自引用。
