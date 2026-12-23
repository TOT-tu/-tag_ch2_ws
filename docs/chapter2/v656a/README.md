# V6.56a 第二章论文数据包归档

[下载原始 ZIP](CH2_EXPERIMENTS_THESIS_BUNDLE_V656.zip) · [综合分析](CH2_EXPERIMENT_SYNTHESIS_FOR_THESIS.md) · [绘图建议](recommended_figures.md) · [校验值](SHA256SUMS)

这是 V6.56 数据快照的归档提交。162 局去重表、15 份表格（含去重表）、35 局绘图数据及其 36 条索引均在 ZIP 内。650016 同时用于两组比较。C0-N3 的种子按台账取 20264814，20264809 属于 B1-N2。650013 超时，仅保留探索轨迹及 terminal_failure_last_valid，未补造返航。两个说明涉及绘图选样，没有更改原始台账或结果。

## 校验与复建

在本目录使用 Python 3 标准库即可验证下载，无需启动 ROS。第二组命令仅供持有原件的归档环境复建。

```bash
sha256sum -c SHA256SUMS
python3 -B verify.py
```

```bash
work=$(mktemp -d)
python3 -B rebuild.py "$work/out"
python3 -B verify.py "$work/out/CH2_EXPERIMENTS_THESIS_BUNDLE_V656.zip"
```

复建以本提交所含历史表格及两份论文说明为输入。原包的 offline_heads 固定记录整理时 Algorithm、Explorer 和证据版本，并非归档提交或运行二进制版本。逐方法部署身份见 manifest.json 的 runtime。原件须按 TAG_CH2_V650、TAG_CH2_V653、TAG_CH2_V655 放在用户主目录下，使用原始 runs 结构。公开脱敏证据定位于 [证据快照](https://github.com/TOT-tu/TAG_CH2_V632_V633_EVIDENCE/tree/8716365383b27fee87b75aaba1024389de6e1436)，未经验证可直接替代本机原件。场景标定沿用 /home/robot/autonomous-exploration-demo-benchmark，版本 9dbf7bd869a9da5571c1b004a652e4b7988f348b，使用原冻结 worlds、navigation.yaml 与仓库起点定义。需要 NumPy、SciPy、OpenCV 和项目原 Python 环境。重建输出目录必须尚不存在。ZIP 文件时间戳可能不同，复建对比覆盖全部解压成员。

## 离线验收记录

|要求|入口与断言|结果及证据|
|---|---|---|
|A1 原包完整性|上方第一组命令，校验整包与 manifest 所列每个 SHA-256|PASS，165 个内容文件，另含清单|
|A2 数据身份|verify.py 验证唯一编号、主终点、区组种子、失败末图与轨迹阶段|PASS，162 局，145 成功，17 失败，36 条索引对应 35 局|
|A3 复建|第二组命令，rebuild.py 核对回执、里程计、地图双哈希、ROI 和地标资格，verify.py 对比成员字节|PASS，35 局各 12 窗口，两个 ROI 分别 39522 和 28527 格，166 个成员一致|

证据类型 REPORT_SUMMARY。上述测试均退出 0，证据为本目录原包及其内置清单。STATIC_REVIEW 覆盖归档文件与已跟踪的 v652、v654、v656 表格，scripts/eval49/pilot_roi.py、contracts.py 及 scripts/e2 的场景、配准、覆盖率与校准模块。原三段临时脚本已整理为 rebuild.py，连同 verify.py 和两份说明纳入本次提交。无仓外自写脚本依赖。真实原件与 benchmark 资源保持外置。无新增仿真、基础设施启动、Start、评测局或规划请求，不重新判定历史 ROS 资格。

RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS

ACCEPTANCE_EVIDENCE_INTEGRITY: PASS
