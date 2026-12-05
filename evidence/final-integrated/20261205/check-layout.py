from pathlib import Path
import re
root=Path(__file__).resolve().parent
names=['CdrBuffer','CdrBuffer::ReadTransaction','CdrBuffer::WriteTransaction','CdrBuffer::ScopedOrigin','CdrSizeCalculator','Encapsulation']
def parse(path):
    s=path.read_text(); d={}
    for n in names:
        x=re.search(r'^\s*0 \| (?:class|struct) dds::cdr::'+re.escape(n)+r'\n.*?\[sizeof=.*?\]',s,re.M|re.S)
        assert x,n
        d[n]=x.group().strip()
    return d
old=parse(root/'layout-abi-old.log');new=parse(root/'layout-candidate.log')
for kind,d in [('abi-old',old),('candidate',new)]: (root/f'layout-{kind}-selected.txt').write_text('\n\n'.join(d.values())+'\n')
for n in names:
    print(n,re.search(r'\[sizeof=(\d+).*?align=(\d+)',old[n],re.S).groups(),re.search(r'\[sizeof=(\d+).*?align=(\d+)',new[n],re.S).groups())
    o=old[n].splitlines();a=new[n].splitlines(); assert all(l in a for l in o),n
    print('old layout lines preserved; added', [l for l in a if l not in o])
