import csv,statistics,sys
from pathlib import Path
for path in sys.argv[1:]:
 p=Path(path)
 rr=list(csv.DictReader(open(p/'matrices.csv')))
 ww=list(csv.DictReader(open(p/'windows.csv')))
 print(path,'lost/total',sum(int(r['lost']) for r in rr),sum(int(r['submitted']) for r in rr))
 for pred in [True,False]:
  z=[r for r in rr if (r['frozen_occupancy']!=r['frozen_cost'])==pred]
  print('different_at_freeze',pred,'failed/total',sum(r['status']!='ok' for r in z),len(z),'lost',sum(int(r['lost']) for r in z),'successful',[r['id'] for r in z if r['status']=='ok'])
 for flag in [True,False]:
  z=[r for r in ww if (int(r['rebuilds'])>0)==flag]
  if z:print('rebuilt',flag,'n',len(z),'median wall',round(statistics.median(float(r['wall_s']) for r in z),3),'before final sum',round(sum(float(r['before_final_s']) for r in z),3))
