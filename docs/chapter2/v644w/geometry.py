import numpy as np,xml.etree.ElementTree as ET,json
from pathlib import Path
w=Path('/home/robot/TAG_CH2_V644W')
t=np.fromfile(w/'assets/Warehouse/meshes/warehouse_colision.stl',offset=84,dtype='3f,(3,3)f,u2')['f1']
p=np.array([-12.97,8.23])
t=t[(t[:,:,2].max(1)>.12)&(t[:,:,2].min(1)<1.6),:,:2]
d=np.linalg.norm(np.maximum(0,np.maximum(t.min(1)-p,p-t.max(1))),axis=1).min()
out={'shell_lower_bound':float(d)}
for m in ET.parse(w/'resolved').findall('world/model'):
 x=np.linalg.norm(np.array(list(map(float,m.findtext('pose','0 0').split()))[:2])-p)
 if x<7:
  n=m.get('name')
  out[n]=x-(2.1 if n.startswith('barrier') else 1.0)
print(json.dumps(out))
assert min(out.values())>.55
