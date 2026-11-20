# TAG_CH2-C3-2-2-C2-G1-CLOSEOUT-1

任务：`TAG_CH2-C3-2-2-C2-G1-CLOSEOUT-1`

状态：`COMPLETE（正式交付，等待GPT源码审查）`

目标状态：`C3_2_2_C2_G1_CLOSED`

## A. F1：统一门禁退出码传播修复

原 `run_checks()` 只依次执行命令并返回最后一个子命令的状态；在中间测试失败、后续 C1 回归成功时，
失败可能被覆盖。

现已改为显式记录三个强制步骤：

```text
PYTHON_COMPILE
G1_TESTS
C1_REGRESSION
```

Python编译失败立即阻断后续步骤；G1失败后仍执行C1回归，但保留首个非零退出码；C1失败在此前无失败时
成为总退出码。每步均写入实际 `exit_code` 和 `PASS/FAIL/NOT_RUN`，结构化结果只有三步全部成功时才为
`status=PASS`。

## B. F2：故障注入测试

实际命令：

```bash
python3 scripts/verification/test_c3_2_2_c2_g1_gate_status.py \
  --problem <C1_PROBLEM> --context <C2_CONTEXT> \
  --result /home/robot/TAG_CH2_C3_2_2_C2_G1_CLOSEOUT_VERIFY_20261120/gate_failure_injection_result.json
```

测试使用隔离临时 PATH 桩，不修改正式测试和历史回归。每个场景均实际启动统一门禁进程，检查进程退出码、
结构化结果步骤状态及日志中的桩输出。

| 场景 | 注入步骤 `(Python,G1,C1)` | 实际门禁码 | 结果 |
|---|---:|---:|---|
| GATE-N1 | `(0,77,0)` | `77` | PASS：G1 FAIL，C1 PASS，失败未被覆盖 |
| GATE-N2 | `(0,0,51)` | `51` | PASS：C1 FAIL，整体失败 |
| GATE-P1 | `(0,0,0)` | `0` | PASS：三步全部 PASS |

故障注入结构化结果 SHA-256：
`13e92322baad0a67916b4a4029fb48a4fadd34d6c19a174bd8f9d37c1ea2b61f`。

## C. F3：正式门禁

实际正式命令：

```bash
bash scripts/verification/run_c3_2_2_c2_g1_checks.sh \
  /home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02/problem_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478 \
  /home/robot/TAG_CH2_C2_3_VERIFY_20261117/run/contexts/reference_context_3cfa9830e6b410c803c083dafffee0404227ab30b5fe1edf2e3ef20fa729d1bb \
  /home/robot/TAG_CH2_C3_2_2_C2_G1_CLOSEOUT_VERIFY_20261120/verification_result.json
```

实际总退出码：`0`。结构化步骤：

```text
PYTHON_COMPILE: 0 / PASS
G1_TESTS:       0 / PASS
C1_REGRESSION:  0 / PASS
```

正式结果：

- G1 T1–T8：PASS。
- C3-2.1 T1–T10、C1–C12：PASS。
- C3-2.2-A合同测试：PASS。
- C3-2.2-B T1–T8、F1/F2：PASS。
- C3-2.2-C1 T1–T8：PASS。
- Python编译与Jazzy接口兼容检查：PASS。

本轮未重新运行未被门禁调用的历史ROS实验，未将旧结果冒充本轮回归。

## D. F4：测试证据

提交的结构化结果：

- [CLOSEOUT结构化结果](/home/robot/tag_ch2_ws/TAG_CH2_C3_2_2_C2_G1_CLOSEOUT_1_TEST_RESULT.json)
- SHA-256：`a95a6c20aa7900b2f5f80a5f751bebdf58be2774a149914cc2def70ed9f278b0`
- 正式门禁结果原件：`/home/robot/TAG_CH2_C3_2_2_C2_G1_CLOSEOUT_VERIFY_20261120/verification_result.json`
- 正式结果原件SHA-256：`105863213dce22b01338e5fb01c39c02de2c041cd2426637afb081e37668e653`
- 完整日志：`/home/robot/TAG_CH2_C3_2_2_C2_G1_CLOSEOUT_VERIFY_20261120/verification_result.log`
- 完整日志SHA-256：`4121e85273ef1a9e841f0714889ad8b92404237cb27b80051e992ccfe876ae1b`
- 证据类型：`STRUCTURED_TEST_RESULT`；完整日志类型：`ORIGINAL_LOG`。

环境身份：ROS 2 Jazzy，镜像
`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。

## E. 运行依赖与边界

```text
RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS
REAL_ACTION_SUBMITTED = false
REAL_ROS_VERIFIED = false
M2_REAL_QUERY = NOT_VERIFIED
L3 = NOT_GRANTED
```

本轮仅新增/修改统一门禁、故障注入测试、结构化证据和报告；未修改 G1 proof、Coordinator、attempt 发布
主体、C++ Action执行器、受控probe、C1/C2历史证据或探索器。正式门禁脚本与故障注入测试均纳入本次Git提交；
Docker镜像、固定问题、Context和完整日志作为已记录身份的仓库外输入/环境保留。

## F. G2交接

G2前置事项仍为：实际Docker/容器身份核查、正式probe构建、Planner及动态库身份检查、新Controlled Context、
零Action部署验证，以及查询前资格和部署证据的长期保存与SHA绑定。本轮不实现这些功能，不发送真实Nav2
Action，不进入G2/G3。

## G. 测试证据SHA-256勘误记录

- 勘误任务：`TAG_CH2-C3-2-2-C2-G1-HASH-ERRATA-1`。
- 原报告记录：`18b14427e1b264d21e15d9a77dcd47dc1ada76d3b99727bd185d4dc474301de3`。
- 更正后SHA-256：`a95a6c20aa7900b2f5f80a5f751bebdf58be2774a149914cc2def70ed9f278b0`。
- 本地文件SHA-256：`a95a6c20aa7900b2f5f80a5f751bebdf58be2774a149914cc2def70ed9f278b0`。
- Git正式对象SHA-256：`a95a6c20aa7900b2f5f80a5f751bebdf58be2774a149914cc2def70ed9f278b0`。
- 字节一致性：`true`；`cmp`返回0，且 `git diff HEAD -- TAG_CH2_C3_2_2_C2_G1_CLOSEOUT_1_TEST_RESULT.json` 为空。
- 差异调查：旧摘要仅在本报告历史引用中出现；当前Git可追溯对象和仓库外正式原件均未发现对应旧JSON字节版本，具体产生时点为 `ROOT_CAUSE_NOT_DETERMINED`。本次确认是报告元数据引用错误，不是当前证据文件被测试后修改。
- `ORIGINAL_TEST_EVIDENCE_MODIFIED = false`。
- `TESTS_RERUN = false`；本轮仅执行SHA、字节、引用和Git范围核查。
- `ALGORITHM_SOURCE_MODIFIED = false`。
- 原始结构化测试证据、G1算法源码、测试脚本、C1/C2证据及探索器均未修改。
