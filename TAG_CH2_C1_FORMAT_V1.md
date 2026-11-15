# C1 固定问题格式 schema 1

导出入口 `export_fixed_problem()` 只接受现有接口形成的非空 ROS 冻结 bundle、冻结时 CURRENT 观察及匹配的解析配置。它重建并核验 bundle 身份，不读取最新 Store，不执行 Action。原始来源仍按 NOT_VERIFIED 地图同源保存。

目录包含 manifest、两张地图的独立元数据、两个原始单字节行主序二进制文件、最终候选/机器人 JSON、M² 条有向关系 CSV、解析查询配置、声明规划器配置与校验报告。int8(-1) 和 uint8(255) 的字节都为 0xff，类型由各自 metadata.encoding 区分。每张地图独立保存尺寸/分辨率/原点/quaternion/frame；ROS header/load/update 时间、ROS 接收时间、steady 接收时间和接收/内容版本分别保存，纳秒用十进制字符串。

候选顺序来自 CandidatePoolSnapshot，candidate_id 是 v1..vM；source_index 是上游索引。节点 0 是相同池中的冻结机器人。CSV 的 yaw、端点和 heuristic 全由 build_frozen_planner_query 生成，不在导出器内计算。配置 JSON 来自 FrozenQueryConfiguration 实值，并核对 joint 的实际 cost/risk 配置。Planner 声明身份不构成完整 Nav2 运行参数认证。

problem_id 的规范化和哈希由 `validate_c1_problem.py` 单一实现：

1. 按 loader 的 content 对象字段集组合两张地图的完整文件 SHA-256、各自 geometry/frame/quaternion、有序最终候选、机器人 x/y/yaw/frame、有序 CSV 关系、查询配置与规划声明配置。
2. 排除 source_identity、接收/消息时间、源版本诊断、输出路径、创建时间和校验报告。配置中的 local_parameter_version 是解析配置派生指纹，仍保留。候选节点的 source_version_metadata 不参与内容身份，仍在文件中保存和校验。
3. 所有浮点数有限；身份输入将 binary64 转为大端 16 位 hex 的 `{"__c1_f64__":"..."}` 对象，正负零规范为正零。其他整数保留整数，null 保留 JSON null，数组顺序保留。
4. 对规范对象使用 UTF-8、ensure_ascii=false、sort_keys=true、紧凑分隔符的 JSON 编码，再计算 SHA-256。对象字段按键排序，字符串保留其 UTF-8 内容，不做 Unicode 正规化。schema=1 固定输入版本。

源运行身份（含大于 2^53 的 u64）以十进制字符串完整保存；它与各文件交叉核对，但与语义内容 ID 区分。普通小规模节点编号/数组索引和数量使用 JSON 整数。JSON 禁止重复 key、非有限值及 NaN/Infinity 常量。CSV 使用 UTF-8、标准引号规则、classic locale、17 位浮点精度。

manifest 记录七个数据文件的 SHA-256，不记录自身哈希。validation_report 不参与内容身份。离线 loader 检查文件、类型、地图字节、候选顺序、M² 覆盖、端点/yaw/收益/heuristic、配置 canonical/FNV 指纹、来源身份和 problem_id，重新加载完整原始字节和元数据。

C++ 导出器在发布前和发布后都重新打开数据文件，将两张地图逐字节与仍保留的冻结 grid 比较，将地图/候选/机器人/配置 JSON 及查询合同 CSV 与原对象生成的内存表示逐项比较。只有该只读回读及独立 Python 校验都成功才返回 success；节点审计记录 `frozen_roundtrip_verified=true`。

发布先写私有 `.staging_XXXXXX`，执行同一验证器；通过后 fsync 文件和目录，用 Linux renameat2(RENAME_NOREPLACE) 原子发布 `problem_<id>`，数据文件只读。重复导出只有在现有问题通过验证、全部数据哈希和源身份相同时返回 existing；同一语义 ID 但不同来源数据不覆盖，明确报错。异常清理本次 staging；进程被硬中断时可能留下隐藏 staging，但不会成为有效正式问题。只读权限是应用发布约束，后续任何磁盘损坏仍由离线哈希检查拒绝。

ROS 节点只订阅三类输入并用现有联合构建/冻结/currency 接口取对象；单一 future 写入任务最多持有一个不可变 bundle，Python 校验子进程有 60 s 上限，不在地图回调中进行磁盘工作。采集达到上限或 wall-clock 期限后退出。节点没有规划/导航 Action 客户端或探索器控制接口。

```bash
python3 scripts/verification/validate_c1_problem.py /path/to/problem_<id>
bash scripts/verification/verify_stage.sh --stage c1_fixed_problem
```

C1_FIXED_PROBLEM_CAPTURED 只表示采集、导出和离线完整性通过；SOURCE_MAP_ASSOCIATION=NOT_VERIFIED，CONTROLLED_PLANNER_MAP_CONSISTENCY=NOT_TESTED，REFERENCE_COST_MATRIX=NOT_GENERATED。
