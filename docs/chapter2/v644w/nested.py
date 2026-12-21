from pathlib import Path
import xml.etree.ElementTree as E
from collections import Counter
m=E.parse('resolved')
print(len(m.findall('world/model')))
uris=Counter(x.text.strip() for x in m.iter('uri'))
for uri in uris:
 if uri.startswith("model://"):
  p=Path('assets')/uri[8:]
  assert p.is_file() and p.stat().st_size>0,p
  print(p,uris[uri])
 else: print(uri)
