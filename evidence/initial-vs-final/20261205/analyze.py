import pandas as pd
from pathlib import Path
p=Path(__file__).parent
keys=['version','endian','fixture','bytes','mode']
frames=[]
for r in range(1,8):
 for i in range(5):
  f=pd.read_csv(p/f'p{i}-r{r}.csv');assert len(f)==896 and not f.duplicated(keys).any() and (f.ns>0).all();f['round']=r;f['profile']=i;frames.append(f)
d=pd.concat(frames,ignore_index=True);assert len(d)==31360
m=d.groupby(keys+['profile']).ns.median().unstack('profile');assert m.shape==(896,5) and not m.isna().any().any()
rat=m.div(m[0],axis=0).reset_index();rat.to_csv(p/'ratios-all.csv',index=False)
long=rat.melt(id_vars=keys,value_vars=[1,2,3,4],var_name='profile',value_name='ratio');long['size_group']=long.bytes.map(lambda x:'large' if x>=65536 else 'small')
summary=long.groupby(['size_group','profile','fixture','mode']).ratio.agg(['median','min','max','count']).reset_index();summary.to_csv(p/'summary.csv',index=False,float_format='%.6f')
for group in ['large','small']:
 for prof in [1,2,3,4]:
  s=summary[(summary.size_group==group)&(summary.profile==prof)];print(group,prof);print(s.pivot(index='fixture',columns='mode',values='median').round(4).to_string())
print('budget comparison ratios unlimited/default (median across conditions)')
for a,b in [(2,1),(4,3)]:
 for group,idx in [('large',m.index.get_level_values('bytes')>=65536),('small',m.index.get_level_values('bytes')<65536)]:
  print(a,b,group,(m[a]/m[b])[idx].median())
print('worst groups:');print(summary[(summary.size_group=='large')&(summary.profile.isin([1,3]))].sort_values('max',ascending=False).head(15).to_string(index=False))
print('total API repetitions:', d.reps.sum())
