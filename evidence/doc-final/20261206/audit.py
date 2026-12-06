from pathlib import Path
import hashlib,difflib,re
root=Path(__file__).resolve().parent.parent
paths=[l.split('  ',1)[1] for l in (root/'evidence/base-blobs.txt').read_text().splitlines()]
def blob(b):return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
manifest=[];counts=[]
for p in paths:
 a=(root/'reviewed'/p).read_bytes();b=(root/'candidate'/p).read_bytes();manifest.append(f'{blob(b)}  {p}')
 if not p.startswith(('include/','src/')):assert a==b,p;continue
 a1=a.decode().splitlines(keepends=True);b1=b.decode().splitlines(keepends=True)
 i=0;added=[];restored=[]
 for l in b1:
  if i<len(a1) and l==a1[i]:restored.append(l);i+=1
  else:assert l.lstrip().startswith('//'),(p,l);assert not l.rstrip().endswith('\\'),(p,l);added.append(l)
 assert i==len(a1) and ''.join(restored).encode()==a,p
 assert added and any(re.search('[가-힣]',l) for l in added),p
 counts.append((p,len(added)));print(p,len(added),'PASS')
(root/'evidence/candidate-blobs.txt').write_text('\n'.join(manifest)+'\n')
print('TOTAL',len(counts),sum(n for p,n in counts),'all original non-comment lines byte-identical; unchanged non-production files',len(paths)-len(counts))
