"""Check actual log output from the network-isolated ROS test fixtures, never a real run."""
from pathlib import Path
import re
import sys

def audit(text):
    assert text.count('\nPASS_TARGET ')==8
    assert 'FAILED:' not in text and '[  FAILED  ]' not in text
    records=[dict(re.findall(r'(\w+)=([^ ]+)',x)) for x in text.splitlines() if 'CH2_TIMING phase=' in x]
    def one(phase,session=None,decision=None):
        hits=[e for e in records if e['phase']==phase and
              (session is None or e.get('session')==session) and
              (decision is None or e.get('decision')==str(decision))]
        assert len(hits)==1,(phase,hits)
        return hits[0]
    def ns(e,key='ns'):return int(e[key])
    def sequence(name,*values):
        assert min(values)>0 and sorted(values)==list(values),(name,values)
        print(name, 'interval_us', *[round((b-a)/1000,3) for a,b in zip(values,values[1:])])
    for k in (1,2):
        rx,sync,matrix,tx=[one(p,'r2-b07-closed-loop',k) for p in ['request_rx','inputs','matrix','result_tx']]
        assert int(tx['rebuild'])==(k==1)
        sequence('adapter_'+str(k),ns(rx),ns(sync,'aligned_ns'),ns(sync),ns(matrix),
                 ns(matrix,'end_ns'),ns(tx),ns(tx,'end_ns'))
    req,goal,accepted=[one(p,'test-session',61) for p in ['request','goal_send','goal_response']]
    assert accepted['accepted']=='1' and goal['dispatch']==accepted['dispatch']
    # This fixture deliberately delivers a late stale duplicate.
    rx=min(ns(e) for e in records if e['phase']=='result_rx' and e['decision']=='61')
    sequence('explorer_61',ns(req),ns(req,'end_ns'),rx,ns(goal),ns(accepted))
    start=one('recovery_begin','test-session',62)
    timer=one('recovery_timer')
    sequence('rebuild_62',ns(one('result_rx','test-session',62)),ns(start),ns(timer),ns(timer,'end_ns'))
    assert ns(timer,'end_ns')-ns(timer)>=200_000_000
    print('PASS isolated fixture timing')
if __name__=='__main__':audit(Path(sys.argv[1]).read_text())
