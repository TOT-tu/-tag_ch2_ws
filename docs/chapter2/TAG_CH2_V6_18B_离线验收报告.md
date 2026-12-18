# V6.18B 候选目标点资格修复 · 2026-12-19

## REPORT_SUMMARY

本轮完成离线修复与本地版本归档。87003 的旧端点落在全局未知格，直到派发才被拒绝。现在由 Explorer 在候选导出之前选择同一前沿簇内的合格点。下游按新坐标生成批次和完整有向规划关系，派发时保持计价位置并再次检查。未改统一代价、视距、近优带或规划预算。未部署、探索、调用真实导航或推送。正式实验仍为 0/60。

双仓分支为 feature/ch2-v6-clean-rolling-exploration。为保留既有运行依赖，先分别记录与 V6.17 冻结源码核对过的工作树，包装器保留原工作区路径。

- Algorithm 运行源码 faffbaa5db27ce0035d308747e69289af916d060，后续文档提交不改变运行逻辑。
- Explorer 基线 22ded916ff5f501ac6e18a7d1ae40d026fe497be，修复及测试 b1cf28ab1f767808ca9bb2b2b4bae4a1f90be27a。构建使用提交前同内容源码，E2 使用提交后干净工作树。
- 两仓代码与测试由 Git 跟踪。三份项目文档原件在 /home/robot/文档，同目录历史链接以该本机目录为准。V6.17 部署不含修复。

## 实现与边界

frontier_explorer_core_maps.cpp 保留优化前的只读地图。frontier_search.cpp 的 build_frontier_candidate 在 FULL 四模式下要求原图和优化图均为自由格，按世界坐标投影的全局有符号占用值满足 0 ≤ c < 65。阈值使用运行配置。未知值 -1 不可用。检查地图帧、几何、原图配对与投影范围，允许平移原点，拒绝不支持的旋转。保留原前沿搜索、簇质心和距离规则。

frontier_explorer_core_frontiers.cpp 与 dispatch.cpp 对普通、逃逸、抢占路径应用资格检查。区分无前沿、无合格点和输入失效。全拒时不提交空批、不判完成、不触发返航。沿用既有恢复时限，持续无合格点或输入无效分别记录 NO_VERIFIED_ENDPOINT 或 ENDPOINT_INPUT_INVALID。地图刷新不延长 8 秒时限。派发前失效则废弃快照，重选后重新请求，拒绝迟到旧批。FULL 不在规划后调整目标。

## STRUCTURED_TEST_RESULT

Explorer 的 test/test_tag_ch2_v6_1_explorer_acceptance.cpp 中六项 V618B 专项均实际执行。下表省略测试名前缀 V618B。

|用例|生产行为和断言|结果|
|---|---|---|
|KnownGoalAndLiveInvalidation|四模式接受 64，变未知后同簇改选，旧批无效，新批派发一次|PASS|
|NoEligibleGoalIsNotCompletion|全拒、无关刷新、缓存、恢复超时和重置，检查请求、完成和停止事件|PASS|
|ProjectionAndRawPair|65、原图未知、错帧、错时、几何失配、平移、旋转、越界、恢复及非严格路径|PASS|
|PreemptionAndFinalBoundary|模拟进行中的目标，等待及抢占边界失效，旧目标不派发|PASS|
|EscapeAndCache|普通空集用替身触发，实际逃逸搜索全拒，原图变化使缓存失效|PASS|
|Archived87003Scheduler|生产搜索和调度，逐条对照簇、距离、自由格、全局资格、导出与请求位置，模拟选点派发|PASS|

87003 D5–D10 使用全局版本 35–40。各批 7 簇，共 42 条配对检查，来自同一局。源索引 2 的旧点约为 (4.20375, 4.75527) m，改选约为 (4.15375, 4.75527) m，位移约 5 cm。六次派发由替身选择索引 2。缺少逐批同步原图，使用 44.10 s 的 terminal_failure_last_valid 快照作近似回放。D4 缺版本 34，未补造。结果只支持静态资格和调度一致性，无法推出真实规划成功、首点最优或覆盖率提升。

Debug CTest 的 Explorer 13/13、Adapter 26/26 均通过。三包编译命令未定义 NDEBUG。E1 117/117、E2 231/231 均通过，无跳过。回归包含旧行为和受阻反馈。E2 离线预检使用模拟部署。已检查分包日志和 LastTest，未仅依赖脚本返回码。构建仍有既有初始化及 OpenSSL 弃用警告。

## VERBATIM_EXCERPT 与复核

[V618B-results.txt](V618B-results.txt) 依次摘自 explorer.LastTest.log、frontier_exploration_ros2.log、tag_ch2_ros_adapter.log、e1.log 和 e2.log。完整本地日志、输入与运行脚本在 /home/robot/TAG_CH2_V618B，按 [SHA-256 清单](V618B.sha256) 在该目录校验。原始归档和镜像不随 Git 分发。

在 Explorer 仓使用 test/prepare_v618b_replay.py，输入 /home/robot/TAG_CH2_V617/runs/B0J_87003/episode，输出至独立复现目录的 replay 子目录。使用原始配对文件及 metrics/full_map_artifacts 下的终止快照。复现依赖本机 container、regress、suite 中列出的只读挂载及历史证据。勿覆盖原始证据。Jazzy 构建镜像 sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59。

本轮依次运行 bash container build、bash container regress、bash suite e1、bash suite full。复用 V6.16 构建缓存。宿主与容器均设置 CMAKE_BUILD_PARALLEL_LEVEL=2 和 MAKEFLAGS=-j2，colcon build --executor sequential，直接构建使用 cmake --build . --parallel 2，最大并发 2，不并行多套构建。回归设置 TAG_CH2_87003_FIXTURE=/out/replay，分包执行 ctest --output-on-failure -j1。

## 本地交付核对

```text
RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS
ACCEPTANCE_EVIDENCE_INTEGRITY: PASS
SKILL_SOURCE_PATH: /home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md
SKILL_ACTIVE_PATH: /home/robot/.agents/skills/tag-ch2-delivery/SKILL.md
SKILL_SOURCE_SHA256: 1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2
SKILL_ACTIVE_SHA256: 1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2
SKILL_POLICY_MARKER_FOUND: TAG_CH2_DELIVERY_EVIDENCE_POLICY_V1 TAG_CH2_ACCEPTANCE_INTEGRITY_POLICY_V1 TAG_CH2_ROS_RUNTIME_POLICY_V2 TAG_CH2_BOUNDED_RECOVERY_POLICY_V1
SKILL_CONTENT_MATCH: YES
SKILL_RUNTIME_ACTIVATION: manually read and applied
```
