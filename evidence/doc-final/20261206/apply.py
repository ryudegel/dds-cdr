from pathlib import Path
from collections import defaultdict
root=Path(__file__).resolve().parent.parent
rows={}
for line in (root/'evidence/annotations.txt').read_text().splitlines():
 if line.startswith('@'): path=line[1:]; rows[path]=defaultdict(list)
 else:
  n,c=line.split('|',1); rows[path][int(n)].append(c)
for path,ins in rows.items():
 src=(root/'base'/path).read_text(); lines=src.splitlines(keepends=True); out=[]; inserted=set()
 for i,l in enumerate(lines,1):
  for c in ins.get(i,[]):
   c=c.lstrip(); indent=l[:len(l)-len(l.lstrip())]; inserted.add(len(out)); out.append(indent+c+'\n')
  out.append(l)
 assert ''.join(l for i,l in enumerate(out) if i not in inserted)==src
 assert all(out[i].lstrip().startswith('//') for i in inserted)
 (root/'candidate'/path).write_text(''.join(out))
 print(path,len(inserted),'PASS original restored')
