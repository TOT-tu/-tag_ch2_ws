# Heuristic Lightweight S0 Real Pilot Report

Status: `INCOMPLETE`（真实 Heuristic Pilot 完成，但正式覆盖率资格仍未验证；不是正式统计样本）

## 运行身份

- Algorithm: `1b2c104aa8217d9105f44c302cc8029909565630`
- Explorer: `11bf6c2a542d05c924d1902e1e72588f9932ece2`
- Deployment: `/home/robot/TAG_CH2_HEURISTIC_LIGHTWEIGHT_DEBUG_DEPLOYMENT_1797072328`
- Manifest SHA256: `5f96c52d496199bbec0489472a269ad93642209cf4ecdf5ff54690b950f3c32f`
- Preflight: `98301` PASS；Real Pilot: `98302`，Start=1，Retry=0。

## 真实结果

`EXPLORATION_STARTED → FRONTIER_EXHAUSTED → RETURN_SUCCEEDED → STOP → CLEANUP` 全部得到可信证据。Collector `status=PASS`，artifact manifest `status=PASS`，6 个完整快照，rolling latest 写入 20 次。

实际参数回读：`HEURISTIC_DP_ONLINE`、`heuristic_dp`、Lightweight=true、Bq=0、Bdp=32、M=12、K=8、alpha=0.4、Endgame=off。

实际决策证据：16 次决策请求、0 次 Planner 提交、10 个 Navigate dispatch；3 次 `LIGHTWEIGHT_NONCERTIFIED_ESTIMATE`，没有进入 Ours Phase 1/2。该结果证明 Lightweight 实际参与，但不证明 Heuristic 或 Lightweight 的质量优越性。

地图归档为真实无损数据并通过 manifest/SHA/TF 检查；ROI 覆盖率为 `NOT_VERIFIED`，因为当前 Episode 没有 `gazebo_initial_entity_pose.json`，评价器无法完成可信坐标注册。Runner 的后置评价探针缺陷已修复，但本次真实运行不能补跑。

## Q12—Q15

- Q12：Heuristic Lightweight S0 真实验证已完成。
- Q13：是，实际出现 3 次 `LIGHTWEIGHT_NONCERTIFIED_ESTIMATE`，且 Bq=0。
- Q14：具备决策与原始地图采集能力；正式对照实验仍受 Gazebo 初始位姿/ROI 注册证据缺失阻断。
- Q15：仍存在一个正式数据阻断：真实运行需要可核验的 `gazebo_initial_entity_pose.json` 或等价合法位姿证据；不得用历史值补写。

因此本任务不能标记 `COMPLETE`，不启动新的正式重复实验。
