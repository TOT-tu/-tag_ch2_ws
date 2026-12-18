from pathlib import Path
import subprocess,csv
r=Path.home()/'TAG_CH2_V619/source/scripts'
w=(r/'e2/run_ch2_formal_bookstore.sh').read_text()
e=(r/'e1/run_e1_online.sh').read_text()
w=w[w.index('if [[ "$mode" == --readiness-only ]]; then\n  case'):w.index('[[ ! -e "$evidence" ]] || { echo EVIDENCE_PATH_ALREADY_EXISTS',w.index('if [[ "$mode" == --readiness-only ]]; then\n  case'))]
e=e[e.index('if [[ "$SCENE" != bookstore ||'):e.index('IDENTITY_SHA256="NOT_SUPPLIED"')]
assert 'docker' not in w+e and 'source ' not in w+e and 'launch' not in w+e
with open('entry.csv','w') as f:
 wr=csv.writer(f,lineterminator='\n');wr.writerow(['scene','start','mode','wrapper','E1'])
 for scene,prefix in [('bookstore','S'),('corridor','C')]:
  for i in range(3):
   for ready in [True,False]:
    st=prefix+str(i);mode='--readiness-only' if ready else '--real-execution-authorized'
    tests=[(w,dict(scene=scene,start_selector=st,mode=mode)),(e,dict(SCENE=scene,START_NAME=st,PREFLIGHT_ONLY='false',READINESS_ONLY=str(ready).lower(),IDENTITY_MANIFEST='stub'))]
    result=[]
    for code,env in tests:
     p=subprocess.run(['/bin/bash','-eu','-c',code],env=env,capture_output=True,text=True)
     assert p.returncode==(0 if ready or st in ['S0','S1'] else 78)
     result.append(p.stderr.strip() or 'ALLOW_BRANCH')
    wr.writerow([scene,st,mode,*result])
