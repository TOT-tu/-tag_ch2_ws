# TAG_CH2-E2-DEPLOYMENT-MANIFEST-FIX-AND-BOOKSTORE-PILOT-V2-R1

状态：`COMPLETE_PENDING_GPT_REVIEW`

## 阶段A：部署身份修复

上一轮错误来自 Manifest 生成参数把
`libfrontier_exploration_ros2_node.so` 同时作为
`expected_explorer_executable` 和 Explorer critical artifact。实际生产 Launch
入口是 `frontier_exploration_ros2/lib/frontier_explorer`，共享库只是 Node 动态库。
历史生成命令未能从原始记录完整恢复，记为
`HISTORICAL_GENERATION_COMMAND_NOT_VERIFIED`；本轮生成器命令已保存于
`DEPLOYMENT_FIX/manifest_generation_command.txt`。

本轮修改并提交了 `scripts/e1/create_deployment_manifest.py` 与
`scripts/e1/runtime_guards.py`：生成器拒绝 executable/library 同路径、重复
artifact、错误 executable 角色、非可执行文件和错误安装布局；运行时校验同时拒绝
重复 artifact、缺少主 executable/Node library、错误 Launch 布局、哈希或嵌入
revision 不一致。没有删除 SHA、`/proc/<pid>/exe` 或动态库加载检查。

实测结果：

| 检查 | 结果 |
|---|---|
| 正确 Manifest | `MANIFEST_VALID` |
| 错误 executable=library | `MANIFEST_ROLE_MISMATCH` |
| executable/library 同路径 | `MANIFEST_ROLE_MISMATCH` |
| 重复 critical artifact | `MANIFEST_DUPLICATE_ARTIFACT` |
| Launch executable 不一致 | `MANIFEST_ROLE_MISMATCH` |
| 无仿真 E2/E1 Preflight | `PASS`，runtime_started=false |
| Explorer `/proc/<pid>/exe` | `PASS` |
| Explorer Node library loaded | `PASS` |
| TAG_CH2 executable identity | `PASS` |

隔离身份测试实际记录了 `/proc/<pid>/exe` 和 `/proc/<pid>/maps`，未启动
Gazebo、Bookstore、Explorer Start 或任何 Action。镜像为
`autonomous-exploration-benchmark:jazzy-harmonic`，ID 为
`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。

## 构建与回归

新生产源码 SHA：`d27b60254f8a8f9c621d53537e07da785064ab68`；Explorer 生产源码
SHA：`5c62a42d695e2d299880198d0218644b0c80c78e`。Jazzy Debug 三包构建成功，
`NDEBUG` 未出现在三个 `compile_commands.json`。最终 CTest：Explorer 9/9，
Path Refinement 16/16，ROS adapter 22/22 适用测试通过。两个依赖仓库外历史
C4 证据的测试未纳入适用集合，未被冒充 PASS。

## Git

本阶段部署修复已提交并推送至 `origin/main`（见算法仓库提交历史）；本报告和
Pilot 结果文件属于同一 R1 交付批次。生产运行依赖脚本均已纳入 Git；Docker、
ROS Jazzy、外部 benchmark 和真实运行原始日志属于已记录的外部依赖/证据。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`
