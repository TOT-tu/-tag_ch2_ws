"""Real host wrapper, isolated registrar and command doubles only."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from scripts.e2.test_ch2_formal_bookstore_source_gate import ROOT, _git, _init_temp_repo

STUB = r'''#!/usr/bin/python3
import hashlib, json, os, sys
from pathlib import Path
root = Path(os.environ["CASE_ROOT"])
case = root.name
args = sys.argv[1:]
cid = "a"*64
name = "tag_ch2_formal_s0_89001"
def finish(rc=0, text=""):
    with (root/"calls").open("a") as stream:
        print(json.dumps([args, rc]), file=stream)
    print(text)
    sys.exit(rc)
if Path(sys.argv[0]).name == "xdpyinfo":
    finish(0 if os.environ["DISPLAY"] == ":0" and os.environ["XAUTHORITY"] == "/run/user/1000/gdm/Xauthority" else 99)
if args[:2] == ["image","inspect"]:
    finish(0,"sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59")
if args == ["ps","--format","{{.Names}}"]:
    finish()
if args[0] == "create":
    (root/"argv").write_text(json.dumps(args))
    finish(1 if case=="create_fail" else 0, "bad" if case=="invalid" else cid)
started = (root/"started").exists()
removed = (root/"removed").exists()
status = "exited" if started else "created"
if args[:3] == ["ps","-a","--no-trunc"]:
    if removed and case=="daemon":
        finish(1)
    if removed and case=="collision":
        finish(0,"b"*64+" "+name+" created")
    if removed and case!="exists":
        finish()
    finish(0,("b"*64 if case=="wrong" else cid)+" "+name+" "+("running" if case=="busy" else status))
if args == ["inspect",cid]:
    if removed or case=="first" or (started and case=="end"):
        finish(1)
    a = json.loads((root/"argv").read_text())
    env = [a[i+1] for i,x in enumerate(a) if x=="-e"]
    mounts = []
    for i,x in enumerate(a):
        if x=="-v":
            src,dst,mode=a[i+1].split(":")
            mounts.append(dict(Source=src,Destination=dst,RW=mode=="rw",Type="bind"))
    if case=="domain": env.append("ROS_DOMAIN_ID=224")
    if case=="missing": mounts.pop()
    if case=="duplicate": mounts.append(mounts[0])
    if case=="source": mounts[-1]["Source"]="/wrong"
    if case=="rw": mounts[4]["RW"]=False
    if case=="malformed": mounts[0]=None
    record=dict(Id="b"*64 if case=="wrong" else cid,Name="/"+name,State=dict(Status=status,Running=False),
        Image=dict(x.split("=",1) for x in env)["TAG_CH2_IMAGE_ID"],
        HostConfig=dict(Runtime="bad" if case=="g0" else "runc",NetworkMode="bridge",ShmSize=1073741824),
        Config=dict(User="",Env=env),Mounts=mounts)
    if started and case=="end_wrong": record["Id"]="b"*64
    finish(0,json.dumps([record]))
if args == ["start","-a",cid]:
    (root/"started").touch()
    if case.startswith("ready"):
        ep=root/"ev"/"episode"
        ep.mkdir(parents=True)
        def emit(path,data):
            path.write_text(json.dumps(data))
        result=ep/"readiness_only_result.json"
        emit(result,dict(status="READY_NO_START",cleanup_status="PASS",start_request_state="NOT_SENT",explorer_start_sent=False))
        for base in (ep,ep.parent):
            emit(base/"critical_evidence_index.json",dict(files={str(result.relative_to(base)):dict(sha256=hashlib.sha256(result.read_bytes()).hexdigest())}))
        emit(ep/"episode_request.json",dict(status="READINESS_ONLY",formal_episode_admission="NOT_ADMITTED"))
        emit(ep/"runner_invocation_status.json",dict(runner_exit_code=0))
        emit(ep/"metric_finalization_status.json",dict(metric_finalization_status="NOT_APPLICABLE",episode_final_admission="NOT_APPLICABLE"))
    finish(17 if case=="nonzero" else 0)
if args == ["rm",cid]:
    (root/"removed").touch()
    finish(1 if case=="remove" else 0)
finish(99)
'''


class WrapperTests(unittest.TestCase):
    def test_lifecycle(self):
        with tempfile.TemporaryDirectory(prefix="wrapper test ") as tmp:
            base = Path(tmp)
            repo = _init_temp_repo(base)
            rel = "scripts/c4/check_and_reserve_run_identity.py"
            registrar = repo / rel
            registrar.parent.mkdir()
            src = (ROOT / rel).read_text()
            default = "/home/robot/TAG_CH2_RUN_ID_REGISTRY.json"
            self.assertEqual(src.count(default), 1)
            registrar.write_text(src.replace(default, str(base / "registry.json")))
            _git(repo, "add", rel)
            _git(repo, "commit", "-m", "fixture only")
            (base / "deployment_manifest.json").write_text(json.dumps(
                {"algorithm_source_sha": _git(repo, "rev-parse", "HEAD")}))
            for tool in ("docker", "xdpyinfo"):
                (base / tool).write_text(STUB)
                (base / tool).chmod(0o700)
            for tool in ("git", "python3", "dirname", "basename", "id", "mkdir", "grep"):
                (base / tool).symlink_to("/usr/bin/" + tool)
            early = "first g0 domain missing duplicate source rw malformed wrong".split()
            for case in early + "create_fail invalid normal ready nonzero end end_wrong remove exists daemon collision busy".split():
                with self.subTest(case=case):
                    root = base / case
                    root.mkdir()
                    registry = base / "registry.json"
                    if registry.exists():
                        registry.rename(base / previous / "registry.json")
                    previous = case
                    mode = "--readiness-only" if case == "ready" else "--real-execution-authorized"
                    proc = subprocess.run(["/bin/bash", "scripts/e2/run_ch2_formal_bookstore.sh",
                        mode, "--deployment", tmp, "--evidence", str(root / "ev"),
                        "--run-id", "89001", "--algorithm", "full_plancost", "--seed", "42"],
                        cwd=repo, env=dict(PATH=tmp, CASE_ROOT=str(root), PYTHONDONTWRITEBYTECODE="1"),
                        capture_output=True, text=True)
                    self.assertEqual(proc.returncode, {"normal": 0, "ready": 0, "nonzero": 17}.get(case, 78), proc.stderr)
                    calls = [json.loads(line) for line in (root / "calls").read_text().splitlines()]
                    print(case, proc.returncode, json.dumps(calls))
                    self.assertNotIn(99, [rc for _, rc in calls])
                    ops = [args[0] for args, _ in calls if args]
                    self.assertEqual(ops[:3], ["image", "ps", "create"])
                    if case in ("create_fail", "invalid"):
                        self.assertEqual(len(ops), 3)
                        continue
                    self.assertEqual(ops[3], "inspect")
                    self.assertEqual(ops.count("start"), int(case not in early))
                    self.assertEqual(ops.count("rm"), int(case not in ("wrong", "busy", "end_wrong")))
                    if "rm" in ops:
                        self.assertEqual(ops[-3:], ["rm", "inspect", "ps"])
                    if case not in early:
                        self.assertEqual(ops[4:6], ["start", "inspect"])
                    if case == "ready":
                        self.assertEqual(json.loads((root / "ev.readiness_final.json").read_text())["status"], "READY_NO_START")
                    if case in early and case not in ("first", "malformed"):
                        self.assertIn("G0_RUNTIME_COMPARISON_FAILED", proc.stderr)
                    self.assertTrue((root / "ev.cleanup.txt").exists())
