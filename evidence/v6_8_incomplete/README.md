# TAG_CH2 V6.8 · INCOMPLETE

2026-12-18 开发检查点，保留首轮代码和原始失败状态，未完成 R1，未部署。分支用途为备份和独立审阅。禁止作为正式实验冻结版本。

## 范围

基线为 Algorithm 7afbf09 和 Explorer ff99fda，文档同步后为 0248f35 与 ae977bb。inputs.sha256 列出直接保存的 15 个本地文件。入口为 scripts/e2/run_ch2_formal_bookstore.sh，包含三份新增 YAML、E2 配置与验证、E1 启动和门禁、核心测试与计时工具。现有 Explorer 与 Bookstore 世界仍由配套仓库提供，离线测试依赖 /home/robot 下的工作站路径。

## 验收记录

REPORT_SUMMARY。历史证据目录 /home/robot/TAG_CH2_V6_8_FOUR_MODE_AND_HORIZON_VERIFY_20261218。检查点没有重跑历史全套测试。

| 项目 | 状态 | 证据边界 |
|---|---|---|
| 核心 Debug | 历史 23/23 | 实际生产降层控制流穷举待补。附表只记录测试循环结果 |
| Python 全套 | FAIL | 历史 181 项中两项失败、一项错误。三处临时仓库需要核对新增 YAML |
| 本次离线子集 | FAIL | 四模式专项 5 项通过，T02b 通过参数数目检查后因临时仓库缺少 DP YAML 报错 |
| Adapter 与节点 | NOT_RUN | 待本版隔离 Jazzy 验证、生产入口及双节点读回、阻断与清理测试 |
| 回放和耗时 | PARTIAL | 待补 86209 回放、六局全批次分母及实采子图。附表仅为合成稠密矩阵单层计时 |

本次离线子集退出码 1，复现命令如下。

```bash
python3 -B -m unittest scripts.e2.test_v6_8_four_mode_entry_and_gate scripts.e2.test_ch2_formal_preflight.FormalPreflight.test_T02b_full_plancost_config
```

同步检查已确认 15 项已进入检查点索引且与工作树逐字节相同，Python AST、Shell 语法、YAML、JSON 和 git diff --cached --check 均通过。正式运行依赖全链和验收完整性尚未放行。

- RUNTIME_DEPENDENCY_GIT_COVERAGE: NOT_VERIFIED
- ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL
- REAL_ROS_VERIFIED: NOT_VERIFIED
