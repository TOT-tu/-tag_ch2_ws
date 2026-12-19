from pathlib import Path
import re,statistics,csv,collections,json
def rows(p):
 with open(p) as f:return list(csv.DictReader(f))
for name,p in [('87009','prior09'),('87011','prior11'),('87013','.')]:
 if not Path(p,'windows.csv').exists():continue
 ww=rows(Path(p,'windows.csv'));rr=rows(Path(p,'matrices.csv'))
 assert sum(int(r['rebuilds'])+1 for r in ww)==len(rr)
 dur=[float(r['wall_s']) for r in ww]
 q=sum(int(r['submitted']) for r in rr);lost=sum(int(r['lost']) for r in rr)
 print(name,'windows',len(ww),'rebuilds',len(rr)-len(ww),'lost/q',lost,q,'sum/mean/median/max wall',*[round(v,4) for v in (sum(dur),statistics.mean(dur),statistics.median(dur),max(dur))])
 for rebuild in [True,False]:
  z=[float(r['wall_s']) for r in ww if bool(int(r['rebuilds']))==rebuild]
  if z:print('rebuild',rebuild,len(z),round(statistics.median(z),4))
 if name!='87013':continue
 e=Path('runs/B0J_87013/episode')
 log=(e/'tag_ch2_online.log').read_text()
 obs=collections.defaultdict(list)
 for line in log.splitlines():
  if 'MATRIX_START decision=' not in line:continue
  v=dict(re.findall(r'(\w+)=(\w+)',line.split('MATRIX_START ')[-1]))
  obs[(v['decision'],v['batch'])].append(v)
 data=[]
 for r in rr:
  key=r['id'],r['batch'];x=obs.pop(key,[])
  if x:
   assert len(x)==2 and x[0]['state']=='WAIT' and x[1]['state'] in ('ALIGNED','EXPIRED')
   assert (int(x[1]['request_us'])>=400000)==(x[1]['state']=='EXPIRED')
   assert int(x[1]['wait_us'])>0
   if x[1]['state']=='ALIGNED':assert r['frozen_occupancy']==r['frozen_cost']
  data.append(dict(id=r['id'],batch=r['batch'],state=x[-1]['state'] if x else 'NO_WAIT',wait_ms=int(x[-1]['wait_us'])/1000 if x else 0,wall_s=r['wall_s'],submitted=r['submitted'],lost=r['lost'],status=r['status']))
 assert not obs
 with open('timing.csv','w') as f:
  w=csv.DictWriter(f,fieldnames=list(data[0]),lineterminator='\n');w.writeheader();w.writerows(data)
 for k in ('NO_WAIT','ALIGNED','EXPIRED'):
  z=[v for v in data if v['state']==k]
  print(k,len(z),'ok',sum(v['status']=='ok' for v in z),'wait_ms',round(sum(v['wait_ms'] for v in z),3),'lost',sum(int(v['lost']) for v in z))
