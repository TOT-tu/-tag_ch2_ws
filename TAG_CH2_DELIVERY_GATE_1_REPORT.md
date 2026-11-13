# TAG_CH2-DELIVERY-GATE-1 报告

状态：`COMPLETE（正式交付）`

门禁软件开发完成，且门禁自身G1—G4已全部实际通过。本阶段未修改第二章算法、现有正式测试、探索器源码或benchmark配置，未启动bookstore或提交真实导航Action。

## 文件结构与统一入口

```text
scripts/verification/
├── README.md
├── verify_stage.sh
├── verify_stage.py
├── stages/
│   └── diag2_json_closeout.json
└── tests/
    └── run_gate_self_tests.py
```

正式统一命令：

```bash
bash scripts/verification/verify_stage.sh --stage diag2_json_closeout
```

Shell入口检查Python断言环境并转交参数；Python主体验证配置、记录源码身份与内容指纹、构建、读取CTest JSON注册表、执行指定CTest、解析JUnit、核验专项结构化产物并生成`verification_result.json`。未指定阶段、阶段不存在或配置无效均返回非零退出码。

## 阶段清单

`diag2_json_closeout.json`声明：Debug构建；探索器、核心和ROS adapter三个包；四项强制CTest；E1-A、E1-B、E2三个专项用例；固定Jazzy镜像及镜像ID；受测内容指纹范围。

专项用例不是通过名称匹配判定：Oracle CTest必须先成功生成本轮独立build目录中的三个JSON，JSON CTest必须实际成功，门禁随后再次解析对应产物并逐字段检查CURRENT、raw Costmap硬失效、真实原因、身份失配`null`及无伪造版本字段。每个产物SHA-256写入机器报告。

新增阶段只需增加JSON清单。门禁先用`ctest --show-only=json-v1`确认强制测试注册，并验证注册命令来自本轮`/verification/build`或当前只读源码挂载，再逐项实际执行。

## 构建环境与证据绑定

- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`；实际ID与清单中的`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`一致。
- 配置：`CMAKE_BUILD_TYPE=Debug`、`BUILD_TESTING=ON`、`CMAKE_EXPORT_COMPILE_COMMANDS=ON`。
- 源码只读挂载；build/install/log位于仓库外的全新运行目录。
- CMakeCache确认Debug，编译数据库未发现`NDEBUG`；容器Python优化级别为0。
- 开始和结束均记录两个仓库HEAD、分支、工作区状态及受测源码、测试、CMake、门禁配置内容指纹。
- 运行期间指纹变化会产生`SOURCE_CHANGED_DURING_VERIFICATION`并返回非零；未提交修改本身不导致失败。

## G1—G4实际验收

| 项目 | 实际执行与结果 | 结论 |
|---|---|---|
| G1 正常通过 | 正式统一命令完成Jazzy Debug构建；4/4强制CTest、3/3专项用例通过；机器报告`PASS`、退出码0、起止指纹一致 | PASS |
| G2 缺失测试 | 隔离配置要求`fixture:does_not_exist`；注册表未包含该测试，报告`MISSING_REQUIRED_TEST`，退出码1 | PASS |
| G3 测试失败 | 隔离CTest实际启动确定性失败进程并返回7；JUnit/CTest记录失败，门禁退出码1 | PASS |
| G4 旧证据与变化 | 首次PASS后改变受测内容再次运行，测试执行计数由1增至2且新指纹不同；第三次在慢测试运行中修改受测文件，报告`SOURCE_CHANGED_DURING_VERIFICATION`并退出1 | PASS |

G1实际强制CTest：

- `test_tag_ch2_decision_cycle`；
- `test_tag_ch2_real_decision_oracle`；
- `test_tag_ch2_real_decision_probe_support`；
- `test_tag_ch2_currency_diagnostics_json`。

G1机器结果为：`required_tests=4`、`passed_tests=4`、`failed_tests=0`、`missing_tests=0`、`not_run_tests=0`、`required_cases=3`、`passed_cases=3`。

## 机器报告与真实证据位置

最终证据根目录：`/home/robot/TAG_CH2_DELIVERY_GATE_1_20261113`。

- G1：`g1_delivery/verification_result.json`及其`logs/`、JUnit和本轮JSON产物；
- G2—G4：`self_tests_delivery/self_test_summary.json`；
- 缺失测试：`self_tests_delivery/g2_result/verification_result.json`；
- 失败测试：`self_tests_delivery/g3_result/verification_result.json`；
- 两次独立PASS与运行中变化：`self_tests_delivery/g4_first_pass/`、`g4_second_pass/`、`g4_changed_during_run/`。

大型build/install/log与原始运行证据未加入Git。

## Skill与限制

`tag-ch2-delivery` Skill仅增加一段简短规则：存在阶段清单的代码任务正式交付前必须执行统一门禁并核对退出码、机器状态和当前内容指纹；文档类或无清单任务不机械运行无关ROS门禁。

当前限制：门禁只能证明配置声明的测试在当前内容上实际执行并满足结构化检查，不能自动证明断言设计或论文方法正确；当前只提供一个正式阶段清单；未实现Git Hook、GitHub Actions、分支保护、远程日志上传或增量缓存。

Git提交SHA、推送和最终工作区状态见正式交付回执。
