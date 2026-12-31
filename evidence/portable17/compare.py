import csv,ctypes as c,os,random,statistics as st,sys
from collections import defaultdict
rng=random.Random(17)
modes=['base','control','auto','plain','portable']
data=defaultdict(lambda:defaultdict(list))
def run():
    lib={}
    for m in modes:
        x=c.CDLL('./'+m+'.so')
        x.measure.argtypes=[c.c_size_t,c.c_size_t,c.c_bool]
        x.strings.argtypes=[c.c_uint]*3
        x.measure.restype=x.strings.restype=c.c_double
        lib[m]=x
    cases=[('swap',w,n,o) for w in (2,4,8,16) for n in (0,3,1025) for o in (0,1)]
    cases += [('string',w,n,o+flags) for w in (1,2) for n in (16,128,4096) for flags in (0,2,14,18) for o in (0,1)]
    with open('timings.csv','w',newline='') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow(['round','case','width','size','flags']+modes)
        order=modes.copy()
        for i in range(int(os.getenv('ROUNDS','64'))+2):
            rng.shuffle(cases)
            for case,w,n,flags in cases:
                rng.shuffle(order)
                times={}
                for mode in order:
                    fun=lib[mode].strings if case=='string' else lib[mode].measure
                    times[mode]=round(fun(w,n,flags),4)
                out.writerow([i,case,w,n,flags]+[times[m] for m in modes])
            f.flush()
if len(sys.argv)==1:run()
with open('timings.csv') as f:
    for row in csv.DictReader(f):
        if int(row['round'])<2:continue
        key=(row['case'],int(row['width']),int(row['size']),int(row['flags']))
        for m in modes:data[key][m].append(float(row[m]))
with open('summary.csv','w',newline='') as f:
    out=csv.writer(f,lineterminator='\n')
    out.writerow(['case','width','size','flags','op']+[m+'_ns' for m in modes]+[k for m in modes[1:] for k in (m+'_delta_pct',m+'_slower')])
    for key,x in sorted(data.items()):
        vals=[]
        for mode in modes[1:]:
            pct=[100*(b/a-1) for a,b in zip(x['base'],x[mode])]
            vals.extend([round(st.median(pct),2),sum(p>0 for p in pct)])
        out.writerow([*key,'write' if key[-1]&1 else 'read']+[round(st.median(x[m]),3) for m in modes]+vals)
