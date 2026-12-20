"""Standalone Linux fixture. Only its own new-session children receive signals."""
import ctypes
import hashlib
import os
from pathlib import Path
import signal
import subprocess
import sys
import time
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[3]))
from scripts.e1 import runtime_guards as guard

if not __debug__ or __name__ != "__main__":
    raise RuntimeError("Run standalone with assertions enabled")
# Reap test grandchildren locally even after the bash leader exits.
assert ctypes.CDLL(None).prctl(36,1,0,0,0)==0  # PR_SET_CHILD_SUBREAPER
raw=(Path.home()/"autonomous-exploration-demo-benchmark/launch.sh").read_bytes()
assert hashlib.sha256(raw).hexdigest()=="8813cea52654d9c1c880886f18f6007addbf59a55d0bdce9c29f7862dc829fdb"
trap="\n".join(raw.decode().splitlines()[142:151])
assert trap.endswith("trap cleanup EXIT INT TERM")
worker="""import os,signal,sys,time
signal.signal(signal.SIGINT,signal.SIG_IGN)
signal.signal(signal.SIGTERM,signal.SIG_IGN)
print(os.getpid(),flush=True)
time.sleep(float(sys.argv[1]))
"""
for delay,timeout,expected in [(0.4,1,True),(9,8,False)]:
    # Reuse only the verified trap and wait, never the benchmark launch commands.
    cmd=trap+'\n"$1" -c "$2" "$3" &\nNAV_PID=$!\nwait\n'
    sent=[]
    with subprocess.Popen(["bash","-c",cmd,"fixture",sys.executable,worker,str(delay)],
                          start_new_session=True, stdout=subprocess.PIPE, text=True) as leader:
        pid=int(leader.stdout.readline())
        identity=guard.capture_group(leader.pid)
        assert identity["ppid"]==os.getpid() and os.getpgid(pid)==os.getsid(pid)==leader.pid
        actual=os.killpg
        def checked(group,sig):
            assert group==leader.pid==os.getpgid(pid) and group!=os.getpgrp()
            sent.append(sig.name)
            actual(group,sig)
        start=time.monotonic()
        with patch.object(os,"killpg",checked):
            outcome=guard.bounded_terminate(identity,timeout)
        elapsed=time.monotonic()-start
        leader.wait(timeout=2)
        alive=guard._group_alive(leader.pid)
        print(delay,timeout,sent,round(elapsed,3),"confirmed",outcome,"remaining",alive,flush=True)
        assert outcome==expected and alive!=expected and sent==["SIGINT"]
        assert os.waitpid(pid,0)==(pid,0)
        assert not guard._group_alive(leader.pid)
        print("worker naturally exited, fixture reaped")
