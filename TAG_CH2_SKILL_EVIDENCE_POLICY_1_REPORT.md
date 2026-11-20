# TAG_CH2-SKILL-EVIDENCE-POLICY-1交付报告

## 1. 任务与基准

- 正式目标：`TAG_CH2_DELIVERY_SKILL_EVIDENCE_POLICY_UPDATED`
- 算法仓库基准：`1b1d77f6002619681e3e1b40fce263d74df1b96e`，分支 `main`
- 探索器仓库：`37db975e0ec26cba504a194b0d5dad2a22d6d012`，分支 `tag-ch2-dev`，未修改
- 修改范围：仓库维护的 `tag-ch2-delivery` Skill及本报告
- 证据等级：`STATIC_REVIEW`

本任务没有修改算法、测试、ROS配置或历史证据，没有运行ROS、Nav2、C3历史测试或无关构建。

## 2. 修改前状态与Skill来源

修改前仓库Skill与Codex发现的活动Skill SHA-256均为：

```text
cbb9da80690fbac0d874abcb9149875d73e4cd4205ddb7fda6f8ed46a1085d09
```

路径核查结果：

```text
SKILL_SOURCE_PATH = /home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md
SKILL_ACTIVE_PATH = /home/robot/.agents/skills/tag-ch2-delivery/SKILL.md
```

活动Skill目录是指向仓库Skill目录的符号链接；两个文件路径经 `realpath` 后均为规范源文件，
设备和inode也相同。当前可用Skill目录清单将 `/home/robot/.agents/skills`作为本地Skill根目录。
未在 `/home/robot/.codex/skills`发现独立的同名安装副本，也没有需要合并的用户修改。

## 3. 新增证据政策

在原有 `## 测试证据`之后局部新增 `### 重要阶段门禁的可核查证据归档`，策略标记为：

```text
TAG_CH2_DELIVERY_EVIDENCE_POLICY_V1
```

新增规则覆盖：

1. 关键算法、真实ROS、数据资格、跨进程、安全门禁及异常恢复等重要阶段需要最小充分的可核查证据。
2. 优先复用轻量证据；不机械要求每次新建证据目录、提交全部输出或重复历史构建。
3. 明确区分 `ORIGINAL_LOG`、`VERBATIM_EXCERPT`、`STRUCTURED_TEST_RESULT`和`REPORT_SUMMARY`。
4. 完整原始日志只在阶段明确授权且确有审查需要时入Git；大型产物和无关日志仍排除。
5. 证据必须绑定任务、命令、退出码、结果、源码/工作区、外部输入、环境、路径及适用时的摘要。
6. 保留 `STATIC_REVIEW`、`SYNTHETIC_TEST`、`REAL_ROS_VERIFIED`、`NOT_VERIFIED`等级边界。
7. 精简证据不替代实际测试、源码审查、独立复现、Git依赖覆盖或真实ROS验收。

另新增 `## Skill 有效版本自检`，要求正式交付核查规范源与活动路径、真实路径、SHA-256、
内容一致性、策略标记和运行时激活依据；无法确认加载机制时必须报告 `UNVERIFIED`。

## 4. 修改后身份与运行时读取

```text
SKILL_SOURCE_PATH = /home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md
SKILL_SOURCE_SHA256 = 38d4aebeac4ee1e1fcc9053b96c0de72e3f4f7faa9316c76f7a2e38b4952f2d1
SKILL_ACTIVE_PATH = /home/robot/.agents/skills/tag-ch2-delivery/SKILL.md
SKILL_ACTIVE_SHA256 = 38d4aebeac4ee1e1fcc9053b96c0de72e3f4f7faa9316c76f7a2e38b4952f2d1
SKILL_POLICY_MARKER_FOUND = true
SKILL_CONTENT_MATCH = true
SKILL_RUNTIME_ACTIVATION = EXPLICITLY_REREAD_IN_CURRENT_SESSION
```

修改后已从活动路径重新完整读取Skill，并在本次交付检查中实际应用其文档任务边界、证据分类、
显式暂存和运行依赖覆盖规则。因此上述激活结论仅表示当前会话已显式重读并使用新版内容，
不声称Codex存在未观察到的自动热加载机制；新会话仍应按Skill要求重新读取当前版本。

## 5. 验证矩阵

| 编号 | 检查 | 结果 | 证据 |
|---|---|---|---|
| V1 | YAML frontmatter合法 | PASS | `skill-creator/scripts/quick_validate.py`返回 `Skill is valid!` |
| V2 | 原有授权、Git安全、依赖覆盖、门禁、状态和推送规则保留 | PASS | 旧/新关键标记静态检索及完整差异审查 |
| V3 | A—G证据原则存在且与原规则一致 | PASS | 修改后Skill完整重读 |
| V4 | 策略版本标记可检索 | PASS | 标记位于Skill第95行 |
| V5 | 规范源SHA-256计算 | PASS | `38d4aebe...f2d1` |
| V6 | 活动路径及内容一致性核查 | PASS | realpath、设备/inode、SHA-256及 `cmp`一致 |
| V7 | 新版Skill重新读取状态如实记录 | PASS | 当前会话从活动路径完整重读；不声称自动热加载 |
| V8 | Git修改范围 | PASS | 仅Skill与本报告进入授权范围 |

文档结构、Markdown差异及暂存内容已用 `git diff --check`和缓存区完整差异检查复核，结果PASS。

## 6. Git运行依赖覆盖

```text
RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS
```

这是纯文档Skill更新。正式入口是仓库跟踪的Skill规范源；活动路径只是指向同一仓库目录的符号
链接，不是仓库外独立实现。必要新增内容仅为Skill与本报告，均纳入本轮显式暂存。不依赖仓库外
自编写脚本、ROS数据、构建产物或测试日志；`quick_validate.py`属于Codex系统提供的外部校验工具，
不是本项目运行依赖。

## 7. Git交付说明

本报告与Skill在同一个普通Git提交中交付，因此不能在不改变该提交内容及SHA的前提下把该提交
自身SHA写回报告。基准、目标仓库和分支已在本报告记录；提交后核验得到的完整本地/远程HEAD，
以及从已推送Git对象重新读取的Skill SHA-256，将在最终交付回复中给出。

正式交付后等待GPT审查，不自动进入C3-2.2-C，不启动真实ROS或Nav2。
