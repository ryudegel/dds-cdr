import csv,statistics as st
from pathlib import Path
p=Path(__file__).parent
keys=['version','endian','policy','bytes','pattern','mode']; data={}
for rev in ('base','swar','chunk'):
 d={}
 for r in range(1,8):
  with (p/f'{rev}-{r}.csv').open() as f: rows=list(csv.DictReader(f))
  assert len(rows)==288,len(rows)
  assert len({tuple(int(x[k]) for k in keys) for x in rows})==288
  for x in rows:d.setdefault(tuple(int(x[k]) for k in keys),[]).append(float(x['ns']))
 assert all(len(v)==7 for v in d.values())
 data[rev]={k:st.median(v) for k,v in d.items()}
 assert data[rev].keys()==data['base'].keys()
ratios={r:{k:v/data['base'][k] for k,v in data[r].items()} for r in ('swar','chunk')}
with (p/'ratios.csv').open('w') as f:
 w=csv.writer(f);w.writerow(keys+['base_ns','swar_ns','chunk_ns','swar_base','chunk_base','chunk_swar'])
 for k,v in data['base'].items():w.writerow(list(k)+[v,data['swar'][k],data['chunk'][k],ratios['swar'][k],ratios['chunk'][k],data['chunk'][k]/data['swar'][k]])
print('conditions',len(data['base']),'total batches',len(data['base'])*21)
print('endian values',sorted({k[1] for k in data['base']}))
for end in sorted({k[1] for k in data['base']}):
 for pattern in (0,1,2):
  for mode in range(2 if pattern==2 else 4):
   ks=[k for k in data['base'] if k[1]==end and k[3]>=65536 and k[4:]==(pattern,mode)]
   a=[ratios['swar'][k] for k in ks];b=[data['chunk'][k]/data['swar'][k] for k in ks]
   print(end,pattern,mode,len(ks),'swar/base median worst',round(st.median(a),6),round(max(a),6),'chunk/swar median worst',round(st.median(b),6),round(max(b),6))
for mode in range(4):
 ks=[k for k in data['base'] if k[3]==128 and k[4]<2 and k[5]==mode];a=[ratios['swar'][k] for k in ks];b=[data['chunk'][k]/data['swar'][k] for k in ks];print('small',mode,round(st.median(a),6),round(max(a),6),round(st.median(b),6),round(max(b),6))
