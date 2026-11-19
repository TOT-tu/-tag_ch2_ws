# C3-2.2-B-CLOSEOUT-1离线证据复现

本次测试以算法仓库基准 `f7308d08e79ddcc0d32d7a81dcc43853f89cc4e7` 开始，使用Python 3.10.12。

外部只读输入要求：

- C1 problem ID：`2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`
- C2 Context ID：`3cfa9830e6b410c803c083dafffee0404227ab30b5fe1edf2e3ef20fa729d1bb`
- 两个目录必须通过仓库现有严格C1 loader和受控C2 Context验证器；它们不纳入本Git提交。

复现命令：

```bash
set -o pipefail
bash scripts/verification/run_c3_2_2_b_checks.sh \
  <C1_problem_dir> \
  <C2_context_dir> 2>&1 | tee closeout_gate.log
test "${PIPESTATUS[0]}" -eq 0
```

该入口执行F1/F2正反例、原T1–T8、C3-2.1 T1–T10/C1–C12及C3-2.2-A冻结身份回归。日志校验：

```bash
sha256sum TAG_CH2_C3_2_2_B_CLOSEOUT_1_EVIDENCE/*.log
```

预期摘要见 `evidence_manifest.json`。`previous_b_gate.log`从原路径 `/tmp/tag_ch2_c3_2_2_b/full_gate_final.log`逐字节复制，复制前后SHA-256均为 `3b404cf0b91990f39cef63bac44a96c654e2ffcc799fc447f51c5f449c08f39f`。

本次未启动ROS、Nav2或bookstore，没有提交真实`ComputePathToPose`，所有Runner证据均为 `SYNTHETIC_TEST`；日志不能用于授予真实ROS或L3资格。
