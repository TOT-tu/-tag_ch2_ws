import xml.etree.ElementTree as ET,subprocess,zipfile,concurrent.futures,pathlib
urls=sorted({x.text.strip() for x in ET.parse('/home/robot/autonomous-exploration-demo-benchmark/simulation/worlds/warehouse/warehouse.sdf').iter('uri')})
def fetch(u):
 p=pathlib.Path('assets')/(u.split('/')[-1]+'.zip')
 if not zipfile.is_zipfile(p):subprocess.run(['curl','-fsSL','--max-time','60','--retry','1',u.replace(' ','%20')+'.zip','-o',str(p)])
 print(p,p.stat().st_size if p.exists() else 0,zipfile.is_zipfile(p),flush=True)
 if zipfile.is_zipfile(p):
  with zipfile.ZipFile(p) as f:
   assert not f.testzip()
   f.extractall(p.with_suffix(''))
with concurrent.futures.ThreadPoolExecutor(4) as t:list(t.map(fetch,urls))
s=pathlib.Path('/home/robot/autonomous-exploration-demo-benchmark/simulation/worlds/warehouse/warehouse.sdf').read_text()
for u in sorted(urls,key=len,reverse=True):
 s=s.replace(u,'file:///assets/'+u.split('/')[-1]+'/model.sdf')
pathlib.Path('warehouse.sdf').write_text(s)
