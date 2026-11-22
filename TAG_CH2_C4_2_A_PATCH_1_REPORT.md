# TAG_CH2-C4-2-A-PATCH-1

## 状态与基线

`C4_2_A_PATCH_1_IMPLEMENTED_AND_TESTED`

- 开发基线：`0f495b9a8557290c421c09dd6ae1bf4787137fb4`
- 探索器保持：`37db975e0ec26cba504a194b0d5dad2a22d6d012`
- 本阶段未启动ROS、Docker、Nav2或Explorer，Action提交数为0，Probe未重建。
- 历史`TAG_CH2_C4_2_A_REPORT.md`和已提交的来源清单未修改。

## P1：full证据异常分类

原实现统一捕获所有full复验异常，可能把明确的身份、内容、关系或SHA错误降级为结构验证通过。

修复后：

1. `--full-evidence-root`和`--probe`必须同时提供或同时省略；单边提供返回`FULL_EVIDENCE_PARAMETERS_INCOMPLETE`。
2. 只有验证器明确返回`PASS / FULL_EVIDENCE_VERIFIED / full_evidence_status=PASS`，才升级为full复验通过。
3. 只捕获`PermissionError`和`FileNotFoundError`，且必须带明确`filename`；失败路径必须位于声明的full evidence root，并且不得属于C1 Problem、C2 Context、C3 Dataset或L3 Qualification受保护目录。
4. 允许降级时记录异常类型、实际路径、原因和`EXTERNAL_EVIDENCE_INACCESSIBLE`分类。
5. 其他访问异常、来源路径无法确认、身份/SHA/关系/资格错误全部传播失败，不生成PASS来源清单。

历史M=2 full复验仍因以下文件权限不足而限定降级：

`/home/robot/TAG_CH2_C3_2_2_C3_VERIFY_20261121_REAL_01/run/batches/batch_d77dd6dc-a5e3-4039-9ef8-f6d40c31f076/batch_manifest.json`

实际状态保持：`STRUCTURE_VERIFIED / FULL_EVIDENCE_RECHECK_NOT_PERFORMED`。

## P2：输出目录保护

新增`validate_output_path()`，在任何目录创建或结果写入前执行：

- 使用`os.path.lexists()`拒绝既有目录、文件、符号链接及悬空符号链接，保留`OUTPUT_ALREADY_EXISTS`；
- 使用`Path.resolve(strict=False)`解析尚未创建的输出及既有符号链接路径组成部分；
- 输出等于或位于Problem、Context、Dataset、Qualification任一受保护目录内部时，返回`OUTPUT_INSIDE_PROTECTED_SOURCE`；
- 正常独立的新输出目录继续允许，检查本身不创建文件。

## 修改文件

- `scripts/c4/c4_2_risk_source_preflight.py`
- `scripts/c4/tests/test_c4_2_a_risk_source_preflight.py`
- `TAG_CH2_C4_2_A_PATCH_1_TEST_RESULT.json`
- `TAG_CH2_C4_2_A_PATCH_1_REPORT.md`

未修改C1/C2/C3验证器、C++风险模块、Probe、Graph门禁、历史来源或探索器。

## 测试

实际执行：

```bash
python3 -m py_compile \
  scripts/c4/c4_2_risk_source_preflight.py \
  scripts/c4/tests/test_c4_2_a_risk_source_preflight.py

python3 scripts/c4/tests/test_c4_2_a_risk_source_preflight.py \
  --problem <historical-problem> \
  --context <historical-context> \
  --dataset <historical-dataset> \
  --qualification <historical-l3-package> \
  --full-evidence-root <historical-evidence-root> \
  --probe <historical-probe> \
  --algorithm-repo /home/robot/tag_ch2_ws \
  --result TAG_CH2_C4_2_A_PATCH_1_TEST_RESULT.json
```

| 测试 | 结果 |
|---|---|
| P-T1 历史M=2来源及既有T1—T6回归 | PASS |
| P-T2 模拟full明确成功 | PASS |
| P-T3 外部证据权限不足及受保护来源对照 | PASS |
| P-T4 两类实质身份错误拒绝 | PASS |
| P-T5 full参数成对规则 | PASS |
| P-T6 8项输出目录保护场景 | PASS |
| P-T7 原始证据保护及A/B、关系、参数回归 | PASS |

P-T1和P-T7使用历史真实M=2来源进行离线回归；P-T2至P-T6的异常注入和临时目录场景为`SYNTHETIC_TEST`，不冒充新的真实来源认证。

原始C1/C2/C3/L3目录前后inventory一致；A/B地图内容ID、4条关系身份和冻结风险参数均未变化。

## 交付与遗留问题

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：生产预检、专项测试、小型结构化结果和补丁报告全部纳入Git，不依赖仓库外自编写脚本。

本补丁修复P1/P2，但不授予`C4_RISK_READY_A/B`。历史full复验仍受Batch文件权限限制；`risk_configuration_id`仍待后续C4-2-B定义和实现。是否关闭C4-2-A及授权下一阶段，等待GPT源码审查。
