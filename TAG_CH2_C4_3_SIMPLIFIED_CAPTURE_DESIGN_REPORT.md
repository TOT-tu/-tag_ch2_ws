# TAG_CH2-C4-3-SIMPLIFIED-CAPTURE-DESIGN 报告

## 结论

`COMPLETE（设计与只读可行性核查完成，等待GPT审阅）`

源码与部署身份核查基于算法 HEAD
`a10318cec6612988d1c29baa7d6a2a0d95b6a73c`、Explorer 仓库 HEAD
`b56ffa855ab2cfe9ee8143a038672900cb43c3bc`、冻结/部署 revision
`37db975e0ec26cba504a194b0d5dad2a22d6d012`。部署目录为
`/home/robot/TAG_CH2_C4_3_C2_A_SOURCE_GATE_DEPLOYMENT_MmOL/deployment_ws/install`。

## 核查结果

- 单 episode runner、Exporter 显式窗口、候选批次采样、严格 C1、部署/配置身份和
  Stop/清理已有实际生产入口，可作为下一阶段基础。
- 工程模式的 `target_candidate_count` 不能直接替代新协议的 `2<=M<=4` 范围过滤，
  下一轮应使用单案例选择逻辑，不调用旧九槽编排器。
- `FIRST-SLOT-GATE-PATCH-1` 的 runtime 清理、资格和只读复验修复保留；其旧路线
  仍暂停，不把离线测试当真实能力。
- 已确认历史 M=2 目录的严格 C1、配置和 `REFERENCE_DATA_VALID` L3 证据可读取；
  M=3 历史证据含 `NO_VALID_PATH`，不能称为完整矩阵；XR 三个 Problem 同源同一
  episode，不作为三个独立样本。

## 设计验收映射

| requirement | 证据/核查 | 状态 |
|---|---|---|
| SD-A 新采样协议先于参考查询确定 | `TAG_CH2_C4_3_SIMPLIFIED_CAPTURE_DESIGN_V1.md` 第1–2节 | PASS |
| SD-B 单 episode 入口和缺陷边界 | runner、Exporter launch、configuration helper 静态核查 | PASS |
| SD-C 最小证据与资格层次 | 设计文档第4节及案例 CSV 字段 | PASS |
| SD-D 历史案例及工具链复用边界 | 历史目录、L3/risk manifest 只读解析 | PASS |
| SD-E 不修改源码、不运行ROS、完成Git交付 | 本报告、状态检查和提交记录 | PASS |

## 运行边界

```text
GAZEBO_ENVIRONMENT_STARTS = 0
EXPLORER_START_REQUESTS = 0
REAL_NAVIGATE_TO_POSE_SUBMISSIONS = 0
REAL_COMPUTE_PATH_SUBMISSIONS = 0
NEW_FORMAL_PILOT_EPISODES = 0
NEW_FORMAL_REFERENCE_BATCHES = 0
SOURCE_MAP_ASSOCIATION = NOT_VERIFIED
DATASET_ADMISSION = NOT_GRANTED
```

本轮只进行源码、部署文件和本地历史 JSON/Problem 的只读核查；未构建、未启动仿真、
未执行参考工具链。下一阶段建议：`TAG_CH2-C4-3-SINGLE-EPISODE-CAPTURE`，需另行
授权真实运行。
