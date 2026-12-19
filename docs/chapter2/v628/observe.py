import json,re,collections,math,csv
from pathlib import Path
p=Path('runs/B0J_87013'); e=p/'episode';nav=e/'nav_diagnostic'
l=(e/'frontier_explorer.log').read_text()
def data(f):
 for line in (nav/(f+'.jsonl')).read_text().splitlines():
  try:r=json.loads(line)
  except json.JSONDecodeError:continue
  if r['record_validity']=='VALID':yield r['latest_clock_ns']/1e9,r['payload'],r.get('goal_uuid')
fb=list(data('navigate_feedback')); od=list(data('odom_pose'))
goals=re.findall(r'dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=(\w+)',l)
ends=dict(re.findall(r'NavigateToPose terminal_status=(\d+) goal_uuid=(\w+)',l)[i][::-1] for i in range(l.count('NavigateToPose terminal_status=')))
cancels=dict(re.findall(r'PREEMPTION_EVALUATED dispatch_id=(\d+).*?cancel_reason=([^\n]+)',l))
rows=[]
for i,u in goals:
 q=[(t,v) for t,v,g in fb if g==u]
 if not q:print('missing feedback',i);continue
 a=q[0][0];b=q[-1][0]
 pts=[(t,x['position']['x'],x['position']['y']) for t,x,_ in od if a<=t<=b]
 moved=sum(math.dist(x[1:],y[1:]) for x,y in zip(pts,pts[1:]))
 rows.append([i,u,ends.get(u),a,b,round(b-a,2),max(v['number_of_recoveries'] for t,v in q),round(moved,3),cancels.get(i,'')])
with open('goals.csv','w') as f:
 w=csv.writer(f,lineterminator="\n");w.writerow(['id','uuid','terminal','start','end','span','recoveries','odom','cancel']);w.writerows(rows)
print('goals',len(goals),'feedback',len(rows),'terminal',collections.Counter(ends.values()),'stall',l.count('cancel_reason=FULL_NAVIGATION_NO_PROGRESS'))
print('longest',sorted(rows,key=lambda x:x[5],reverse=True)[:2])
