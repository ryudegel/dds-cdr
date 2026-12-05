import csv,statistics as st
from pathlib import Path
root=Path(__file__).parent
keys=('version','endian','policy','bytes','pattern','mode')
for name,p in [('v1',root/'v1'),('v2',root)]:
 d={}
 for rev in ('base','candidate'):
  a={}
  for j in range(1,8):
   rows=list(csv.DictReader((p/f'{rev}-{j}.csv').open()));assert len(rows)==768
   assert len({tuple(int(x[k]) for k in keys) for x in rows})==768
   for x in rows:
    k=tuple(int(x[v]) for v in keys);a.setdefault(k,[]).append(float(x['ns']))
  assert all(len(v)==7 for v in a.values());d[rev]={k:st.median(v) for k,v in a.items()}
 assert d['base'].keys()==d['candidate'].keys()
 r={k:d['candidate'][k]/v for k,v in d['base'].items()}
 with (p/'ratios.csv').open('w') as f:
  w=csv.writer(f);w.writerow([*keys,'base_ns','candidate_ns','ratio']);w.writerows([*k,d['base'][k],d['candidate'][k],v] for k,v in r.items())
 print(name,'conditions',len(r),'batches',len(r)*14)
 for policy in (0,1):
  for small in (False,True):
   print('policy',policy,'128B' if small else 'large')
   for pattern in range(8):
    stats=[]
    for m in range(3):
     a=[v for k,v in r.items() if k[2]==policy and (k[3]==128 if small else k[3]>=65536) and k[4:]==(pattern,m)]
     stats.append((round(st.median(a),6),round(max(a),6)))
    print(pattern,stats)
