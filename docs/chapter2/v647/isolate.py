"""Apply only in a clean V647/runner clone. Keep the V641 production checkout intact."""
from pathlib import Path
import subprocess as sp
D=Path(__file__).resolve().parent
assert __debug__ and Path.cwd()==Path.home()/'TAG_CH2_V647/runner'
sha=Path('../freeze').read_text().split()[0]
assert sp.check_output(['git','rev-parse','HEAD']).decode().strip()==sha
def change(f,*pairs):
    p=Path(f)
    s=p.read_text()
    for a,b in pairs:
        assert a in s,(p,a)
        s=s.replace(a,b)
    p.write_text(s.replace('CH2_V641_PILOT','CH2_V647_PILOT'))
Path('scripts/e2/v641_pilot.py').write_bytes((D/'identity.py').read_bytes())
change('scripts/e2/run_ch2_formal_bookstore.sh',
    ('if "$v641"; then','"$v641" || exit 78\nexport TAG_CH2_V647_ID="$run_id"\nif "$v641"; then'),
    ('TAG_CH2_V641/runs','TAG_CH2_V647/runs'),
    ('"$run_id" == 641006 && "$runtime_sha" == 6480f61cc9ee62ac819e08371302ea5bfc926296','"$run_id" =~ ^6470[012][0-9]$ && "$runtime_sha" == '+sha),
    ('docs/chapter2/v641/recovery.sha256','pilot.sha256'),
    ('-e TAG_CH2_V641_REFERENCE=', '-e TAG_CH2_V647_ID="$run_id" -e TAG_CH2_V641_REFERENCE='),
    ('velocity_v1.json \\\n      --enable-raw-costmap-pair-observability','velocity_v1.json'))
change('scripts/e2/multistart_contract.py',('"V641_RECOVERY_641002" if value["run_id"] == 641006 else "V641_PILOT"','"V647_"+str(value["run_id"])'))
change('scripts/e2/validate_ch2_formal_bookstore.py',("'V641_RECOVERY_641002' if os.environ['TAG_CH2_V641_REFERENCE']=='30' else 'V641_PILOT'","'V647_'+os.environ['TAG_CH2_V647_ID']"))
change('scripts/e2/formal_seed.py',
    ('run, = [run for run, idx in REFERENCES.items() if idx == int(ref)]','run = int(os.environ["TAG_CH2_V647_ID"])\n    if REFERENCES.get(run) != int(ref): raise ValueError("V647_RUN")'),
    ('{{world_path}} -r','{{world_path}} -s -r'),("argv[2:9] != ['sim', world,","argv[2:10] != ['sim', world, '-s',"),('argv[9:10]','argv[10:11]'),('len(argv) != 11','len(argv) != 12'))
change('scripts/e1/e1_runtime_readiness.py',('resume = time.monotonic() + 10.0','resume = time.monotonic() + 3.0'))
change('scripts/e1/readiness_responses.py',('>= 10**10','>= 3*10**9'),('len(rows) == 88','len(rows) == 91 and actual.get("da_direction_gate") is True and\n              actual.get("reserve_largest_frontier") is False and any(x["name"]=="early_zero_recheck" and x["actual_value"] is True for x in rows)'))
for f in ['scripts/e2/run_e2_experiment.sh','scripts/e1/prestart_parameter_gate.py']:
    change(f,('path_tangent=True, reverse_guard=True)','path_tangent=True, reverse_guard=True, da_direction_gate=True, reserve_largest_frontier=False)'))
change('scripts/e1/run_e1_online.sh',
    ('launch_args+=(path_tangent:=true reverse_guard:=true)','launch_args+=(path_tangent:=true reverse_guard:=true da_direction_gate:=true reserve_largest_frontier:=false)'),
    ('episode_boundary_observation_enabled:=true','early_zero_recheck:=true episode_boundary_observation_enabled:=true'))
change('scripts/e1/prestart_parameter_gate.py',
    ('    result = {"/frontier_explorer":', '    if os.environ.get("TAG_CH2_V647_ID"):\n        explorer["early_zero_recheck"] = True\n    result = {"/frontier_explorer":'))
change('scripts/e2/v635/one.sh',('641001','647001'),('641006','647020'),('TAG_CH2_V641','TAG_CH2_V647'),('sha256sum -c deployment.sha256 install.sha256 >/dev/null','test "$(cat batch.sha)" = "$(git -C "$tools" rev-parse HEAD)"'))
change('scripts/e2/v635/check.py',('641001','647001'),('641006','647020'),('TAG_CH2_V641','TAG_CH2_V647'))
change('docs/chapter2/v641/pilot.py',
    ('One V6.41','One V6.47'),('~/TAG_CH2_V641','~/TAG_CH2_V647'),
    ("W/'../tag_ch2_ws/scripts/e2/v635/one.sh' if n==641006 else ",""),
    ("(W/'../tag_ch2_ws/scripts/e2/v635' if n==641006 else tools)","tools"),('TAG_CH2_V641\'','TAG_CH2_V647\''),("W/'source/scripts","W/'runner/scripts"),
    ("'V641_RECOVERY_641002' if n==641006 else 'V641_PILOT'","'V647_'+name"),('==88','==91'),
    ('dict(os.environ,TAG_CH2_V641_REFERENCE=', 'dict(os.environ,TAG_CH2_V647_ID=name,TAG_CH2_V641_REFERENCE='))
change('scripts/e2/test_formal_slot.py',
    ("env['TAG_CH2_V641_REFERENCE'] = str(slot)", "env['TAG_CH2_V641_REFERENCE'] = str(slot)\n                env['TAG_CH2_V647_ID'] = str(run)"),
    ('patch.dict(os.environ, TAG_CH2_V641_REFERENCE=str(slot))','patch.dict(os.environ, TAG_CH2_V641_REFERENCE=str(slot), TAG_CH2_V647_ID=str(run))'),
    ("'V641_RECOVERY_641002' if run==641006 else 'V641_PILOT'","'V647_'+str(run)"),
    ("print(run,'pilot E2 E1 PASS'", """self.assertIs(req['configuration']['da_direction_gate'],True)
                self.assertIs(req['configuration']['reserve_largest_frontier'],False)
                print(run,'pilot E2 E1 PASS'"""))
