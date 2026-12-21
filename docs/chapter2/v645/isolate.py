"""Apply only in a clean V645/runner clone. Keep the V641 production checkout intact."""
from pathlib import Path
import subprocess as sp
D=Path(__file__).resolve().parent
assert __debug__ and Path.cwd()==Path.home()/'TAG_CH2_V645/runner'
sha=Path('../freeze').read_text().split()[0]
assert sp.check_output(['git','rev-parse','HEAD']).decode().strip()==sha
def change(f,*pairs):
    p=Path(f)
    s=p.read_text()
    for a,b in pairs:
        assert a in s,(p,a)
        s=s.replace(a,b)
    p.write_text(s.replace('CH2_V641_PILOT','CH2_V645_PILOT'))
Path('scripts/e2/v641_pilot.py').write_bytes((D/'identity.py').read_bytes())
change('scripts/e2/run_ch2_formal_bookstore.sh',
    ('if "$v641"; then','"$v641" || exit 78\nexport TAG_CH2_V645_ID="$run_id"\nif "$v641"; then'),
    ('TAG_CH2_V641/runs','TAG_CH2_V645/runs'),
    ('"$run_id" == 641006 && "$runtime_sha" == 6480f61cc9ee62ac819e08371302ea5bfc926296','"$run_id" =~ ^6450[012][0-9]$ && "$runtime_sha" == '+sha),
    ('docs/chapter2/v641/recovery.sha256','pilot.sha256'),
    ('-e TAG_CH2_V641_REFERENCE=', '-e TAG_CH2_V645_ID="$run_id" -e TAG_CH2_V641_REFERENCE='),
    ('velocity_v1.json \\\n      --enable-raw-costmap-pair-observability','velocity_v1.json'))
change('scripts/e2/multistart_contract.py',('"V641_RECOVERY_641002" if value["run_id"] == 641006 else "V641_PILOT"','"V645_"+str(value["run_id"])'))
change('scripts/e2/validate_ch2_formal_bookstore.py',("'V641_RECOVERY_641002' if os.environ['TAG_CH2_V641_REFERENCE']=='30' else 'V641_PILOT'","'V645_'+os.environ['TAG_CH2_V645_ID']"))
change('scripts/e2/formal_seed.py',
    ('run, = [run for run, idx in REFERENCES.items() if idx == int(ref)]','run = int(os.environ["TAG_CH2_V645_ID"])\n    if REFERENCES.get(run) != int(ref): raise ValueError("V645_RUN")'),
    ('{{world_path}} -r','{{world_path}} -s -r'),("argv[2:9] != ['sim', world,","argv[2:10] != ['sim', world, '-s',"),('argv[9:10]','argv[10:11]'),('len(argv) != 11','len(argv) != 12'))
change('scripts/e1/e1_runtime_readiness.py',('resume = time.monotonic() + 10.0','resume = time.monotonic() + 3.0'))
change('scripts/e1/readiness_responses.py',('>= 10**10','>= 3*10**9'),('len(rows) == 88','len(rows) == 90 and actual.get("da_direction_gate") is True and\n              actual.get("reserve_largest_frontier") is ((int(params["run_id"].split("_")[-1])-1)%10>=5)'))
for f in ['scripts/e2/run_e2_experiment.sh','scripts/e1/prestart_parameter_gate.py']:
    change(f,('path_tangent=True, reverse_guard=True)','path_tangent=True, reverse_guard=True, da_direction_gate=True, reserve_largest_frontier=(int(os.environ["TAG_CH2_V645_ID"])-1)%10>=5)'))
change('scripts/e1/run_e1_online.sh',('launch_args+=(path_tangent:=true reverse_guard:=true)','reserve=false\n      if (( (TAG_CH2_V645_ID - 1) % 10 >= 5 )); then reserve=true; fi\n      launch_args+=(path_tangent:=true reverse_guard:=true da_direction_gate:=true reserve_largest_frontier:="$reserve")'))
change('scripts/e2/v635/one.sh',('641001','645001'),('641006','645020'),('TAG_CH2_V641','TAG_CH2_V645'),('sha256sum -c deployment.sha256 install.sha256 >/dev/null','test "$(cat batch.sha)" = "$(git -C "$tools" rev-parse HEAD)"'))
change('scripts/e2/v635/check.py',('641001','645001'),('641006','645020'),('TAG_CH2_V641','TAG_CH2_V645'))
change('docs/chapter2/v641/pilot.py',
    ('One V6.41','One V6.45'),('~/TAG_CH2_V641','~/TAG_CH2_V645'),
    ("W/'../tag_ch2_ws/scripts/e2/v635/one.sh' if n==641006 else ",""),
    ("(W/'../tag_ch2_ws/scripts/e2/v635' if n==641006 else tools)","tools"),('TAG_CH2_V641\'','TAG_CH2_V645\''),("W/'source/scripts","W/'runner/scripts"),
    ("'V641_RECOVERY_641002' if n==641006 else 'V641_PILOT'","'V645_'+name"),('==88','==90'),
    ('dict(os.environ,TAG_CH2_V641_REFERENCE=', 'dict(os.environ,TAG_CH2_V645_ID=name,TAG_CH2_V641_REFERENCE='))
change('scripts/e2/test_formal_slot.py',
    ("env['TAG_CH2_V641_REFERENCE'] = str(slot)", "env['TAG_CH2_V641_REFERENCE'] = str(slot)\n                env['TAG_CH2_V645_ID'] = str(run)"),
    ('patch.dict(os.environ, TAG_CH2_V641_REFERENCE=str(slot))','patch.dict(os.environ, TAG_CH2_V641_REFERENCE=str(slot), TAG_CH2_V645_ID=str(run))'),
    ("'V641_RECOVERY_641002' if run==641006 else 'V641_PILOT'","'V645_'+str(run)"),
    ("print(run,'pilot E2 E1 PASS'", """self.assertIs(req['configuration']['da_direction_gate'],True)
                self.assertIs(req['configuration']['reserve_largest_frontier'],(run-1)%10>=5)
                print(run,'pilot E2 E1 PASS'"""))
