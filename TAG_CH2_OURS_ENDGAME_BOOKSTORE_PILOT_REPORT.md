# TAG_CH2 Ours endgame Bookstore Pilot 报告

任务：TAG_CH2-E2-OURS-ENDGAME-TERMINATION-POLICY-AND-BOOKSTORE-PILOT。2026-12-11（Asia/Shanghai）。状态：COMPLETE（正式交付，待 GPT 独立审查）。

结果：**OURS_ENDGAME_POLICY_NOT_TRIGGERED**。唯一一次工程 Episode 自然完成：`FRONTIER_EXHAUSTED → RETURN_TO_START → RETURN_SUCCEEDED → STOP(IDLE) → CLEANUP`。没有 OURS_SATISFICING_STOP，没有放弃访问的候选；不宣称新增策略节省了时间或距离。

## 部署与运行合同

Algorithm runtime `b4bb9780c6df3a9d380b1e9e58436967766bba6e`（main）；Explorer runtime/交付 `488574f9f83a063975fa33a60da83b674bb8f07b`（tag-ch2-dev）。最终 Algorithm 报告提交 SHA 以包含本报告的 main 提交及对话最终答复为准；不改写运行源码身份。

模式 TWO_STAGE_OURS_ONLINE；M=12、K=8、Bq=3、Bdp=32、alpha=0.4、max_refreezes=0、Lightweight=true、ours_endgame_policy_mode=active。全部独立末期阈值见实施报告和冻结 YAML；Pilot 中没有改动。原75001 wrapper/YAML/原始证据保持不变。

|门禁|实际证据/结果|
|---|---|
|G0|实际 container_prestart_state 与历史75001对照 PASS；固定镜像ID、runc/bridge、1GiB shm、Domain223；不同项仅源码/部署/证据身份和新策略|
|G1|宿主 xdpyinfo、容器 glxinfo 均通过；原 DISPLAY/Xauthority/X11 配置。Mesa llvmpipe 仅证明显示可用，不证明 GPU 加速|
|G2|Debug Manifest、双仓完整SHA、实际二进制/库/进程身份及参数回读 PASS|
|G3|一次 `/opt/benchmark_ws/launch.sh bookstore`；唯一独立容器和身份76002|
|G4|Persistent lifecycle 初始与最终确认、首次 readiness、10秒后稳定复查均 PASS；没有 CLI 回退|
|G5|唯一 Explorer 与算法节点；autostart=false；记录器和 Observer ready；当前实际RMW为 rmw_fastrtps_cpp，CONFIGURED_RMW 为未设置|
|G6|正式参数回读 PASS，readback_preceded_start=true；唯一 Start 确认送达|
|G7|20决策尝试、32算法规划查询、10导航提交；没有恢复耗尽/超时结束|
|G8|返航 Action UUID 与终态4一致，应用 Stop/IDLE、Oracle idle、所有目标终态、记录器flush/进程清理、Docker删除/不存在检查均确认|

计数：无仿真预检容器1；正式容器启动尝试1；Benchmark启动1；Explorer Start确认1；工程Episode1；正式论文样本0；Start后补跑0；本轮算法Planner提交32。编译容器单独运行且已清理，不是探索尝试。

固定镜像 `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`；运行UID/GID=0/0，证据导出至1000/1000，169个路径所有权调整完成，普通原件可读。没有更改渲染、Nav2、SLAM、传感器或场景。

历史命令（不得据此擅自重跑已占用身份）：

```bash
bash scripts/e2/run_ours_endgame_bookstore_pilot.sh --preflight /home/robot/TAG_CH2_ENDGAME_VALIDATION_nLqmOq /home/robot/TAG_CH2_E2_OURS_ENDGAME_PREFLIGHT_76001 76001
bash scripts/e2/run_ours_endgame_bookstore_pilot.sh --real-execution-authorized /home/robot/TAG_CH2_ENDGAME_VALIDATION_nLqmOq /home/robot/TAG_CH2_E2_OURS_ENDGAME_BOOKSTORE_76002_EVIDENCE/attempt_01 76002
python3 scripts/e2/analyze_ours_endgame_pilot.py --root /home/robot/TAG_CH2_E2_OURS_ENDGAME_BOOKSTORE_76002_EVIDENCE/attempt_01 --output-dir /home/robot/tag_ch2_ws --deployment-manifest /home/robot/TAG_CH2_ENDGAME_VALIDATION_nLqmOq/deployment_manifest.json
```

## 正常探索与方法参与

|项目|实测|
|---|---:|
|决策尝试/前沿目标派发|20 / 9|
|规划查询提交 Phase1 / Phase2|20 / 12（合计32）|
|查询准入|B3_CURRENT 13；LIGHTWEIGHT_NONCERTIFIED_ESTIMATE 17；DIAGNOSTIC_ONLY 2|
|提交前无结果/拒绝记录|5（不计入32提交）|
|真实 Working Matrix 更新 / 最终采用 Working 的决策|26 / 10|
|Lightweight 输出 / Baseline fallback|7 / 0|
|探索 / 返航 / 总时间|72.05 / 14.15 / 86.20 仿真秒|
|探索 / 返航 / 总里程|35.627625 / 8.277625 / 43.905251 m（odom累积并按事件插值）|
|导航 Action 终态|8 CANCELED、1 ABORTED、1 SUCCEEDED（返航）|

方法参与不只依据次数：12个 Phase2 选择记录包含有效风险、实际 sensitivity 状态/数值和 priority。例：Decision2，边4→3，risk=0.219734、STRICT_FLIP sensitivity=113.299，priority=24.8956；选择后真实提交 ComputePathToPose。对应查询前矩阵revision=1、后续成本更新与 Final DP 使用 Working 的记录见 PLANNER/PRIORITIES/MATRICES CSV 和原 traces。该证据仅说明风险×敏感性参与，不证明选中目标质量或性能优越。

8次取消分别为5次0.50m既有距离完成、2次稳定替代抢占、1次global cost=65阻塞。Goal5 ABORTED 对齐 Benchmark 计算路径 Action 接受超时警告；后续决策恢复并最终返航。前沿0个 Nav2 SUCCEEDED不能改写成8次成功，legacy strict/refined navigation success均为0；工程完成来自完整结束链，二者分开报告。上一终态到下一接受的最大墙钟空档7.4401s，CSV字段明确为 accepted 时间，并非精确 send 时间。

保留75001已识别的既有 request/dispatch batch上下文差异，未在本任务顺手修改：例如Decision20正式request/freeze batch36，而派发上下文为37。新模块评价绑定真实已发布batch36，测试及原件均未把旧上下文差异改写成严格一致。这也是不能宣称全链严格科研资格通过的边界。

## 未触发的具体证据

20次评价/20份冻结地图内容绑定全部PASS。4次进入 N<=2；B、C、D无一次全真。

|实际batch / 预期下一decision|N|收益/代价证据|进展窗口 / 运动|E|
|---|---:|---|---|---|
|1 / 1|2|可见长度0.65、0.40m；距离2.526、2.783m，既不全部低收益也不够远|1.10s / 近似静止|发现大未知连通域，禁止停止|
|33 / 17|2|端点global cost=-1，收益NOT_AVAILABLE；距离4.090、6.123m|0.45s / 0.120m|有界小未知域|
|34 / 18|2|端点global cost=-1，收益NOT_AVAILABLE；距离3.885、5.955m|0.70s / 0.266m|有界小未知域|
|36 / 20|1|端点global cost=-1，收益NOT_AVAILABLE；距离5.763m|1.65s / 0.564m|有界小未知域|

初始大未知域保护真实被计算，但同时还有其他不满足条件，不能把该实跑当作 E 单独阻断的因果实验；E 单独阻断由 T4 的 A–D全真反例证明。后期缺失收益保持不可用，没有补成有效0。全部评价中最长进展窗口仅5.55s，未达30s；窗口逐次重置原因未单独写日志，不能凭结果指定唯一重置根因。多候选分支只做A门禁，B/C/E=false代表未获资格/未继续计算，不能当成已测得高收益或大未知域。

## 地图与覆盖质量

最终地图316×304、分辨率约0.05m，已知71327 cell（约178.318m²，含障碍），当前矩形内未知24737 cell（约61.843m²）。它们不是参考可探索面积或剩余可达面积。离线查找未获得可核实的 Bookstore 占用参考地图；找到的Bookstore PNG为Logo材质，不是地图。可探索参考区、不可达/遮挡区没有可信独立分母。

**COVERAGE_NOT_VERIFIED**；不按RViz截图、已知格比例或自然耗尽宣称完整覆盖。在线策略未使用Benchmark真值。未触发早停，不存在可报告的放弃目标或预计避免访问代价；实际节约距离未验证。

## Q1—Q10

1. **只影响Ours？** 是。Core与E1/E2均拒绝Heuristic/Original误启用；默认off保持原选择与导航。
2. **75001末个11.84m能否被同规则提前结束？** 无法判定。75001缺少完整候选、对应地图内容、可见收益、未知域和有效进展窗口。仅N=1和行驶11.84m不授资格；不是反事实重放。
3. **真实触发？** 没有，结果明确为OURS_ENDGAME_POLICY_NOT_TRIGGERED。
4. **放弃哪些前沿？** 没有因新策略放弃前沿；不能把既有取消等同于策略放弃。
5. **覆盖质量？** COVERAGE_NOT_VERIFIED；已保存最终地图和全部评价地图，不声称未知面积均可达。
6. **返航成功？** 是，dispatch10，UUID f39498e8b30f205a1b24763592b3e760，终态4；随后Stop/IDLE和完整清理。
7. **两阶段仍正常？** 观测到Phase1/2真实查询20/12，风险×敏感性优先级及矩阵更新/Working采用证据；不把非认证估计标为B3_CURRENT，也不把参与等同于质量验证。
8. **值得保留？** 可保留为默认off、显式Ours opt-in模块；尚无实跑提前结束收益证据，不推荐默认active。
9. **需要工程修复？** 没有发现必须补跑才能闭合的停止/清理故障。若继续推进主动终止，应先单独补强进展窗口重置原因和未知Costmap下收益可用性的离线证据，再决定新修复任务；本轮不改判据、不调阈值、不补跑。
10. **能进入正式对照实验？** 不能据本轮批准。真实早停增量、可信覆盖/目标质量和模块消融仍未验证，且既有batch上下文差异保留；待独立审查及另行授权。

## 交付与证据

正式报告、JSON、Decision/Planner/Priorities/Matrices/Navigation/Endgame/统一事件CSV和小型原件在Algorithm仓库；源码和专项测试在Explorer仓库。原始目录 `/home/robot/TAG_CH2_E2_OURS_ENDGAME_BOOKSTORE_76002_EVIDENCE/attempt_01`（约8.5MiB）保持原件。

私有Release：https://github.com/TOT-tu/-tag_ch2_ws/releases/tag/ours-endgame-bookstore-76002 。归档 `raw_evidence_76002.tar.gz`，495516字节，SHA256 `c0c32701424911943cb6cb309655eb3ff2f2456a2680b120e648edd4aad7cfe6`。实际下载后逐一读取172份普通文件，与宿主原件内容全部一致；不仅比较Manifest或归档摘要。唯一Unix control socket不是证据文件，tar明确排除，清理已确认。

CORE_READINESS_EVIDENCE_COMPLETE=YES；FULL_DIAGNOSTIC_EVIDENCE_COMPLETE=PARTIAL：逐次进展重置原因、完整中间地图历史和可信覆盖参考未产生。通用Capture索引中的currency_trace.jsonl/decision_currency_trace.jsonl也未产生，实际Currency证据在20份decision_*_traces.json及query diagnostics中，未伪造这些文件。所有当前合同强制证据已覆盖；上述缺失作为研究边界保留。

RUNTIME_DEPENDENCY_GIT_COVERAGE=PASS；ACCEPTANCE_EVIDENCE_INTEGRITY=PASS。独立验证不授予论文性能结论或下一轮授权。原有5份无关未跟踪报告/日志保持不动。双仓普通推送并核对远端；任务到此停止，不自动开启第二轮。
