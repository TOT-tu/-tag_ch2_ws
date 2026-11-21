# TAG_CH2-C4-1-C 运行准备状态

本文仅记录C4-1-C前置条件，不构成真实执行指令或Action授权。

## 当前准入结论

```text
M3_REAL_PROBLEM_STATUS: M3_REAL_PROBLEM_NOT_AVAILABLE
M3_REAL_PROBLEM_ID: NOT_AVAILABLE
DOCKER_STATIC_GATE_STATUS: PASS
PROBE_IDENTITY_STATUS: PASS
SOURCE_DEPLOYMENT_STATUS: READY_AFTER_C4_1_B_COMMIT_AND_CLEAN_WORKTREE
EVIDENCE_STORAGE_STATUS: PASS
RUNTIME_RESOURCE_ASSESSMENT: TIMING_ESTIMATE_INSUFFICIENT
C4_1_C_PREPARATION_STATUS: BLOCKED_BY_M3_REAL_PROBLEM_NOT_AVAILABLE
ACTION_AUTHORIZATION: NOT_AUTHORIZED
```

## 真实M=3问题要求

当前对`/home/robot`下可读`problem_manifest.json`的只读扫描没有发现`candidate_count=3`的问题。C4-1-C开始前必须通过既有C1在线采集流程取得同一合法冻结时刻的三个正式候选，且严格loader确认：

- `candidate_count=3`、`effective_horizon>=3`、9条有向关系；
- 地图、候选、机器人位姿、收益、Planner配置和来源revision完整；
- 不拼接不同冻结时刻，不修改历史M=2问题；
- 问题目录持久、只读、当前用户可访问。

## 部署静态身份

- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- 镜像配置：`ROS_DISTRO=jazzy`
- Probe：`/home/robot/TAG_CH2_C3_2_2_C2_G2_VERIFY_20261121/deployment_ws/install/tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_controlled_query_probe`
- Probe SHA-256：`b18d5f54275b32b258b2fe7bbad9c5f1f24bbb4ecf1d3f2dfe7688ec54df2700`
- 当前ROS adapter/path-refinement源码相对Probe G2构建基准无差异。
- 正式脚本保留`--network none`、`ROS_DOMAIN_ID=190`、源码工作区只读挂载、clean-worktree门禁、容器退出/清理和Deployment Identity记录。

`c3_c3_full_m2_action.py`即使不带`--execute-full-m2`也会执行`rclpy.init()`并建立Planner环境。因此不得把PREPARE_ONLY当作离线门禁；C4-1-C必须在新的明确授权下执行运行时H0、Planner、Probe和Action安全门禁。

## 时间与资源

已知配置：Planner server wait 5 s、query deadline 15 s、cleanup 5 s；Probe外层等待30 s，之后最多约7 s清理；Python Runner外层期限90 s。历史M=2四查询总查询墙钟时间为`13.734762969994335 s`，但没有可靠拆分固定初始化、逐边规划、H0恢复、Proof写入和清理分布。

M=3具有9条关系。只能使用：

```text
T_total = T_fixed + 9 * (T_server/query + T_H0_restore + T_proof + T_evidence_io)
```

当前不能把`9 × 15 s`或`9 × 90 s`宣称为完整Batch预计时间，故标记`TIMING_ESTIMATE_INSUFFICIENT`。首次C4-1-C运行必须分别记录初始化、每边server wait、规划、清理、H0恢复、Proof/Attempt落盘及总容器时间。

证据应创建在`/home/robot/`下全新、持久、不可覆盖的独立目录，初始权限建议`0700`；不得把`/tmp`作为唯一副本。当前文件系统约有394 GiB可用，实际运行前仍需复核。运行结束后生成完整SHA库存并确认Batch、Attempt和Deployment证据当前用户可读。

## C4-1-C Go/No-Go

只有同时满足以下条件才可请求独立Action授权：真实M=3严格问题可用；算法与探索器提交/远程HEAD一致且工作区干净；镜像、Probe和源码基准复核通过；新证据目录可写且不可覆盖；运行期限与停止方案明确；唯一Planner/探索器实例和H0检查通过。当前因缺少真实M=3问题，结论为No-Go。
