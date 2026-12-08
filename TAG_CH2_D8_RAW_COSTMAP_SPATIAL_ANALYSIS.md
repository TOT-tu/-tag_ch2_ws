# D8 Raw Costmap spatial analysis

分析对象严格限定为历史真实 `E2-OURS-SPATIAL-PILOT-20261208-01 / D8 / Batch 11 / Freeze 8` 配对，未覆盖原始 evidence。

身份校验：payload 186166 bytes，SHA-256 `62a4d3f996f0d512ac237159cbb32458b96b7e881ffc26e349588363fdbe11ac`；Frozen/Current cost versions `38→39`，epoch `0→0`，geometry 均为 `map, 312×298, 0.05m`，origin `(-6.341889,-1.312844)`，yaw `0`。身份校验 PASS。

变化统计：98/92976 cells，比例 `0.00105403545`；cell bbox `x=93..172,y=106..139`。按 origin、resolution、yaw 转换后，世界坐标 bbox 约为 `x=-1.691889..2.258111m,y=3.987157..5.637157m`。值变化范围 `-56..+56`，4 个变化为 `255→253`，按 Nav2 合同保留为 unknown-involved，不把 255 当普通代价参与风险解释。

图像由真实二进制 payload 解析生成，未使用合成栅格：

- `frozen_raw_costmap.png`：64a2323339ae0e0ce306b38cdb04fe7218433bd27e548091ba80a27ae569ce91
- `current_raw_costmap.png`：cf6c7812c7c778004a36ecfc0c814a10eeb2054a44896dc5001f35b1b773cae3
- `change_distribution.png`：0380e760256e2cd9f95e469a9f1792c1312e5355f95c72c0357b1fe82a487f99

D8 没有可核验、同身份的实际 planner path/candidate corridor；不得使用 D1/D2 路径替代。因此结论为 `SPATIAL_CHANGE_CONFIRMED`，但 `DECISION_RELEVANCE_NOT_VERIFIED`。不能据此断言 `CURRENCY_OVERSTRICT_CONFIRMED`。
