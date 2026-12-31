import csv, statistics as st
from collections import defaultdict
times=defaultdict(list)
with open('timings.csv') as f:
    for row in csv.DictReader(f):
        if int(row['round'])>=2:
            times[(row['case'],int(row['width']),int(row['size']),int(row['flags']))].append(row)
assert len(times)==72 and all(len(v)==64 for v in times.values())
for new,old in [('control','base'),('auto','base'),('portable','plain'),('portable','base'),('auto','portable')]:
    vals={}
    for key,rows in times.items():
        change=[100*(float(r[new])/float(r[old])-1) for r in rows]
        vals[key]=st.median(change)
        if new=='portable' and old=='plain' and vals[key]>5 and sum(x>0 for x in change)>=44:
            print('check',key,round(vals[key],2),sum(x>0 for x in change))
    for label,subset in [
        ('all',list(vals.values())),
        ('swap',[v for k,v in vals.items() if k[0]=='swap']),
        ('strings',[v for k,v in vals.items() if k[0]=='string']),
        ('basic',[v for k,v in vals.items() if k[0]=='string' and not k[3]&2]),
        ('strict',[v for k,v in vals.items() if k[0]=='string' and k[3]&2])]:
        print(new,old,label,len(subset),*[round(f(subset),2) for f in [min,st.median,max]])
    for w in [1,2]:
        print(new,old,'mixed LE strict 4096B read/write',w,*[round(vals['string',w,4096,i],2) for i in [2,3]])
