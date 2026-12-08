# Historical C4 fixture recovery report

状态：`PASS`

本轮确认上一轮失败正是两个测试：

- `test_tag_ch2_c4_3_c2_a_first_slot_gate_patch`
- `test_tag_ch2_c4_3_c2_a_first_slot_gate_patch_1`

宿主机 fixture `/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02/` 存在，真实布局为 `problem_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478/`，其中包含 `problem_manifest.json`、map/cost/query configuration、candidate pool 和 validation report。Manifest 与文件未修改。

失败根因是上一轮测试容器未正确暴露可解析的历史目录；本轮使用只读挂载 `/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115`，未复制、改写或伪造历史数据。两个测试单独运行 `2/2 PASS`，完整 Algorithm ROS adapter 回归 `27/27 PASS`。
