# TAG_CH2-E2-RUNTIME-EVIDENCE-CLOSEOUT-AND-CONFIG-FREEZE

状态：`COMPLETE_PENDING_GPT_REVIEW`

## 历史证据

R01、R02、R03 的 `runner_exit_diagnostics.jsonl` 均实际存在，但仍为 `root:root`、0600；当前用户无法读取，`sudo -n` 需要密码。本轮没有修改权限、覆盖原文件或重新启动 Bookstore。因此三份诊断均登记为 `INACCESSIBLE`，历史诊断结论为 `HISTORICAL_DIAGNOSTICS_UNRECOVERABLE`。历史 Manifest 中的大小和 SHA 被保留，但没有被错误地当作原文已交付。

核心 readiness 证据（Gate JSONL/Summary/Validation、初始和稳定 readiness、Benchmark 日志、退出状态、部署清单、清理验证）在既有证据仓库中完整可回读；统一索引区分 `PRESENT`、`INACCESSIBLE` 和 `NOT_PRODUCED_BY_DESIGN`。

## 受控 RMW 核查

未启动 Benchmark 的临时镜像检查容器中执行：

```bash
source /opt/ros/jazzy/setup.bash
python3 -c 'from rclpy.utilities import get_rmw_implementation_identifier; print(get_rmw_implementation_identifier())'
```

实际结果：`rmw_fastrtps_cpp`，退出码 0；`ROS_DISTRO=jazzy`，`RMW_IMPLEMENTATION` 环境变量未设置。临时容器使用 `--rm`，没有 Gazebo、Nav2、SLAM、Explorer 或 Action。该结果仅为 `REFERENCE_RMW_VERIFIED`，历史 R01—R03 仍为 `HISTORICAL_RMW_DIRECT_EVIDENCE=NOT_VERIFIED`。

## 配置与规范冻结

已更新：

- `TAG_CH2_ROS_RUNTIME_GUIDE.md`：新增 2026-12-04 Bookstore 成功配置、Persistent Gate 合同、RMW证据等级、证据权限预检、Pilot 启动清单和已知警告边界；G0—G8及180/30秒合同保留。
- 算法仓库 `AGENTS.md`：增加冻结配置复用、现场 RMW、原始日志可交付性和生产入口测试要求。
- Explorer 仓库 `AGENTS.md`：增加同等运行/证据规则；未修改 Explorer 生产源码。
- `.agents/skills/tag-ch2-delivery/SKILL.md`：增加原始证据可读性、SHA、远程回读、历史不可变和运行源码/文档 HEAD 区分规则。

实际 Skill 源路径与 active 路径 realpath 相同：`/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md`；修改后重新读取并核对内容。`SKILL_RUNTIME_ACTIVATION=UNVERIFIED`，后续新会话需重新加载。

算法文档提交：`e965f3a0ce90d31a4e592c3ed3c4d7bd629971a7`；Explorer 文档提交：`a5e0d1bbe9d3485ea03a37907742fbb5c52a8496`。Explorer runtime SHA 仍为 `7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1`。证据仓库最终提交及远程 `main`：`046140de9f4c651a96e71fd66d8256151ecd1a82`。

Skill source/active SHA-256（realpath 相同）均为 `17a48b34668b32e0a7575789dcb8a485eccb194fdc4eb0bfc37568c4828e637c`；策略内容已重新读取，运行时自动激活无法由当前会话机制证明，故保持 `SKILL_RUNTIME_ACTIVATION=UNVERIFIED`。

## 交付边界与结论

本轮未启动 Bookstore、Gazebo、Explorer，未发送任何 Action。核心 readiness 仍有效，但完整诊断证据不完整，且历史 RMW 无直接证据。建议状态：`PILOT_ENVIRONMENT_CONDITIONALLY_READY`，前提是正式 Pilot 启动前完成证据目录权限/UID/GID预检，并直接采集实际 RMW 与 runtime fingerprint。不得将本轮文档 HEAD 冒充 Explorer runtime SHA，也不得因本轮完成自动进入 Pilot。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮正式入口为运行指南、双仓 AGENTS、共享 Skill 和本阶段报告/JSON；无仓库外自编写运行脚本依赖。外部 Docker 镜像和历史原始证据路径及证据边界均已记录。
