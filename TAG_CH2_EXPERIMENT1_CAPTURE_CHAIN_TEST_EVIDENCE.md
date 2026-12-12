# TAG_CH2 Experiment 1：Capture Chain 测试证据

任务：`TAG_CH2-EXPERIMENT1-CAPTURE-CHAIN-OFFLINE-IMPLEMENTATION`

## 测试矩阵

| 测试 | 命令 | 结果 | 证据类型 |
|---|---|---|---|
| 独立 Capture Chain 专项 | `PYTHONPATH=scripts/experiment1 python3 -m unittest -v scripts/experiment1/test_capture_chain.py` | `Ran 12 tests ... OK` | `SYNTHETIC_TEST` |
| 历史 Problem 审计回归 | `PYTHONPATH=scripts/experiment1 python3 -m unittest -v scripts/experiment1/test_audit_historical_problems.py` | `Ran 3 tests ... OK` | `SYNTHETIC_TEST` + `STATIC_REVIEW` |
| Shell 语法 | `bash -n scripts/experiment1/run_experiment1_capture.sh` | PASS | `STATIC_REVIEW` |
| Python 编译 | `python3 -m py_compile scripts/experiment1/experiment1_capture_chain.py scripts/experiment1/experiment1_problem_selector.py scripts/experiment1/test_capture_chain.py` | PASS | `STATIC_REVIEW` |
| Bookstore 离线预检 | `run_experiment1_capture.sh --offline-preflight --scene bookstore ...` | PASS，所有运行计数 0 | `SYNTHETIC_TEST` + `STATIC_REVIEW` |
| Corridor 离线预检 | `run_experiment1_capture.sh --offline-preflight --scene corridor ...` | PARTIAL，起点未验证，所有运行计数 0 | `SYNTHETIC_TEST` + `STATIC_REVIEW` |
| 真实执行闸门 | `run_experiment1_capture.sh --real-execution-authorized --scene bookstore` | exit 3，`REAL_EXECUTION_NOT_ENABLED_IN_THIS_TASK` | `SYNTHETIC_TEST` |

## 重要断言

- M=2/3/4/5/6/7/8/12 的 `H_eff=min(8,M)`；
- relation 数量为 M²、反向边存在、前沿自环不存在；
- 第二个选择必须使用不同 Candidate Batch；
- 结果字段全部改变后，选择输出不变；
- 失效身份和错误 C2 Context 实际触发预期拒绝；
- 归档初始化只创建合同目录和全零计数，不启动外部进程。

## 证据边界

本文件记录的是当前源码上的离线测试，不是原始 ROS 日志，也不是 `REAL_ROS_VERIFIED`。`/tmp/e1_bookstore_preflight_final.json` 和 `/tmp/e1_corridor_preflight_final.json` 是临时结构化输出；可由命令重复生成。没有大型原始日志、bag、构建产物或外部自编写运行脚本需要提交。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（提交前以显式暂存清单复核）。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`：报告只把实际执行的离线断言标为 PASS，并保留 Corridor、完整 C2/C3、真实 ROS 和样本资格的未验证状态。
