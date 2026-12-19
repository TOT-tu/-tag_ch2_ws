# V6.33A 离线审阅资料索引

范围为 87023 Bookstore B2-O 原生 MRTSP。V6.33 保持 HOLD，正式 0/60。以下是现场资料和待核实的问题，尚未实施 V6.33A。

## 冻结版本

- [Algorithm 20fdf19](https://github.com/TOT-tu/-tag_ch2_ws/tree/20fdf19a10792aff3863586f9547315d4221648f)，[原生 O 参数](https://github.com/TOT-tu/-tag_ch2_ws/blob/20fdf19a10792aff3863586f9547315d4221648f/scripts/e2/config/original_mrtsp_explorer.yaml)，[J 参数](https://github.com/TOT-tu/-tag_ch2_ws/blob/20fdf19a10792aff3863586f9547315d4221648f/scripts/e2/config/tag_ch2_online_explorer_full_plancost_da_direction.yaml)。
- [Explorer 7ac8e64](https://github.com/TOT-tu/frontier_exploration_ros2_tagch2/tree/7ac8e64a7c7f2700f58458b893b94057d1e5cf09)。源码定位见下表。
- [V6.33 工程报告](../V6.33.md)、[三局复核结果](check.log)、[87023 停滞复算输出](blocked.log)、[近时刻对照脚本](blocked.py)、[只读采样脚本](sample.py)。
- [私有原件](https://github.com/TOT-tu/TAG_CH2_V632_V633_EVIDENCE/tree/main/TAG_CH2_V633)，需仓库读权限。授权用户也可使用本机整理的 V6.33A_Gemini_review.zip。原始日志与地图未在公开仓库发布。

|环节|核对位置|
|---|---|
|搜索开关|[frontier_explorer_core_init.cpp](https://github.com/TOT-tu/frontier_exploration_ros2_tagch2/blob/7ac8e64a7c7f2700f58458b893b94057d1e5cf09/src/frontier_explorer_core_init.cpp#L233)|
|地图预处理|[decision_map.cpp](https://github.com/TOT-tu/frontier_exploration_ros2_tagch2/blob/7ac8e64a7c7f2700f58458b893b94057d1e5cf09/src/decision_map.cpp#L1475)|
|搜索筛选和簇内目标生成|[is_cost_blocked](https://github.com/TOT-tu/frontier_exploration_ros2_tagch2/blob/7ac8e64a7c7f2700f58458b893b94057d1e5cf09/src/frontier_search.cpp#L225)、[目标生成](https://github.com/TOT-tu/frontier_exploration_ros2_tagch2/blob/7ac8e64a7c7f2700f58458b893b94057d1e5cf09/src/frontier_search.cpp#L482)|
|目标安全复核|[frontier_explorer_core_frontiers.cpp](https://github.com/TOT-tu/frontier_exploration_ros2_tagch2/blob/7ac8e64a7c7f2700f58458b893b94057d1e5cf09/src/frontier_explorer_core_frontiers.cpp#L492)|
|全候选被拒处理|[frontier_explorer_core_dispatch.cpp](https://github.com/TOT-tu/frontier_exploration_ros2_tagch2/blob/7ac8e64a7c7f2700f58458b893b94057d1e5cf09/src/frontier_explorer_core_dispatch.cpp#L1758)|

## 尚需独立判断

1. 第 2 个导航目标终态之后，搜索阶段与派发阶段对原图、优化图、代价图的使用有何差异？现有记录可以证明哪些因果环节？
2. 哪些检查是五种方法都应遵守的基本可行性要求，哪些处理会改变原生 O 的簇选择、排序或目标定义？基线应怎样标注？
3. 当全部候选持续被拒绝时，应怎样设置可复核的停止条件，并将失败计入实验分母？

## 离线复算

在私有仓的 TAG_CH2_V633 目录或本机审阅包根目录中使用 Python 3 标准库。

```bash
python3 blocked.py runs/B2O_87023 early.jsonl.gz middle.jsonl.gz late.jsonl.gz
```

统计从第 2 次导航取消终态之后开始。九组地图以最近时间配对，不能证明内部决策图完全同帧。附近存在空闲格不代表同簇、可安全派发或可达。B1-J、C0-J 与 B2-O 同时改变了起点或场景，不能据此作方法优劣推断。
