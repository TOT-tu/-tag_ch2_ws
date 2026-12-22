# V6.50 正式 96 局执行手册

**只有收到人工明确授权的场景或区组才能执行 run。** 本手册不授予运行权限。默认第一批 Bookstore 48 局，验收后第二批 Corridor 48 局。保持图形桌面登录，关闭休眠，不同时运行其他容器。无 RViz，Gazebo 服务器模式，传感器仍需现有图形环境。每批只启动一次。

## 1　每次打开桌面终端先执行

用 robot 用户，在宿主桌面终端执行。任一检查报错立即停止。预检应显示 PREFLIGHT_PASS 和待运行数，首次 96。禁止改 DISPLAY、认证文件、渲染方式或参数来通过检查。既有成功环境中容器 glxinfo 显示 llvmpipe，单凭该字符串不判图形失败，须以完整预检返回 PREFLIGHT_PASS 为准。

```bash
cd /home/robot/tag_ch2_ws || exit 1
export EV=scripts/eval49/batch.py OUT="$HOME/TAG_CH2_V650"
git status -sb
git rev-parse HEAD
df -h "$HOME"
docker ps
test "$(id -u)" = 1000 && test "$DISPLAY" = :0 && test -r "$XAUTHORITY" && xdpyinfo >/dev/null || exit 1
sha256sum --quiet -c scripts/eval49/freeze.sha256 || exit 1
python3 -B "$EV" check || exit 1
python3 -B "$EV" status
```

核对 HEAD 为人工批准的冻结提交，工作树无新变更。保留已知的五份未跟踪 TAG_CH2 文档。空闲磁盘必须大于 10 GiB。已有 HOLD、未解决编号、遗留容器或后台任务时禁止启动。

## 2　第一批，仅获授权后

```bash
LOG=$(mktemp "$OUT/bookstore.XXXXXX") || exit 1
nohup python3 -Bu "$EV" run --scene bookstore --authorized >"$LOG" 2>&1 </dev/null &
echo "PID=$! LOG=$LOG"
```

记下 PID 和 LOG。退出终端前可用 disown，不能注销桌面。无须 tmux。只授权单区组时，**用以下命令替代整批命令**，此处仅示范 B0-N1。

```bash
python3 -B "$EV" dry-run --block B0-N1
python3 -Bu "$EV" run --block B0-N1 --authorized
```

## 3　巡检和第一批验收

```bash
python3 -B "$EV" status --scene bookstore
cat "$OUT/status.json"
docker ps -a --filter name=ch2-eval
ls -lt "$OUT" | head
```

首次未运行时没有 status.json。状态文件记录最近批次，不能单凭旧 BATCH_DONE 判断新进程已完成。后台进程退出后查看该批日志末尾和回执，正常批完必须没有异常回溯、无容器残留、状态 BATCH_DONE、下列命令退出码 0 且 recorded=48、remaining=0。汇总会从原件重新核验，可能需要几分钟。

```bash
tail -n 15 "$LOG"
python3 -B "$EV" summary --scene bookstore || exit 1
```

新终端先恢复第 1 节的路径变量，LOG 使用启动时打印的实际绝对路径。运行期间只能做只读巡检，不执行 check 或 run。

## 4　第二批与总验收

第一批验收通过、第二批也已获授权，再执行第 1 节，随后执行下列命令。

```bash
LOG=$(mktemp "$OUT/corridor.XXXXXX") || exit 1
nohup python3 -Bu "$EV" run --scene corridor --authorized >"$LOG" 2>&1 </dev/null &
echo "PID=$! LOG=$LOG"
```

按第 3 节巡检，场景改用 corridor。进程结束后执行。

```bash
tail -n 15 "$LOG"
python3 -B "$EV" summary --scene corridor || exit 1
python3 -B "$EV" summary || exit 1
```

核对第二批 48，整体 96，remaining=0。RECORDED 是证据闭合，科研 endpoint 可为 PASS、FAIL、NOT_VERIFIED。主终点看探索停止帧配准、ROI ≥99% 与返航。全黑名单按 blacklisted 单列，不能自行改为空池。合格的失败局也计入已执行分母。

## 5　停机和断点

- 仅系统自动恢复未 Start、无动作且清理已证实的冷启动失败。首号 650001–650096，恢复号为首号加 100，一次为限。COLD 不计正式完成。已 Start 永不换号。严重工程故障一次即停。
- 正常区组边界暂停后，经授权用同一场景命令续跑，程序核对登记、摘要和回执，跳过已闭合槽位。未写完的编号不会自动跳过。HOLD 或进程消失但仍 RUNNING、回执缺失、校验不通过、预检失败、锁冲突、容器遗留均立即停止操作。
- 只读检查 status.json、对应批次 LOG、runs/编号/ 下的 reservation.json、container.log、removed.json、receipt.json 以及 episode/ 下的 timeline.jsonl、result.json、cleanup.json、nav_diagnostic/observer_status.json。缺少文件也如实报缺。报告 HEAD、PID、批次与场景、block、method、slot、run_id、recovery_of、最后一次 START_ATTEMPT / STOP_CONFIRMED、最后错误原文、容器状态、磁盘、已完成数与证据目录。不要上传未脱敏日志。
- **绝对禁止** 修改源码、参数、配准阈值、登记或回执；删除、覆盖或移动已有编号；补跑超时、黑名单或任何已 Start 局；手拼容器命令；清锁、强杀进程或自行修复。退出码不明时等待人工。
