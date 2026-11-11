---
name: tag-ch2-delivery
description: 用于TAG_CH2第二章代码开发阶段完成后的Git安全检查、测试证据整理、正式报告、提交及GitHub推送。仅在用户授权阶段交付时使用。
---

# TAG_CH2 阶段交付

仅在当前任务明确要求 Git 阶段交付时使用本 Skill。授权只覆盖当前任务；不得提交、推送或整理其他任务的修改，也不得把读取仓库规范视为交付授权。

## 文件选择

纳入当前阶段的正式源码、必要构建与配置、正式测试、阶段报告、必要的小型 CSV/JSON 证据，以及重要接口和开发说明。原则上排除 `build/`、`install/`、`log/`、编译产物、缓存、大型 ROS bag、大规模原始日志、敏感凭证及无关文件。逐项判断未跟踪文件，不按扩展名粗略排除有效报告或小型证据。

## 提交前检查

先执行并审查：

```bash
git status --short
git diff --stat
git diff
```

确认实际修改范围、全部未跟踪文件、已有用户修改和测试证据。使用明确文件路径执行 `git add`，不得使用无差别的 `git add .`。暂存后执行：

```bash
git diff --cached --stat
git diff --cached
git diff --cached --check
```

必要时完整读取暂存区差异。不得处理当前任务之外的已有修改。

## 测试证据

记录实际执行的测试、命令、结果和证据位置，明确区分：

- `STATIC_REVIEW`
- `SYNTHETIC_TEST`
- `REAL_ROS_VERIFIED`
- `NOT_VERIFIED`

完整日志原则上保留在本地；正式报告保存关键结果、复现命令和证据位置。不得用旧结果或合成结果冒充本次真实验证。

涉及 ROS adapter 的交付，必须检查是否使用项目规定的 ROS 构建环境（见 `TAG_CH2_BUILD_ENV.md`）。若未使用或无法核实，ROS adapter 结果必须明确标记为 `NOT_VERIFIED`；不得将宿主机缺失 Nav2/ROS 依赖误报为源码构建失败。

## 提交与推送

提交说明包含任务编号。使用普通 `git push`，不强制推送、不重写历史，不擅自执行 `git reset --hard` 或 `git clean`。推送失败时保留已成功状态并报告原因；推送后核对本地 HEAD、上游分支和远程 HEAD。

## 最终交付

报告任务编号、完成状态、修改功能、修改文件、测试结果、未解决问题、阶段报告路径、GitHub 仓库与分支、完整提交 SHA、推送状态、工作区状态及是否具备下一阶段条件。两个仓库都有修改时分别报告完整 SHA。Git 提交成功不等同于 GPT 验收通过。
