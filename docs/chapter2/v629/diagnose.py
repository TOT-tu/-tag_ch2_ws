from pathlib import Path
import csv,re,json,statistics,hashlib
for r in csv.DictReader(open('originals.csv')):
 b=Path(r['copy']).read_bytes()
 assert len(b)==int(r['bytes']) and hashlib.sha256(b).hexdigest()==r['sha256']
for d in sorted(Path('raw').iterdir()):
 f=(d/'frontier_explorer.log').read_text()
 b=(d/'benchmark.log').read_text()
 start=float(next(re.search(r'\[(\d+\.\d+)\]',s)[1] for s in f.splitlines() if 'TAG_CH2 decision requested;' in s))
 end=float(next(re.search(r'\[(\d+\.\d+)\]',s)[1] for s in f.splitlines() if 'Exploration finished, returning to start pose' in s))
 times=[float(t) for t in re.findall(r'\[(\d+\.\d+)\].*global_costmap.*StaticLayer: Resizing costmap',b) if start<=float(t)<=end]
 gaps=[y-x for x,y in zip(times,times[1:])]
 print(d.name,'resize messages',len(times),'wall gaps min median max',*[round(fn(gaps),3) for fn in (min,statistics.median,max)],'compute_ack_timeouts',b.count('acknowledge goal request for compute_path_to_pose'),'follow_halt_errors',b.count('Failed to get result for follow_path in node halt!'))
 if d.name=='87013':
  for s in (d/'tag_ch2_online.log').read_text().splitlines():
   if 'state=WAIT ' not in s:continue
   a=float(re.search(r'\[(\d+\.\d+)\]',s)[1])
   print('decision',re.search(r'decision=(\d+)',s)[1],'next resize log ms',round(1000*(min(t for t in times if t>a)-a),2))
  assert end<float(re.search(r'\[(\d+\.\d+)\].*acknowledge goal request for compute_path_to_pose',b)[1])
