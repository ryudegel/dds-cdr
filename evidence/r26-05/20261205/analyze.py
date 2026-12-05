import csv,statistics as st
from pathlib import Path
p=Path(__file__).parent;keys=['version','endian','policy','bytes','kind','mode'];d={}
for rev in ('base','candidate'):
 x={}
 for r in range(1,8):
  rows=list(csv.DictReader((p/f'{rev}-{r}.csv').open()));assert len(rows)==256
  assert len({tuple(int(z[k]) for k in keys) for z in rows})==256
  for z in rows:x.setdefault(tuple(int(z[k]) for k in keys),[]).append(float(z['ns']))
 assert all(len(v)==7 for v in x.values());d[rev]={k:st.median(v) for k,v in x.items()}
assert d['base'].keys()==d['candidate'].keys()
r={k:d['candidate'][k]/v for k,v in d['base'].items()}
with (p/'ratios.csv').open('w') as f:
 w=csv.writer(f);w.writerow(keys+['base_ns','candidate_ns','ratio']);w.writerows([*k,d['base'][k],d['candidate'][k],v] for k,v in r.items())
for size in (128,65536):
 for k in range(4):
  for m in range(2):
   x=[v for key,v in r.items() if (key[3]==128 if size==128 else key[3]>=65536) and key[4:]==(k,m)]
   print(size,k,m,len(x),round(st.median(x),6),round(max(x),6),round(min(x),6))
