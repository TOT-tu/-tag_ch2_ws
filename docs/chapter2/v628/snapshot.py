import hashlib,gzip,json,time
from pathlib import Path as P
r=P('runs/B0J_87013/episode/metrics/rolling_latest')
seen=set()
def sha(b):return hashlib.sha256(b).hexdigest()
while True:
 a=time.monotonic_ns(); w=time.time_ns(); b=time.monotonic_ns()
 with open("anchors.csv","a") as out: print(a,w,b,sep=",",file=out)
 try:
  raw=(r/'rolling_latest.json').read_bytes();m=json.loads(raw);k=m['stamp_ns']
  if k not in seen:
   b=(r/'rolling_latest.int8.gz').read_bytes()
   if sha(b)==m['compressed_sha256'] and sha(gzip.decompress(b))==m['data_sha256']:
    (P('snapshots')/f'{k}.json').write_bytes(raw);(P('snapshots')/f'{k}.gz').write_bytes(b);seen.add(k)
 except (FileNotFoundError,PermissionError,json.JSONDecodeError):pass
 if P('B0J_87013.rc').exists():break
 time.sleep(0.25)
print(len(seen))
