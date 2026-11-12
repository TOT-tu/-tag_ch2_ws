# TAG_CH2-D-Fix-3.2-C-REAL-VERIFY-R2 报告

## 结论

`BLOCKED_BY_SOURCE_ISSUE`。本轮没有修改算法或探索器源码，也没有启动 D-Fix 验证节点的真实规划 Action；因此 R2-3--R2-4 未执行。

## 已复用并核实的真实环境

- 算法 SHA：`b6b03e209b16deaaf8cbefdd6984d21608450185`；探索器 SHA：`43c2d60b926190d615670d38f7d765124f42b037`。
- 使用 `autonomous-exploration-benchmark:jazzy-harmonic` 的既定 X11、`/dev/dri`、NVIDIA runtime 容器配置，bookstore、SLAM、Nav2 与 `GridBased` 均启动成功。
- 只读源码挂载的 `/tmp/r2ws` Debug overlay 构建成功（`BUILD_TESTING=ON`）。原探索器作为唯一实例以 `autostart=false` 启动，并由既有 `frontier_exploration_ctl start` 正常开始探索及派发其自身 `NavigateToPose` 目标。
- 正式候选发布器启动并报告 `source_revision='43c2d60b926190d615670d38f7d765124f42b037'`。

## R2-2 阻断

`tag_ch2_real_decision_probe.launch.py` 的 `run_id` launch argument 使用字符串值传入参数文件，但 C++ 节点声明 `run_id` 为整数。实际启动失败日志为：

```
real decision probe startup failure: parameter 'run_id' has invalid type:
Wrong parameter type, parameter {run_id} is of type {integer}, setting it to {string} is not allowed.
```

节点在订阅/冻结前退出，故无法取得预检查所需的真实候选、联合快照、冻结身份和零查询审计 JSON。该问题属于验证节点 launch/参数接口，不可通过放宽 currency、来源或 Admission 规则绕过；按指令未自行修复。

## Action 职责与停止

原探索器的既有 `NavigateToPose` 在本轮获授权并实际运行。验证节点未启动成功，故没有提交 `ComputePathToPose`，也没有向探索器派发 D-Fix-2 结果。最后已通过 `frontier_exploration_ctl stop` 发出立即停止请求，返回 `accepted=true, scheduled=false`。

## 证据与后续

- 外部原始证据：`/home/robot/TAG_CH2_D_FIX_3_2_C_REAL_VERIFY_R2_20261112`。
- 关键文件：`precheck/probe.log`、`precheck/control_start.log`、`runtime/explorer.log`、`runtime/build.log`、`runtime/control_stop.log`。
- 最高真实等级：无（`NOT_VERIFIED`）；严格地图同源仍为 `NOT_VERIFIED`。

需经审查后修复 `run_id` 参数类型适配，再重新执行 R2 预检查；不得据此进入 D-Fix-3.3。
