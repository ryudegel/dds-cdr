import csv,statistics as st
def data(m):
 ds=[]
 for i in range(7,13):
  with open(f'out/{m}-{i}.csv') as f:
   next(f);ds.append({tuple(r[1:6]):float(r[-1]) for r in csv.reader(f)})
 return {k:st.median(d[k] for d in ds) for k in ds[0]}
a,b=map(data,['base','candidate'])
for mode in '01':
 for w in ['1','2','4','8','16','all']:
  keys=[k for k in a if k[-1]==mode and (w=='all' or k[2]==w)]
  x,y=[st.mean(d[k] for k in keys) for d in [a,b]]
  print(mode,w,round(x,2),round(y,2),round(y/x,3))
