# TAG_CH2-C1 固定问题导出进度与验收记录

状态：`COMPLETE（正式交付）`。C1-1、C1-2、C1-3 及 T1—T12 全部实际通过。此前 INCOMPLETE 的工作区完整保留；用户授权继续排查后修复外部启动脚本并完成两次真实采集，取得两个不同固定问题。

## 基准及文件范围

算法开发基准 `be2f2c50d58386fd9bf2cde88c22b1e23368881f`；探索器 tag-ch2-dev 与远程保持 `37db975e0ec26cba504a194b0d5dad2a22d6d012`。开始时两个工作区干净，继续执行时保留此前全部本阶段修改，探索器未修改。最终交付提交与推送后核对完整 SHA 和双仓状态，见交付回复。

新增：

- `tag_ch2_fixed_problem_io.hpp/.cpp`：冻结对象序列化及有界校验发布进程。
- `tag_ch2_fixed_problem_exporter.cpp` 与同名 Launch：独立被动采集节点。
- `test_tag_ch2_fixed_problem_io.cpp`、`check_fixed_problem.py`：生产路径确定性及损坏测试。
- `scripts/verification/validate_c1_problem.py`：无 ROS 依赖的严格离线加载与原子发布入口。
- `scripts/verification/stages/c1_fixed_problem.json`：最小离线阶段门禁。
- `TAG_CH2_C1_FORMAT_V1.md`：格式、身份输入及发布规则。

修改仅为 adapter 的 CMake/package.xml 注册；新增依赖 nlohmann_json 与 ament_index_cpp，均使用已验证镜像现有安装，没有安装软件、修改镜像或 benchmark。未改核心算法、currency、Admission、DP、ActionExecutor、探索器或 C 阶段原数据合同。

## C1-1 / C1-2 实现

导出器接收同一 JointDecisionSnapshot 对应的 RosFrozenDecisionBundle、冻结时 CURRENT 观察及匹配 FrozenQueryConfiguration；重建并核验来源身份、视距与实际 cost/risk 配置。磁盘线程不读取 Store。两张地图通过 validated grid 的 value(index) 写原始单字节行主序，分别保存 int8 与 uint8 编码；metadata 保留各自尺寸、分辨率、原点/yaw/z、quaternion、frame、ROS 时间、接收时间和内容版本。没有把两个地图视为同几何。

候选直接导出冻结后的 candidate_id、排序、source_index、代表点与来源诊断；v0 来自相同候选池的冻结机器人位姿。全部 M² 关系的端点、yaw、收益和 heuristic 使用 build_frozen_planner_query，不另写朝向逻辑。已解析配置、canonical、local parameter fingerprint 与声明规划器身份完整保存；完整 Nav2 运行配置认证仍 NOT_VERIFIED。

problem_id 的 SHA-256 输入与编码详见 `TAG_CH2_C1_FORMAT_V1.md`：地图全字节摘要和几何、有序候选、冻结机器人、全部有向关系、cost/risk/planner 配置及 horizon；UTF-8 键排序 JSON、浮点按 IEEE binary64 大端 hex 规范化、null 明确保存，排除创建时间、路径与运行来源诊断。源 u64 身份保持十进制字符串并单独交叉校验。

暂存目录 `.staging_*` 写完后调用同一个离线验证器；所有数据哈希、关系和内容身份通过后 fsync 并以 renameat2(RENAME_NOREPLACE) 原子发布。现有同 ID 内容先重新验证，源身份或数据不同即拒绝覆盖。异常与硬中断测试覆盖隐藏暂存目录，不会留下有效的部分正式问题。节点最多一个不可变 bundle 写入 future，校验子进程限时 60 s。

继续源码核查时补上显式的原冻结对象回读证明：发布前、发布后两次重新读取两张二进制地图并逐字节比较冻结 grid；地图/候选/机器人/配置 JSON 与内存表示比较，CSV 与现有查询合同生成的内存表示比较。只有全部匹配才设置 `frozen_roundtrip_verified=true`。增加相应 T1 断言后重新 Debug 构建、重跑完整门禁，并以更新后的实际二进制再采集第二个真实问题。

## 本轮实际离线证据

最终门禁命令：

```bash
bash scripts/verification/verify_stage.sh --stage c1_fixed_problem
```

结果：`PASS`，7/7 CTest、9/9 专项用例；源码运行期间未变。

最终机器报告：`/tmp/tag_ch2_verification/c1_fixed_problem/20261115T084123Z-29222/verification_result.json`。副本为本轮证据目录 `validation/final_gate_verification_result.json`。各测试实际 CTest 命令、退出码、JUnit 和专项输出均在该运行目录；此前开发结果不替代最终源码验收。

环境为 `autonomous-exploration-benchmark:jazzy-harmonic`，镜像 ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，ROS 2 Jazzy。独立 Debug 构建配置含 BUILD_TESTING=ON、CMAKE_EXPORT_COMPILE_COMMANDS=ON。实际核心编译数据库 27 条、adapter 32 条编译命令均无 NDEBUG。构建只保留已有测试初始化告警。

| 测试 | 实际覆盖与证据 | 结果 |
|---|---|---|
| T1 | 生产导出→离线完整加载；30×30 int8 与 60×60 uint8 原字节逐项比对，-1/255 保留 | PASS |
| T2 | 最终编号 1/2/3 对应 source_index 1/2/0，收益 6/7/5，冻结机器人一致，缺失 goal 为 null 且保留 center fallback | PASS |
| T3 | 全部 9 条有向关系，恰好一次覆盖，禁止自环/目标0/缺边 | PASS |
| T4 | 生产查询合同导出并逐边核对端点/yaw/收益/heuristic | PASS |
| T5 | 相同冻结重复导出 ID 相同、existing 幂等、不覆盖 | PASS |
| T6 | 占据图、raw Costmap、候选位置、收益、机器人位姿及参数六类变化形成不同身份 | PASS |
| T7 | 实际导出文件的 11 类损坏被拒绝，包含要求的8类；部分重算文件哈希后仍被语义或 problem_id 检查拒绝 | PASS |
| T8 | 发布前异常及进程硬退出不产生有效正式目录，残留 staging 校验拒绝 | PASS |
| T9 | 非法 source revision、空池、空联合对象、bundle 身份混淆、非 CURRENT 被拒绝 | PASS |
| T10 | 继续授权后实际采集两个合法固定问题，见下面源身份与真实目录 | PASS |
| T11 | 两个问题均由独立 installed CLI 重载；最新问题额外通过原冻结对象双次回读，审计标志为 true | PASS |
| T12 | 两次运行分别14、21次实际 Action 客户端观测均为空，C1审计两类提交均0，生产源码没有 Action/控制客户端 | PASS |

7 项 CTest 包括候选合同、地图快照、联合快照、PlannerQuery 合同、ROS 冻结桥及新增生产导出和 Python 校验两项。完整专项验收由同一次生产输出解析产生 `tag_ch2_c1_cases.json`，非手工 PASS 记录。

开发中已修复 CMake target linkage 签名混用、Clock jump callback 缺失 threshold 参数，以及误把 joint 的**观测最大候选-地图时间差**当作配置上限比较的问题。正确检查是观测值≤已冻结上限，未改时间阈值或联合构建规则。修复后重新构建并运行上述最新门禁。

## C1-3 真实验证经过、根因及修复

原始证据：`/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115`。

先重建当前探索器，并在只读源码路径配置 Git safe-directory 后强制 CMake configure，使发布 revision 正确为 `37db975e0ec26cba504a194b0d5dad2a22d6d012`。独立 overlay 位于第一轮 Debug 开发工作区 `/verification/install`，使用当前未提交源码重新构建 adapter。此前二进制身份在 `runtime/binary_identity.txt`；补强回读后最新实际身份另存 `runtime_resume_02/final_binary_identity.txt`，与真实事件中的回读标志对应。最新 exporter SHA-256 为 `a9df9b86d7d29e96cc90c0b22299704bb42a9b1bc7156e81d304e80d1637f8e6`。

累计四次 bookstore 启动（前两次失败、本次授权继续后两次成功）均使用既有镜像、GPU/X11、原 benchmark launch 与原探索器配置；仅启用正式候选导出、冷闲置和仿真时间，不修改算法或阈值。

1. 第一启动（ROS domain 175）：SLAM 与 raw Costmap 可用，原探索器冷闲置且 source revision 正确。外部脚本在控制服务刚发现后立即检查唯一 Explorer 节点，因节点数量检查退出。该时刻没有保存完整节点图，不能确认异常数量是0还是多于1；发现传播时序是待验证解释。**C1 未启动，未执行 Start，未采集问题。** `runtime/real_run.log`、`explorer.log`、`process_cleanup.json` 保留原始结果。
2. 唯一重试（全新容器、ROS domain 176）：外部脚本补上有界唯一节点发现等待。但本轮 SLAM 停在 inactive，脚本没有在 Nav2 等待 TF 超时前完成 SLAM 激活，Nav2 Global Costmap 因 map→base_link 不存在而激活失败。实际观察 inactive 并执行既有 activate 后产生地图，但 Nav2 bringup 此前已中止；raw Costmap 未满足准备条件，脚本在100 s期限结束。**C1 和探索器均未进入采集/探索阶段。** 证据在 `runtime_retry/benchmark.log`、`slam_activation.log`、`runtime_retry_run.log`。

这两次失败属于外部部署脚本的发现/生命周期顺序问题，不是 C1 序列化错误。原阶段按上限停止并报告 INCOMPLETE；收到用户“找原因，再试并完成剩余工作”的继续授权后才追加运行，没有人工补造数据或放宽资格。

新外部脚本 `run_real_capture_resume.py` 在 ROS 准备阶段立即查询 SLAM 生命周期：inactive 时请求正常 activate，随后确认实际 ACTIVE 和真实 map，再等待 planner ACTIVE/raw Costmap。与自动启动并发时，activate 请求可能因节点已 ACTIVE 被拒绝；脚本依据随后实际状态继续，不把服务返回值当作地图就绪。第二成功运行保留了一次这种并发拒绝及后续 ACTIVE 证据。没有修改 SLAM/Nav2/benchmark 的源码或参数。

唯一 Explorer 的检查交叉核对本轮拥有的二进制进程 PID、唯一控制服务端、完整节点图，并有界等待传播。第三次启动的实际发现记录先后为“进程1、服务端1、节点名0”到“进程1、服务端1、节点名1”（`runtime_resume_01/explorer_discovery.json`）；这直接证实此前单次节点数量断言存在时序缺口，但不能追溯确认第一次失败时未记录的确切数量。

3. 第三启动/domain178、run6104：合法冻结后导出一个 M=1、K_eff=1 的真实固定问题，独立离线重载 PASS，原探索器立即 Stop 后返回 idle。证据在 `runtime_resume_01/`、`real_bookstore_resume/`。
4. 第四启动/domain179、run6105：补强只读回读并完成受影响测试后，导出 M=2、K_eff=2 问题，包含4条有向关系。事件明确记录 `frozen_roundtrip_verified=true`；独立离线重载 PASS；14/21两组运行期观测中 C1 Action 客户端始终为空，最终立即 Stop 并确认 idle。证据在 `runtime_resume_02/`、`real_bookstore_resume_02/`。

两个成功运行各自使用独立容器与探索 episode，不能合并解释为同一次环境的重复实验或论文样本量证据。

随后在独立 domain 177 执行无输入安全 Launch 检查：解析 run_id=6199、use_sim_time=false、capture_duration_s=.4 等参数，无类型错误；有界退出码2（无合法输入的预期失败），summary 为 NO_LEGAL_EXPORT、零接收、零提交、零正式问题。该项仅为启动/安全行为检查，**不计入 T10—T12**。

全部本轮进程由脚本清理；临时容器最终停止并移除，未改变历史 C0 数据或其他历史容器。未使用额外真实 Nav2 规划查询。

## 真实问题、文件摘要与最终验收

| run | problem_id | M / M² / K_eff | 地图字节（occupancy / cost） | 原冻结对象回读 |
|---|---|---|---|---|
| 6104 | `10a2745a6d60b402eb8a1a64e90d4c9dafc1e8aff6aed0ef19f37a21e502aea1` | 1 / 1 / 1 | 28217 / 28217，203×139 | 此版本未记录显式标志；独立离线校验通过 |
| 6105 | `2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478` | 2 / 4 / 2 | 28014 / 28014，203×138 | true，生产导出前后逐项匹配 |

run6104 两张地图 SHA-256：occupancy=`35b92c146fe8915763956fc500b67bc4542209ccb5990f0b0d421a0425216a32`，cost=`6fb56fce560268d85600af553da74ecba9a3aeba3de6260b99af27056c1b3428`。

run6105：occupancy=`c2710cac7c3e472a641c7bcd6070a77da38c52413abbf8d57d0803aa611b2c0a`，cost=`69719089546108aa636193999bcde08872c3800fbe5049e8a9ce26f17291568b`。两个问题均保存七个数据文件的真实哈希于 manifest，独立重新计算全部一致；候选、机器人、配置、所有端点和 source identity 完整通过离线检查。

最终核验入口是仓库外 `final_c1_validation.py`：加载最新门禁、两个生产目录和真实 ROS 观测，重新计算文件/问题身份、M²、revision、提交边界及 Stop 状态；输出 `validation/final_c1_test_summary.json`。它不接受人工 PASS 参数。旧 `c1_test_summary.json` 的 INCOMPLETE 只是此前时点记录，保留用于追溯，最终依据带 final 前缀的报告。

停止并移除全部临时容器后，另在未 source ROS 的宿主机分别执行 `python3 scripts/verification/validate_c1_problem.py <真实问题绝对目录>`，两个问题均 PASS（`validation/host_reload_6104.log`、`host_reload_6105.log`），确认加载器不依赖正在运行的探索环境。提交前重新计算158个受测文件的内容指纹，与最终门禁一致：`949973e1a62e602583828e731593781069e6466fa8bc87bc3849a1c1ce19026f`。

| 条件 | 状态 |
|---|---|
| EXPORT_IMPLEMENTATION / MAP_LOSSLESS_ROUNDTRIP | PASS（确定性测试范围） |
| CANDIDATE_AND_RELATION_CONTRACT / PROBLEM_ID_DETERMINISM | PASS |
| OFFLINE_VALIDATOR / ATOMIC_PUBLICATION | PASS |
| JAZZY_DEBUG_TESTS | PASS |
| REAL_BOOKSTORE_EXPORT | PASS，两个真实问题；最新生产代码采集一个 M=2 问题 |
| REAL_PROBLEM_OFFLINE_RELOAD | PASS，最新问题包含原冻结对象显式回读 |
| C1_NAV2_ACTION_SUBMISSIONS=0 的真实场景验收 | PASS，提交均0，实际客户端观测为空 |

数据有效性边界保持 SOURCE_MAP_ASSOCIATION=NOT_VERIFIED、CONTROLLED_PLANNER_MAP_CONSISTENCY=NOT_TESTED、REFERENCE_COST_MATRIX=NOT_GENERATED。OI-01/OI-02 和其他既有台账状态不变；没有必要修改开放问题状态。

具备提交 C1 成果供 ChatGPT 审查及进入 C2 技术设计讨论的条件。C2 可读取完整地图、候选/机器人、有向请求及解析配置，但须另行验证受控规划环境/基准恢复，不将 C1 采集升级为 Nav2 内部地图一致性认证。停止后不自动进入 C2。

本阶段仅显式暂存上述源码、测试、门禁、格式说明和本报告；不提交真实数据、日志或二进制。按 tag-ch2-delivery 完成普通提交与推送后核对本地/远程完整 SHA 和工作区；完整交付身份写入最终回复，避免以父提交冒充本提交。探索器未修改。没有遗留需要下一条指令才能完成的 C1 强制验收项。
