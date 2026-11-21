# TAG_CH2-C4-1-B 阶段报告

## 1. 正式结论

目标状态：`C4_1_B_OFFLINE_INTEGRATION_GATE_PASS`。

开发基准为算法仓库`61a783a56d70109cb6db5e8fc1ad87ffc9a0303a`、探索器仓库`37db975e0ec26cba504a194b0d5dad2a22d6d012`。本阶段没有启动ROS、Nav2、Gazebo或Docker容器，没有调用PREPARE_ONLY/`--execute-full-m2`，没有在线C1采集、真实Batch或Nav2 Action，Action提交数为0。

## 2. B1 Query ID逐关系绑定

`validate_candidate_m2_structure()`现在为每条规范有向边建立`sorted(expected_edges(M))`的rank，要求`type(query_id) is int`且`query_id=rank+1`；错配明确拒绝为`QUERY_ID_EDGE_BINDING_INVALID`。`relation_index`仍只要求严格C1索引全集，不与planned sequence机械相等，完整来源验证继续负责其C1映射。

负例分别交换历史M=2候选副本的0→1/0→2 Query ID（同步更新provenance SHA）和M=3合成Provenance的前两条Query ID，均命中指定错误；历史原候选仍通过。

## 3. B2 跨模块离线集成

M=2使用历史真实严格C1与Context；M=3/4由历史只读字节派生隔离fixture，并经正式C1 publisher、严格loader及Context publisher/validator重新获得内容身份，分类始终为`SYNTHETIC_OFFLINE_FIXTURE`。

三种规模都实际调用`create_batch_plan()`、`validate_batch_plan()`、`build_frozen_controlled_request()`、`adapt_controlled_request()`和`validate_c3_bound_request()`。M=3/4原始关系CSV采用合法非规范排列，证明relation index与planned sequence分离；Query ID仍按planned sequence生成。

真实Coordinator配合既有FakeRunner完成M=3的9关系和M=4的16关系，逐边只产生一个不可变Attempt，完整Ledger通过，重复运行拒绝。NO_VALID_PATH和TIMEOUT代价保持null；H0恢复失败安全阻断；重复Ledger拒绝。`BATCH_COMPLETED`未被等同于`ALL_REFERENCE_COSTS_VALID`。

矩阵检查覆盖M=2/3/4、节点0、结构性无效格及方向独立代价。合成Coordinator结果传入正式矩阵来源门禁时以`SOURCE_REVALIDATION_REQUIRED`拒绝，没有伪造真实Proof或授予L3。

## 4. B3 部署与动态来源静态审查

正式链路从宿主脚本、只读Git源码、镜像/Probe检查、受控Context、串行Coordinator/Runner、Execution Proof、容器清理、Deployment Identity到离线完整来源验证均可对应。Coordinator与Runner未修改；动态来源由deployment、source identity、Git commit对象和逐Attempt Proof交叉绑定，历史Batch继续冻结到`b5652490787fffc110811031a4e97b86069ad2e6`。

只读Docker检查：镜像ID为`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，配置含`ROS_DISTRO=jazzy`。Probe SHA为`b18d5f54275b32b258b2fe7bbad9c5f1f24bbb4ecf1d3f2dfe7688ec54df2700`，path-refinement/ROS adapter相对G2构建基准无差异。没有执行`docker run/start/create`。

现有正式入口的PREPARE_ONLY仍初始化ROS，因此本阶段仅静态读取，不能作为零ROS预检。单在途、H0、每边恢复、超时/清理、不可变Attempt、Ledger、RECOVERY_REQUIRED和容器清理门禁均保留；实际运行仍需C4-1-C独立授权。

## 5. B4 M=3真实准备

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

只读扫描未发现可读的candidate_count=3真实问题。历史四查询耗时`13.734762969994335 s`不足以拆分固定初始化、规划、H0恢复和证据I/O，因此没有虚构九边总耗时。详细前置条件见`TAG_CH2_C4_1_C_RUN_READINESS.md`。

## 6. B-T1—B-T12与回归

| 测试 | 结果 | 分类 |
|---|---|---|
| B-T1 | PASS | SYNTHETIC_TEST + FULL_EVIDENCE_COPY |
| B-T2 | PASS | FULL_EVIDENCE_VERIFIED（历史M=2） |
| B-T3 | PASS | SYNTHETIC_OFFLINE_FIXTURE |
| B-T4 | PASS | SYNTHETIC_OFFLINE_FIXTURE |
| B-T5 | PASS | SYNTHETIC_TEST |
| B-T6 | PASS | SYNTHETIC_BATCH_CONTRACT_VERIFIED |
| B-T7 | PASS | SYNTHETIC_BATCH_CONTRACT_VERIFIED |
| B-T8 | PASS | SYNTHETIC_BATCH_CONTRACT_VERIFIED |
| B-T9 | PASS | SYNTHETIC_TEST |
| B-T10 | PASS | STATIC_REVIEW |
| B-T11 | PASS | FULL_EVIDENCE_VERIFIED（历史M=2） |
| B-T12 | PASS | STATIC_REVIEW |

主日志：`/home/robot/TAG_CH2_C4_1_B_VERIFY_20261122.IguMsN/test_logs/b_t1_b_t12_final.log`，退出码0，SHA-256 `c377fbbcb22ceebe5157797694d3107aecf142bd00a2032a20151e27ad659f09`。

C4-1-A T1—T11回归PASS，日志SHA `5953e87f95b210236cf6fd8b267b945f0d65b6679a954dda0377cc1f3602803c`；C4-0证书完整性A-T1—A-T7回归PASS，日志SHA `d1a301b98a979e06ae9328092aea85d6a70b56bdc906afa0ba5c2392836b6e75`。Python为3.10.12。

历史Matrix ID仍为`cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae`；候选六文件、R3三文件和原C1/C2/C3来源字节未修改。

## 7. 证据与Git完整性

关键测试的最小充分证据见`TAG_CH2_C4_1_B_GATE_EVIDENCE.json`，原始日志和静态审查保存在`/home/robot/TAG_CH2_C4_1_B_VERIFY_20261122.IguMsN`。静态日志SHA分别为`65135b5ed83e811cb2479ea3b309bb7ddc84a66c7a58773a6581859485e92820`和`12840814fc2ddda90567e1ebdeece8039ba5b01bf13312be88cab150c20d7748`。

历史候选/R3的前后SHA库存逐文件一致；`pre_sha256_inventory.json`自身SHA为`2c84854aba7d37450c20de11dbd51fd43e71513380261eae080264280ac7293d`，`post_sha256_inventory.json`自身SHA为`1152b16dc57b89404dec36f4b0e9f40154a8ade96a47044137e686b10407bcf9`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

显式暂存后的Git依赖覆盖检查日志为`test_logs/b_t12_git_coverage.log`，SHA-256 `067b8c0b3ace57ce9d05a1e272af093ce84bdd6f4a9bcb42ceb2158f351c8ade`。

正式依赖包括候选验证器、专项测试及既有C1/Context/Batch/Request/Coordinator/矩阵/来源验证模块；本轮新增测试、报告、结构化结果、门禁证据和readiness文档全部纳入Git。仓库外仅保留历史真实输入、Probe二进制和大型日志，路径及身份已记录，不存在仅位于仓库外的新增项目自有正式脚本。

Skill source/active均解析为仓库`.agents/skills/tag-ch2-delivery/SKILL.md`，SHA-256 `38d4aebeac4ee1e1fcc9053b96c0de72e3f4f7faa9316c76f7a2e38b4952f2d1`。

本报告与源码由同一交付提交承载；最终提交SHA与远程HEAD在正式回复中记录。离线门禁通过不代表C4-1-C真实执行授权。
