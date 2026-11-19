# TAG_CH2-C3-2-2-B-CLOSEOUT-1交付报告

## 1. 状态与开发基准

- 状态：`COMPLETE`（以本报告所列离线门禁、证据归档和Git交付全部完成为准）。
- 算法仓库基准：`f7308d08e79ddcc0d32d7a81dcc43853f89cc4e7`，分支 `main`。
- 探索器仓库：`37db975e0ec26cba504a194b0d5dad2a22d6d012`，分支 `tag-ch2-dev`，本阶段未修改。
- 修改范围：Coordinator证据门禁、对应Python离线测试、attempt合同说明、本报告及轻量测试证据。
- 未修改C++、ROS adapter、Nav2、C1/C2输入、C3-2.1身份算法、ledger状态机或探索器源码。

## 2. F1可信失败门禁

`scripts/c3/c3_batch_coordinator.py`现仅允许 `NO_VALID_PATH`和 `TIMEOUT`在
`query_validity=L2_BASELINE_VERIFIED`且 `reference_cost=null`时作为可信失败提交。
`REFERENCE_DATA_INVALID`只表示参考数据无效，不能证明失败结果可信；该情况现在以
`FAILED_RESULT_NOT_TRUSTED`拒绝。

拒绝后保持原始request和已生成audit，不发布attempt、不执行后续关系；当前关系为
`RECOVERY_REQUIRED`，后续关系保持 `NOT_QUERIED`，重新运行不会自动重试。已经提交的前序
attempt语义未改变。

定向结果：

| 用例 | 验证内容 | 结果 |
|---|---|---|
| F1-N1 | `NO_VALID_PATH + REFERENCE_DATA_INVALID`被拒绝并保留原始audit | PASS |
| F1-N2 | `TIMEOUT + REFERENCE_DATA_INVALID`被拒绝并保留原始audit | PASS |
| F1-P1 | 可信 `NO_VALID_PATH + L2_BASELINE_VERIFIED + null` | PASS |
| F1-P2 | 可信Planner `TIMEOUT + L2_BASELINE_VERIFIED + null` | PASS |

## 3. F2 SUCCESS参考代价门禁

SUCCESS现在同时要求：参考代价为数值但不是bool、有限、`>= 0`，并且
`query_validity=L2_QUERY_VALID`。负数以 `SUCCESS_EVIDENCE_INVALID`拒绝；严格JSON编码继续以
`allow_nan=False`在证据落盘前拒绝NaN和Infinity；合法零代价保持允许。

| 用例 | 验证内容 | 结果 |
|---|---|---|
| F2-N1 | `reference_cost=-1.0`拒绝，audit保留且批次停止 | PASS |
| F2-N2 | NaN及Infinity均被严格JSON路径拒绝 | PASS |
| F2-P1 | `reference_cost=1.25`正常提交 | PASS |
| F2-P2 | `reference_cost=0.0`完成全部四关系并原值保留 | PASS |

## 4. F3正式证据归档

证据目录：`TAG_CH2_C3_2_2_B_CLOSEOUT_1_EVIDENCE/`

执行命令（实际目录参数对应下述C1/C2身份）：

```bash
set -o pipefail
bash scripts/verification/run_c3_2_2_b_checks.sh \
  <C1_problem_dir> <C2_context_dir> 2>&1 | \
  tee TAG_CH2_C3_2_2_B_CLOSEOUT_1_EVIDENCE/closeout_gate.log
```

实际退出码为0。C1 problem ID为
`2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`；C2 Context ID为
`3cfa9830e6b410c803c083dafffee0404227ab30b5fe1edf2e3ef20fa729d1bb`。

| 文件 | SHA-256 | 大小 | 说明 |
|---|---|---:|---|
| `closeout_gate.log` | `7e1f5b374c28aab01beff494e4ff5e83be7e73171d6e5ffbf4b95845d48e14c6` | 2402 bytes | 修复后最终完整门禁输出 |
| `previous_b_gate.log` | `3b404cf0b91990f39cef63bac44a96c654e2ffcc799fc447f51c5f449c08f39f` | 2091 bytes | 从 `/tmp/tag_ch2_c3_2_2_b/full_gate_final.log`逐字节复制；源/目标摘要一致 |

两份日志均为小型文本，已检查常见令牌、密码和授权字段，未发现凭据。机器清单见
`evidence_manifest.json`，复现与边界说明见 `reproduction.md`。

## 5. 回归结果

最终门禁日志对应当前待交付源码，结果如下：

| 测试组 | 实际结果 |
|---|---|
| F1/F2八个正反例 | 8/8 PASS |
| C3-2.2-B T1—T8 | 8/8 PASS |
| C3-2.1 T1—T10 | 10/10 PASS |
| C3-2.1 C1—C12 | 12/12 PASS |
| C3-2.2-A冻结请求与身份合同 | F1合法输入、6项字段篡改拒绝、T9—T11全部PASS |

T1保留四关系M²完整串行覆盖，T3实际使用两个进程竞争同一 `flock`，T5验证H0恢复失败，
T7验证查询意图后中断，T8验证发布后ledger提交失败。没有删除、跳过或弱化既有检查。
本轮仅修改Python，因此未重复宣称C++ Debug/CTest属于本轮验证。

## 6. Git运行依赖覆盖

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式入口为 `scripts/verification/run_c3_2_2_b_checks.sh`，其Coordinator、测试、C3合同说明、
本轮证据清单、复现说明和完整轻量日志均纳入本次显式暂存范围。C1问题和C2 Context属于
仓库外只读正式输入，其内容身份及严格loader要求已记录；本阶段没有依赖未记录的自编写
仓库外运行脚本。构建目录、大型ROS数据和无关 `/tmp`文件未纳入Git。

## 7. 资格边界与后续交接

```text
REAL_ROS_VERIFIED = false
M2_REAL_QUERY = NOT_VERIFIED
L3 = NOT_GRANTED
STRICT_ONLINE_MAP_COHERENCE = NOT_VERIFIED
```

本阶段证据类型为 `SYNTHETIC_TEST`，只关闭离线Coordinator门禁。C3-2.2-C仍需完成C2受控
执行入口与预绑定C3 request对接、当前C3 probe二进制身份核对、实际部署匹配的C2 Context、
真实Action/Costmap/H0恢复证据以及小规模真实关系验证。本阶段未实现且不会自动启动这些工作。

## 8. Git交付

正式提交SHA及远程HEAD在提交完成后由最终交付回复给出。本报告不以预填未来SHA替代Git事实。
