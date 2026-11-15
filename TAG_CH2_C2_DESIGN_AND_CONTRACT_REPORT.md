# TAG_CH2-C2-DESIGN 阶段报告

本轮交付范围为 **C2技术设计与C阶段数据合同V1.1**，不是C2实现。文档验收：`STATIC_REVIEW / PASS`；运行能力及新接口：`TO_VERIFY_IN_C2`。未执行ROS实验、规划Action、构建或算法测试，不生成参考矩阵。正式Git交付完成与完整提交SHA在提交、推送后核对，并记录于最终交付回复。

## 1. 基准、核查资料与修改文件

开始时算法仓库main本地/远程均为 `c50e1049e3edc5b8adf999c3135081d892119a4b`；探索器tag-ch2-dev本地/远程均为 `37db975e0ec26cba504a194b0d5dad2a22d6d012`，双仓工作区干净。适用AGENTS和共享Skill已读取；Skill生效路径为 `/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`，本轮不修改规范或Skill。

核查了V1、C1格式、C0可行性报告、C0-CLOSEOUT-1报告及C1正式报告；源码核查包括：

- `src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/` 与 `src/tag_ch2_ros_adapter/src/` 下的 fixed_problem_io、planner_query_contract、planner_action_executor、map_adapter hpp/cpp，以及 fixed_problem_exporter.cpp。
- `scripts/verification/validate_c1_problem.py`、C1 Launch、adapter CMake与 fixed_problem_io/planner_query_contract/planner_action_executor 相关测试，以及核心统一代价接口。
- 仓库外C0收尾脚本 `run_closeout.py` 的GetCostmap、ClearEntireCostmap、进程组清理与摘要机制，只读核查，未运行或修改。

本轮仅新增以下三份Markdown：

| 文件 | 内容 |
|---|---|
| [数据合同V1.1](TAG_CH2_C_STAGE_DATA_CONTRACT_V1_1.md) | 身份、双地图、基准、风险来源、数据资格和文件责任 |
| [C2技术设计V1](TAG_CH2_C2_TECHNICAL_DESIGN_V1.md) | 已有/新增接口、状态机、失败门禁及C2-1/2/3任务 |
| 本报告 | 来源核查、设计取舍、静态验收与交付边界 |

V1、C1格式、历史报告、生产代码、测试、门禁、探索器、Nav2与benchmark均保持不变。

## 2. V1→V1.1变更与兼容性

保留V1的固定问题、规划路径参考代价而非理论最优、统一代价、M²有向边、失败不补启发式、无风险不补零、同题公平比较、5—10题流程预实验和严格地图同源未验证边界。

新增 `reference_context_id` 和L0/L1/L2/L3/INVALID，把“环境建立”“每查询同基准”“完整参考数据有效”分开。L3留给C3/C4，不追溯升级C0 F2，不关闭OI-01/OI-02。数据类型保留u64十进制字符串、有限JSON和CSV空字段+状态规则。

C1 schema 1、problem_id算法及目录字节不变。实际manifest没有V1建议的validity_level，实际planner配置是声明而非Nav2运行实值；V1.1通过独立派生context报告新资格，不回写C1。source_identity继续作为运行溯源，与语义problem_id分开核验。

## 3. 主要设计决策及理由

推荐架构为：只读C1严格校验→无损二进制OccupancyGrid/固定TF→独立Nav2 Planner（Static→Inflation）→运行参数/实现认证→实际完整H0→单在途查询→终态/清理确认→后地图差分→ClearEntireCostmap→两次完整H0恢复确认。

双Costmap分别保留：C1原raw用于原环境证据及A口径输入；C2实际master生成M0/H0。使用同一新内容哈希口径及各自独立geometry比较，无法空间对应时标不可比，不填零差分。A保留在线风险来源但有跨环境外推限制；B为受控一致输入变体。建议保留两者，先做差异与一致性检查，主实验选择留待审定。

context_id使用C1相同canonical编码规范，对problem_id、受控Occupancy内容ID、H0、typed完整运行参数ID、规划器/依赖/控制器实现ID、地图构造及查询恢复政策计算SHA-256。内容、文件摘要和运行时间分开；实际参数值、固定TF、端点绑定、时间及恢复政策参与身份，随机domain/PID/GID只作审计。不得以GridBased名称代替完整配置。

H0来自实际稳定Costmap，不来自C1raw。每次提交消费新的H0核验凭据；允许已识别NavFn内部起点清格，但不允许跨查询累积。清图空响应、单次匹配或等待固定时长均不能放行。清理未确认时禁止清图及下一条查询；持续tick到终态或有界停止，恢复失败不移动H0。

## 4. 已有能力与待开发接缝

实际 `load_problem()` 返回验证后的dict，不返回完整bin/manifest/planner描述；需包装并重新绑定实际读入字节。`export_fixed_problem()` 是写出接口，没有C++离线loader。未发现现成的C1bin地图发布端，不能将C0的PGM map_server描述成已有无损加载器。

原 `PlannerActionExecutor::start()` 接受在线PlannerQueryRequest；结果适配依赖真实JointDecisionSnapshot。C1文件没有还原该在线对象的API。因此设计提出显式controlled请求分支，复用同一transport/生命周期与纯路径/代价校验，不传空snapshot，不伪造正式候选来源，不另写Python Action客户端。该接缝仍为待实现提案，不冒充现有API。

GetCostmap/ClearEntireCostmap可复用已验证服务；受控namespace名称、归属发现、完整参数认证、H0内容格式和派生context验证器需新封装。异步service与Action回调串行运行，before_submit只消费准备好的凭据，不阻塞ROS回调。

## 5. 历史证据适用范围

C0使用benchmark自带my_map，不能认证为历史bookstore地图；F1成功不抵消F2失败。C0-CLOSEOUT-1在该地图/固定NavFn配置下实际四次规划，B→C的NavFn起点格(117,141)、index37482发生67→0，每次清图后两次完整M0相等，读间隔至少0.4s。该证据支持优先使用既有服务恢复，不能证明C1地图也必然恢复。旧摘要是canonical JSON全数组哈希，与新costmap_content_v1不混比。

C1 run6105固定问题 `2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`，M=2、K_eff=2、四条有向关系，两张图各203×138，生产逐字节回读通过。证据支持只读加载，不证明严格在线地图同源或C2环境已建立。原目录及历史报告均不改动。

## 6. 后续任务边界与待审定项

| 阶段 | 预计工作/文件范围 | 最小验收（未来执行） |
|---|---|---|
| C2-1 | scripts/c2加载/地图/监督/context；新validator、专用配置、测试及必要安装注册 | E1—E7：严格加载/无损地图/隔离/身份/清理；run6105建立L1，零Action |
| C2-2 | controlled query/service/probe新接口；executor最小来源分支与必要纯结果helper；测试/CMake/Launch | Q1—Q8：端点、单在途、超时/迟到/不确定提交、恢复阻断、B3回归；两条不同起点真实关系 |
| C2-3 | 最小资格运行/检查工具、必要配置及报告，原则上不改冻结接口 | R1—R6：原四条关系、逐查询H0/配置/恢复、context复核与安全退出；只输出资格样本 |

具体接口签名、预计文件和每项断言见技术设计§3—7，以上测试均为计划，**本轮没有将其标为PASS**。C2不生成reference_matrix.csv；即使四边恰好覆盖M²也不自动授予L3。

待ChatGPT审定：受控请求分支的最小修改范围；原地图时间直接发布及初始仅支持零yaw/z政策；实际namespace服务/master归属的认证办法；C1地图上的恢复等待/期限；A/B主实验口径及环境差异准入标准。运行时不兼容必须保留证据并停下审查，不静默改时间、旋转、端点或H0。工程设计可实施不等于科学有效性已证明。

## 7. 本轮实际文档验收

证据类别全部为 `STATIC_REVIEW`。可重复文件检查命令为 `python3 /home/robot/TAG_CH2_C2_DESIGN_STATIC_REVIEW_20261115/review_documents.py`；输出为该目录的 `review_result.json` 和 `review_execution.log`。语义项另外逐段对照上文来源审阅，文件脚本检查不能代替语义审查。

| 编号 | 文档验收项目 | 实际结果 / 核对位置 |
|---|---|---|
| CD-V1 | V1有效条款保留 | PASS；V1.1§1、5—9对照原V1，原文件未改 |
| CD-V2 | C1 schema 1兼容 | PASS；V1.1§1/8及设计§2，原格式/loader未改 |
| CD-V3 | C0恢复证据引用准确 | PASS；报告§5对照C0收尾报告§3—6，未跨地图推广 |
| CD-V4 | 双Costmap明确分离 | PASS；V1.1§2/6及设计§4，各自摘要/几何/风险来源 |
| CD-V5 | context_id可实现 | PASS；V1.1§3定义输入、编码、子ID及来源，运行实现待C2 |
| CD-V6 | 每查询H0与恢复失败阻断 | PASS；V1.1§4及设计§5—6，不以服务成功代替恢复 |
| CD-V7 | Action终态与清理 | PASS；同上，未确认不清图/放行，持续tick且有界 |
| CD-V8 | C2-1/2/3可拆分 | PASS；设计§3—7，新增/复用、文件、接口、测试和Git边界明确 |
| CD-V9 | 地图同源仍未验证 | PASS；V1.1§5保留NOT_VERIFIED及OI-01/OI-02，不修改台账 |
| CD-V10 | 不提前宣称C3/C4有效 | PASS；V1.1§5/7—9及设计§7—8，L3仅为后续目标 |

附加检查：三份Markdown的本地链接、标题/代码围栏、行尾空白、引用现有符号及保护文件字节检查通过；暂存差异仅这三份文档。无需本轮Debug/CTest/ROS门禁，未运行的未来测试没有用旧PASS替代。C2运行、参考矩阵与真实严格同源继续 `NOT_VERIFIED` / `NOT_GENERATED`。

## 8. Git交付与停止点

用户授权本轮文档交付；显式暂存三份新文档，检查cached diff及空白后普通提交/推送main，不强推、不重写历史。提交后以 `git rev-parse HEAD`、`git ls-remote origin refs/heads/main` 和双仓 `git status --short` 核对；完整SHA在最终回复给出，避免将基准SHA冒充本报告提交。可用 `git log -1 --format=%H -- TAG_CH2_C2_DESIGN_AND_CONTRACT_REPORT.md` 定位报告所属提交。

设计与合同待用户及ChatGPT审查；不自动开始C2-1、不执行Nav2查询、不进入C3。
