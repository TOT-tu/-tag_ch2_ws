# TAG_CH2 C4-3-A 案例组装格式 V1

本阶段定义案例级基础设施，不授予 C4-4 数据集资格，也不冻结 C4-3-B 的选择协议。

## 身份

`case_id` 是 `tag_ch2_c4_case_v1` 规范载荷的 SHA-256：`environment_id`、`episode_id`、非负 `capture_sequence` 和严格 C1 `problem_id`。路径、时间、重试、风险状态及 Reference Context/Matrix 不进入案例身份。无法可靠恢复采集元数据时不猜测 case_id，案例进入 `C4_CASE_METADATA_PENDING` 的待登记清单。

## 登记与状态

正式登记入口为：`python3 scripts/c4/c4_3_assemble_cases.py --registrations <file.json> --output <new-directory>`。
登记文件使用 `tag_ch2_c4_case_registration_v1`，每条记录必须提供严格 C1
`problem_source/problem_id`、非空环境/episode、非负采集序号以及带 SHA-256
的 `capture_metadata_provenance`。登记入口只从受检证据绑定资格，不接受资格
覆盖开关；`--historical-pilot` 是独立的 M2/M3 离线兼容模式。

登记批次统一经过 `assemble_multiple()`；每条记录独立读取 C1、绑定可信证据、
推导参考/A/B资格并汇总 registry/pending。缺少可信参考资格的完整元数据案例
进入诊断 registry，缺少或旧格式元数据的案例进入 pending，不因历史 Problem
路径而切换到另一套生产流程。

`case_registry.csv` 使用 C4 V1 的固定列和 `environment_id, episode_id, capture_sequence, case_id` 排序。每个已尝试问题应登记；当前 M=2 因采集元数据缺失保留在 `pending_registrations.json`，不伪造正式 registry 行。案例级状态为：

- `C4_CASE_ASSEMBLY_READY`：参考完整、至少一个风险口径 READY、采集元数据已验证；
- `C4_DIAGNOSTIC_ONLY`：来源合法但无合格风险口径；
- `C4_CASE_METADATA_PENDING`：资格可复核但采集身份尚未可靠恢复。

排除原因包括 `REFERENCE_INCOMPLETE`、`L3_NOT_GRANTED`、`BLOCKED_GRAPH_SOURCE_IDENTITY`、`RISK_A_NOT_READY`、`RISK_B_NOT_READY`、`NO_QUALIFIED_RISK_POLICY` 和 `CAPTURE_METADATA_UNRESOLVED`。

## 资格绑定

组装入口不接受调用方填写的资格状态。它从固定受检清单绑定 C1 Problem、C2 Context、C3 六个正式文件及已验收 L3 三文件，再绑定 C4-2-C 风险验证三文件和 A/B CSV SHA。历史 M=2 继承 `C4_REFERENCE_COMPLETE`，同时保留 `STRUCTURE_VERIFIED` 与 `FULL_EVIDENCE_RECHECK_NOT_PERFORMED` 的当前边界；A/B 风险资格独立绑定。

可信清单必须逐字节匹配经审查的仓库文件及固定 Git 对象；兼容参数只能指向同一内容。风险特征访问角色为 `STRATEGY_INPUT`，完整参考矩阵为 `EVALUATOR_ONLY`，并记录实际 occupancy/costmap 内容身份、风险实现摘要和资格文件摘要。

采集元数据必须解析 `tag_ch2_c4_capture_metadata_v1` 并逐项匹配环境、episode、
序号和 Problem ID；仅 SHA 一致不足以标记 `VERIFIED`。明确矛盾拒绝登记，缺失
或历史 run-only 文件保持 `UNRESOLVED`。

## experiment_input.json

候选 `frontier_size` 按 candidate_id 升序导出为信息增益；启发式边表直接绑定 C1 `directed_relations.csv`。参考矩阵文件均标为 `access_role=EVALUATOR_ONLY`，不会并入策略侧启发式代价。A 只绑定 `risk_features_A.csv`，B 只绑定 `risk_features_B.csv`。所有输入的 `dataset_admission_status` 固定为 `NOT_GRANTED_PENDING_C4_4`。

正式输出先写入同文件系统私有 staging，完成文件和目录 fsync 后以
`rename_noreplace` 发布并 fsync 父目录；已有目录和全部实际来源目录均拒绝覆盖。

## 历史案例

M=2 的真实 C1 来源和 A/B 技术输入已完成离线组装，但 `capture_summary.json` 只有 run_id，缺少可核验环境/episode 元数据，因此不能生成正式 case_id 或正式 registry 行。M=3 Problem `5eea...1126` 已严格读取，确认 M=3、9 条合法关系、规划视距从 C1 为3；无完整 M² 参考矩阵/L3，登记为 `C4_DIAGNOSTIC_ONLY`，原因 `BLOCKED_GRAPH_SOURCE_IDENTITY`，不生成 experiment_input。
