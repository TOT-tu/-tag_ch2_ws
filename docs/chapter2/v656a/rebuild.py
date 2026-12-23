"""Reconstruct the historical V6.56 snapshot in a new directory. See README.md."""
from pathlib import Path as P
import json, csv, gzip, math, shutil, hashlib, zipfile, collections
import sys
if not __debug__:
    raise RuntimeError("Validation requires Python assertions")
HERE = P(__file__).resolve().parent
H = P.home()
D = HERE.parent
B = P(sys.argv[1]).resolve()
B.mkdir(parents=True, exist_ok=False)
R = B / 'contents'
sys.path.insert(0, str(HERE.parents[2] / 'scripts/eval49'))
(T, A, G, F) = [R / x for x in ['01_tables', '02_analysis', '03_plot_trajectories_and_maps', '04_figure_specs']]
for x in (T, A, G, F):
    x.mkdir(exist_ok=True, parents=True)

def read(p):
    return json.loads(p.read_text())

def rows(p):
    return list(csv.DictReader(p.open()))

def save(p, rs):
    with p.open('w') as f:
        w = csv.DictWriter(f, fieldnames=rs[0])
        w.writeheader()
        w.writerows(rs)

def sha(x):
    return hashlib.sha256(x).hexdigest()
for v in ['v654', 'v656', 'v652']:
    for p in (D / v).glob('*.csv'):
        if v != 'v652' or p.stem in ['tests', 'pairs']:
            shutil.copyfile(p, T / (v + '_' + p.name))
for (v, f) in [('v654', 'README'), ('v654', 'statistics'), ('v656', 'README')]:
    shutil.copyfile(D / v / (f + '.md'), A / (v + '_' + f + '.md'))
old = rows(T / 'v654_runs.csv')
mh = rows(T / 'v656_paired.csv')
ids = {x['run_id']: x for x in old}
assert len(ids) == 144 and {x['run'] for x in mh if x['config'] == 'M4H4'} <= ids.keys()
allrows = []
idx = []
seen = set()
for n in sorted(set(ids) | {x['run'] for x in mh}):
    e = H / ('TAG_CH2_V' + n[:3]) / 'runs' / n / 'episode'
    r = read(e.parent / 'receipt.json')
    q = r['request']
    m = q['method']
    b = q['block']
    assert r['starts'] == 1 and str(q['run_id']) == n
    src = ids[n] if n in ids else next((x for x in mh if x['run'] == n))
    assert src['block'] == b and src['seed'] == str(q['seed']) and (src['endpoint'] == r['endpoint'])
    base = dict(run_id=n, scene=q['scene'], start=q['start'], block=b, seed=q['seed'], method=m, endpoint=r['endpoint'], reason=r['reason'])
    base.update({k: r.get(k) for k in 'explore_distance_m explore_time_s return_time_s total_time_s large90 reverse120 first_return roi'.split()})
    allrows.append(dict(base, slot=q['slot'], reg20=r['registration']['status'], reg15=r['sensitivity'], sha256=r['sha256']))
    roles = []
    if n in ids and (b in ['C0-N3', 'C1-N1', 'C2-N2'] or (b in ['B2-N3', 'B2-N1'] and m != 'WFD')):
        roles.append(('comparison', m))
    for x in mh:
        if x['run'] == n and b in ['B2-N2', 'C1-N1']:
            roles.append(('sensitivity', x['config']))
    if not roles:
        continue
    seen.add(n)
    folder = G / b / n
    folder.mkdir(exist_ok=True, parents=True)

    def jl(p):
        return [json.loads(l) for l in (e / p).open()]
    ev = jl('metrics/episode_boundary_events.jsonl')
    od = jl('nav_diagnostic/odom_pose.jsonl')
    assert all((x['episode_id'] == q['episode_id'] and x['frame_id'] == 'odom' and (x['record_validity'] == 'VALID') for x in od))
    stamps = [x['header_stamp_ns'] for x in od]
    assert stamps == sorted(stamps)
    if n == '650013':
        a = ev[0]['sim_time_ns']
        z = c = stamps[-1]
    else:
        (a, z, c) = [x['sim_time_ns'] for x in ev]
        assert ev[-1]['event'] == 'RETURN_SUCCEEDED' and abs((z - a) * 1e-09 - r['explore_time_s']) < 0.001
    out = []
    for (phase, lo, hi) in [('explore', a, z), ('return', z + 1, c)]:
        pts = [x for (t, x) in zip(stamps, od) if lo <= t <= hi]
        if not pts:
            assert n == '650013'
            continue
        last = -1
        for x in pts:
            t = x['header_stamp_ns']
            bucket = (t - lo) // 125000000
            if bucket == last and x is not pts[-1]:
                continue
            last = bucket
            u = x['payload']
            p = u['position']
            (i, j, k, w) = [u['orientation'][h] for h in 'xyzw']
            out.append(dict(sim_time_s=round(t / 1000000000.0, 9), x=round(p['x'], 7), y=round(p['y'], 7), yaw_rad=round(math.atan2(2 * (w * k + i * j), 1 - 2 * (j * j + k * k)), 8), phase=phase))
    save(folder / 'odom.csv', out)
    d = e / 'metrics/full_map_artifacts'
    frame = r['frame']
    meta = read(d / (frame + '.json'))
    gz = (d / (frame + '.int8.gz')).read_bytes()
    raw = gzip.decompress(gz)
    assert meta['run_id'] == q['episode_id'] and len(raw) == meta['width'] * meta['height'] and (sha(raw) == meta['data_sha256']) and (sha(gz) == meta['compressed_sha256'])
    for ext in ['.json', '.int8.gz']:
        shutil.copyfile(d / (frame + ext), folder / (frame + ext))
    tf = read(d / 'numeric_tf_samples.json')['samples'][frame]
    pose = read(e / 'gazebo_initial_entity_pose.json')
    (folder / 'alignment.json').write_text(json.dumps(dict(sample=tf, world_start_xyz=pose['position_xyz'], world_start_yaw=pose['yaw_rad'], registration=r['registration']), indent=2))
    end = [x for x in out if x['phase'] == 'explore'][-1]
    for (panel, label) in roles:
        idx.append(dict(base, panel=panel, label=label, folder=str(folder.relative_to(R)), frame=frame, start_x=out[0]['x'], start_y=out[0]['y'], explore_end_x=end['x'], explore_end_y=end['y'], end_x=out[-1]['x'], end_y=out[-1]['y'], start_s=a / 1000000000.0, explore_end_s=z / 1000000000.0 if n != '650013' else None, return_end_s=c / 1000000000.0 if n != '650013' else None, samples=len(out)))
assert len(allrows) == 162 and len(idx) == 36 and (len(seen) == 35)
save(G / 'trajectory_index.csv', idx)
save(T / 'runs_162.csv', allrows)
print(collections.Counter((x['endpoint'] for x in allrows)), len(idx))
shutil.copyfile(HERE / 'CH2_EXPERIMENT_SYNTHESIS_FOR_THESIS.md', A / 'CH2_EXPERIMENT_SYNTHESIS_FOR_THESIS.md')
shutil.copyfile(HERE / 'recommended_figures.md', F / 'recommended_figures.md')
import numpy as np
from pilot_roi import calibrate, start_transform, assess, evaluate_snapshot
from scripts.e2.v635_calibrate import grade
for scene in ['bookstore', 'corridor']:
    (report, points) = calibrate(scene)
    mask = np.zeros(report['shape'], dtype='uint8')
    (x, y) = np.floor((points - report['origin']) / report['resolution']).astype(int).T
    mask[y, x] = 1
    assert hashlib.sha256(mask.tobytes()).hexdigest() == report['mask_sha256']
    (G / (scene + '.uint8.gz')).write_bytes(gzip.compress(mask.tobytes(), mtime=0))
    (G / (scene + '.json')).write_text(json.dumps({k: report[k] for k in ['shape', 'origin', 'resolution', 'mask_sha256', 'cells', 'world_sha256']}, indent=2))
    for (n, row) in {r['run_id']: r for r in csv.DictReader((G / 'trajectory_index.csv').open()) if r['scene'] == scene}.items():
        folder = G.parent / row['folder']
        e = H / ('TAG_CH2_V' + n[:3]) / 'runs' / n / 'episode'
        a = read(folder / 'alignment.json')
        f = row['frame']
        (_, t, d) = start_transform(read(e / 'gazebo_initial_entity_pose.json'), read(e / 'metrics/full_map_artifacts/numeric_tf_samples.json'))
        transform = (float(d['world_to_map_yaw_rad']), *t.tolist())
        meta = read(folder / (f + '.json'))
        grid = np.frombuffer(gzip.decompress((folder / (f + '.int8.gz')).read_bytes()), dtype=np.int8).reshape(meta['height'], meta['width'])
        reg = assess(scene, report, grid, meta, transform)
        assert grade(reg) == a['registration']
        v = evaluate_snapshot(meta, grid, dict(reference_raster_resolution_m=report['resolution']), points, transform)
        assert abs(v['indoor_map_coverage_percent'] - float(row['roi'])) < 1e-07
        a.update(world_to_map_yaw_tx_ty=transform, windows=reg['windows'], roi_percent=float(row['roi']))
        (folder / 'alignment.json').write_text(json.dumps(a, indent=2))
    print(scene, len(points))
defs = {}
for line in 'run_id run 实际正式运行编号\nslot 原计划槽位\nscene 场景或all汇总\nstart 起点别名\nblock 起点与重复序号\nseed 区组种子\norder 批内区组执行次序\nmethod 方法代码，JDA即J-DA\nstatus 实验计划类别\nepisode_id 实验身份\nbatch 执行批次代码\nreg20 reg15 双向P95主或敏感性配准资格（汇总为通过数）\nexplore_distance_m 探索里程m\nexplore_time_s 探索仿真秒\nreturn_time_s 返航仿真秒\ntotal_time_s 探索与返航合计仿真秒\nlarge90 大转弯次数≥90°\nreverse120 急折返次数>120°\nreason 终止原因\nendpoint 主终点资格\nfirst_return 首次返航是否成功\nreturn_attempts 返航尝试数\nroi 固定ROI已知百分比\nsha256 正式回执中按相对路径和文件摘要计算的证据摘要\nno_progress 无进展记忆取消次数\nimplementation 外部实现标识\nrecovery_of 恢复前编号\nrecovery 恢复后编号\nmetric 统计指标名\nn 本行样本或配对数量\nmean 算术均值\nsd 样本标准差\nmedian 中位数\nq1 q3 25%与75%分位数（依列名）\niqr 四分位距宽度\nsuccess 主终点成功数\nfirst 首次返航成功数\ncontrast 左方法减右方法\nleft right 左右方法实际编号\nJ O JDA与O12实际编号\ndispatch 派发序号\nx y 平面坐标m，stalls为目标，odom为实测里程计\nstall_total 无进展取消总数\nlo hi 配对均差95%t区间下界与上界\npositive negative zero 正差、负差和零差数量（依列名）\nW 两侧秩和较小者\np 精确双侧Wilcoxon原始p\nrb 配对秩双列相关\nholm 同场景六指标Holm校正p\nholm_scene24 每场景24项校正p（消融主要口径）\nholm_metric4 同场景同指标4对比校正p\nholm_all48 两场景48项校正p\nconfig 候选上限M与步长上限H\nstalls 无进展事件数\nstall_active_s 无进展目标活动时间秒，非纯静止\nqueries 实际提交规划查询数\nwall_s 探索墙钟秒\nmatrix_sum_s 累计矩阵墙钟秒\nmatrix_pct 累计矩阵占探索墙钟百分比\nrounds 决策总轮数\nmatrix_median_s matrix_max_s 轮次矩阵耗时中位数或最大值（按列名，墙钟秒）\ntruncated 有效池超过M\nsolved 有求解步长\nshortened 不可行导致降阶\nclamped 候选不足导致限幅\nconfirmed_changes 失配中可见几何差异轮数\nconfirmed_waste 上述轮次废弃查询量\ngeometry_invalid 几何失配标记轮数\ngeometry_waste 失配轮废弃查询数\ngeometry_before_query 失配且零提交轮数\ngeometry_with_query 失配且有提交轮数\nref 同区组M4H4实际编号\ndelta_m 本档减基准探索里程m\ndelta_total_s 本档减基准全程秒\nquery_ratio 本档与基准查询数比值\ndecision 决策序号\nvalid 截断前有效候选数\nsubmitted 本轮提交数\ndiscarded 本轮作废查询数\nmatrix_s 本轮矩阵墙钟秒\ndp_ms DP耗时毫秒\nhorizon 实际求解步长\ngeometry 失配标志\nchanged 可见几何变化标志\npanel 图组用途\nlabel 图例别名\nfolder 以压缩包根目录为基准的目录\nframe 对应地图文件前缀\nstart_x start_y 首采样点odom坐标m\nexplore_end_x explore_end_y 探索末采样odom坐标m，超时为末观测\nend_x end_y 最终采样odom坐标m\nstart_s explore_end_s return_end_s 对应阶段边界仿真秒，超时无完成时间\nsamples 降采样点数\nsim_time_s 里程计时间戳仿真秒\nyaw_rad odom偏航角弧度\nphase explore探索或return返航'.splitlines():
    (*keys, s) = line.split()
    for k in keys:
        defs[k] = s
for k in ['first', 'success', 'reg20', 'reg15']:
    defs[k + '_rate'] = defs[k] + '对应比例0至1'
for k in ['truncated', 'clamped', 'shortened']:
    defs[k + '_pct'] = defs[k] + '百分比，分母为' + ('全部轮' if k == 'truncated' else '已求解轮')
for k in ['explore_distance_m', 'total_time_s', 'reverse120', 'no_progress']:
    for s in ['mean', 'median']:
        defs[k + '_' + s] = defs[k] + defs[s]

def rel(p):
    return str(p.relative_to(R))

# Source snapshot IDs from the original manifest, independent of archive commits.
SNAPSHOT = {
    'TOT-tu/-tag_ch2_ws': '48982dc47648fa46dbcf52cbda33c96031b313e3',
    'TOT-tu/frontier_exploration_ros2_tagch2': '9573d72fd13f2bf59afe9721d2fa600b33757a35',
    'TOT-tu/TAG_CH2_V632_V633_EVIDENCE': '8716365383b27fee87b75aaba1024389de6e1436',
}
runs = rows(T / 'runs_162.csv')
man = dict(title='第二章 V6.56 论文数据包', offline_heads=SNAPSHOT, runtime={}, distribution={'V6.51': 96, 'V6.53': 48, 'V6.55': 18, 'unique': 162, 'cold_excluded': 7, 'passed': 145, 'reused': [x['run'] for x in rows(T / 'v656_paired.csv') if x['config'] == 'M4H4']}, notes=['仅离线核对本地仓库与既有回读副本。区分仓库HEAD与部署版本。', 'C0-N3使用台账20264814，20264809对应B1-N2。650013为超时末图，无返航。650016两种图组共用。', '原报告链接按版本前缀在01_tables查找，原文内复算命令仅用于源仓库。空白表示未提供或不适用。', 'pairs数值为左减右，tests为配对差统计。v652对比JDA减O12。descriptive仅主终点成功局。', 'v656_summary中里程、时间、折返、查询、矩阵累计与占比为每局均值；矩阵最大与中位按合并轮次。truncated、solved、shortened、clamped为轮次计数，在rounds中为逐轮标志。'], csv={}, files={})
for x in runs:
    e = H / ('TAG_CH2_V' + x['run_id'][:3]) / 'runs' / x['run_id']
    m = x['method']
    r = read(e / 'receipt.json')
    meta = read(e / 'episode/metrics/full_map_artifacts' / (r['frame'] + '.json'))['source_identity']
    v = {k: meta[k] for k in ['algorithm_runtime_sha', 'explorer_runtime_sha']}
    v['image'] = read(e / 'container.json')['image']
    group = man['runtime'].setdefault(m, dict(by_scene={}, versions=[]))
    if v not in group['versions']:
        group['versions'].append(v)
    s = x['scene']
    group['by_scene'][s] = group['by_scene'].get(s, 0) + 1
assert len({x['run_id'] for x in runs}) == 162 and sum((x['endpoint'] == 'PASS' for x in runs)) == 145
for p in sorted(R.rglob('*')):
    if not p.is_file() or p.name == 'manifest.json':
        continue
    man['files'][rel(p)] = sha(p.read_bytes())
    if p.suffix == '.csv':
        a = rows(p)
        name = rel(p) if p.name != 'odom.csv' else '03_plot_trajectories_and_maps/*/*/odom.csv'
        fields = {k: defs[k] for k in a[0]}
        if p.name == 'v656_rounds.csv':
            fields['reason'] = '本轮决策处理结果'
        man['csv'][name] = fields
        if p.name == 'odom.csv':
            assert all((float(l['sim_time_s']) < float(h['sim_time_s']) for (l, h) in zip(a, a[1:])))
for v in ['v654', 'v656']:
    for p in (D / v).glob('*.csv'):
        assert p.read_bytes() == (T / (v + '_' + p.name)).read_bytes()
idx = rows(G / 'trajectory_index.csv')
for x in idx:
    folder = R / x['folder']
    a = read(folder / 'alignment.json')
    assert len(a['windows']) == 12
    assert len(rows(folder / 'odom.csv')) == int(x['samples'])
(R / 'manifest.json').write_text(json.dumps(man, ensure_ascii=False, indent=2))
z = B / 'CH2_EXPERIMENTS_THESIS_BUNDLE_V656.zip'
with zipfile.ZipFile(z, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as f:
    for p in sorted(R.rglob('*')):
        if p.is_file():
            f.write(p, rel(p))
with zipfile.ZipFile(z) as f:
    assert not f.testzip()
    hashes = json.loads(f.read('manifest.json'))['files']
    assert len(f.namelist()) == 1 + len(hashes)
    assert all((sha(f.read(k)) == h for (k, h) in hashes.items()))
    print(len(hashes), z.stat().st_size, sha(z.read_bytes()), man['offline_heads'])
