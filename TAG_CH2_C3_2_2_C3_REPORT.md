# TAG_CH2-C3-2-2-C3 完整M²真实批次报告

## 状态与边界

正式状态：`C3_2_2_C3_FULL_M2_REAL_BATCH_VERIFIED`。

本阶段完成一个受控Planner会话、一个冻结Context和一个新Batch中的四条有向关系查询。结果文件是诊断性M²汇总，不是`reference_matrix.csv`；本阶段没有生成正式矩阵身份，也没有授予L3资格。

## 开发与身份

- 开发基准：`420252c5f65d8088bb6a2775bdef396cef1a6f4f`
- 真实执行源码：`b5652490787fffc110811031a4e97b86069ad2e6`
- 执行后非执行预览字段修正：`85d40cad180e235a3eb1e52dca33e6097ebe6e71`
- 探索器源码：`37db975e0ec26cba504a194b0d5dad2a22d6d012`
- Docker镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- probe SHA-256：`b18d5f54275b32b258b2fe7bbad9c5f1f24bbb4ecf1d3f2dfe7688ec54df2700`
- Problem ID：`2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`
- Context ID：`0920e0f836a0fe42e225b65ffbe6a8a1984b2bf114b56241d0043fb5b6f84b9c`
- Batch ID：`d77dd6dc-a5e3-4039-9ef8-f6d40c31f076`

新增入口复用`C3BatchCoordinator`、`C3RealControlledQueryRunner`、正式Execution Proof、Attempt合同和`ControlledPlannerEnvironment`，通过`coordinator.run(max_relations=None)`完成调度，没有新增第二套Action循环。

## 测试矩阵

| 测试 | 类型 | 结果 | 证据 |
|---|---|---|---|
| T1 完整4关系合成调度 | `SYNTHETIC_TEST` | PASS | `offline/synthetic_and_regression.log` |
| T2 SUCCESS/NO_VALID_PATH/TIMEOUT混合 | `SYNTHETIC_TEST` | PASS | 同上 |
| T3 第二关系H0失败立即停止 | `SYNTHETIC_TEST` | PASS | 同上 |
| T4 第二关系Proof来源失败立即停止 | `SYNTHETIC_TEST` | PASS | 同上 |
| T5 方向、Query ID及安全默认 | `SYNTHETIC_TEST` | PASS | 同上 |
| T6 诊断数值、状态及SHA | `SYNTHETIC_TEST` | PASS | 同上 |
| T7 Docker/Git/probe身份 | `REAL_ZERO_ACTION_PREFLIGHT` | PASS | `TAG_CH2_C3_2_2_C3_VERIFY_20261121_R3` |
| T8 完整真实M² | `REAL_ROS_VERIFIED` | PASS | `TAG_CH2_C3_2_2_C3_VERIFY_20261121_REAL_01` |
| T9 原始证据与清理 | `REAL_ROS_VERIFIED` | PASS | 正式验证器及清理记录 |

同时通过Coordinator、关系上限、Execution Proof、四文件合同、G3状态汇总及RealRunner受影响回归。关键离线日志位于：

```text
/home/robot/TAG_CH2_C3_2_2_C3_VERIFY_20261121_R2/offline
```

正式只读验证命令：

```text
python3 scripts/verification/check_c3_2_2_c3.py \
  --evidence /home/robot/TAG_CH2_C3_2_2_C3_VERIFY_20261121_REAL_01 \
  --algorithm-sha b5652490787fffc110811031a4e97b86069ad2e6 \
  --frontier-sha 37db975e0ec26cba504a194b0d5dad2a22d6d012 \
  --probe-sha b18d5f54275b32b258b2fe7bbad9c5f1f24bbb4ecf1d3f2dfe7688ec54df2700
```

验证器重建诊断结果、调用`validate_batch()`并逐项核对四份request/audit/proof、工作目录资格、部署身份和SHA；结果PASS。`verification_result.json` SHA-256为`37afe19af1d33f7abcc07a9c69972bff9877dcec09f4bd1d6bde54095398efd0`。

## 真实关系结果

| 关系 | Query | Action | 资格 | 路径点 | 参考代价 | Attempt | Proof |
|---|---:|---|---|---:|---:|---|---|
| 0→1 | 1 | SUCCEEDED | L2_QUERY_VALID | 119 | 2.9872943066643423 | `ab24fa2d…5951f0b` | VERIFIED/SOURCE_BOUND |
| 0→2 | 2 | SUCCEEDED | L2_QUERY_VALID | 212 | 5.353847585208585 | `d1cb50f6…e401b1b` | VERIFIED/SOURCE_BOUND |
| 1→2 | 3 | SUCCEEDED | L2_QUERY_VALID | 40 | 1.0810820105672772 | `221973fd…df50477` | VERIFIED/SOURCE_BOUND |
| 2→1 | 4 | SUCCEEDED | L2_QUERY_VALID | 37 | 1.0127633952712003 | `0e85e004…9437dd70` | VERIFIED/SOURCE_BOUND |

四条关系均保留原始request、audit、proof、Attempt manifest、pre-query qualification和probe日志。全部H0恢复PASS。实际Action提交4次，正式Attempt 4份，`COMMITTED=4`、`NOT_QUERIED=0`、`BATCH_STOPPED=true`、`BATCH_COMPLETED=true`、`RECOVERY_REQUIRED=false`。查询段总墙钟时间为`13.734762969994335 s`。

诊断文件：

```text
/home/robot/TAG_CH2_C3_2_2_C3_VERIFY_20261121_REAL_01/run/c3_full_m2_query_diagnostic.json
```

SHA-256：`41d8ae3876f0cc82ebbc872d14e28709d0be4703653e3b2301b3c1b9bf486cbe`。文件明确标记`diagnostic_only=true`、`formal_reference_matrix=false`、`l3_granted=false`。

## 失败、修复与清理

第一次零Action预检因把合同的`node_count=M+1`误写成`M`而在batch创建前失败；没有Action提交，ROS及Docker均安全清理。修正为节点`0..M`共3个后，新目录预检通过。

真实M²只执行一次并完整成功。之后发现`run_result`中的非执行预览携带预览UUID生成的Attempt ID；正式Batch、诊断、Proof和Attempt均不受影响。已删除该误导字段、重跑T1–T6、提交，并在最终源码上完成零Action预检，没有重复真实Action。

最终真实运行ROS cleanup PASS、Docker退出码0、Docker cleanup PASS，未发现残留Planner、probe或C3容器。

## Git运行依赖覆盖

```text
RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS
```

正式入口、执行器、诊断生成器、容器后处理器、只读验证器及专项测试均已纳入Git。仓库外仅保留固定C1问题、已记录身份的G2 probe、Docker镜像以及大型Context/ROS/Batch日志；报告记录了其路径、SHA和复现命令，不存在正式流程依赖但未纳入Git的自编写脚本。

交付Skill源路径与实际加载路径均解析为`/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md`，SHA-256均为`38d4aebeac4ee1e1fcc9053b96c0de72e3f4f7faa9316c76f7a2e38b4952f2d1`；`TAG_CH2_DELIVERY_EVIDENCE_POLICY_V1`标记存在，内容一致，并已在本会话完整读取和使用。本阶段没有对应的通用`verify_stage`清单，因此不虚构门禁结果，采用任务明确规定的T1–T9矩阵及正式只读验证器。

## C3-3前置条件

C3-3仍需从原始路径XY独立复算折线长度及统一访问代价，核对端点偏差、构建正式矩阵和内容身份，并按C3数据合同执行L3资格检查。本阶段四个有限代价全部有效，只证明指定受控Context下的完整真实查询批次成立，不证明原始在线风险模型、严格地图同源或策略优越性。

报告文件无法在自身内容中记录包含自身的最终Git提交SHA；`FINAL_REPORT_COMMIT_SHA`由提交完成后的Git对象及最终交付回复给出，真实执行Proof中的`EXECUTION_SOURCE_SHA`保持为`b5652490787fffc110811031a4e97b86069ad2e6`。
