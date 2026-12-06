from pathlib import Path
from collections import defaultdict
root=Path(__file__).resolve().parent.parent
recipes={}
for line in (root/'evidence/annotations.txt').read_text().splitlines():
    if line.startswith('@'):
        rows=defaultdict(list);recipes[line[1:]]=rows
    else:
        n,s=line.split('|',1);rows[int(n)].append(s)
for path,rows in recipes.items():
    src=(root/'base'/path).read_text(); lines=src.split('\n');out=[]; inserted=[]
    for i,l in enumerate(lines,1):
        for s in rows.get(i,[]):
            inserted.append(len(out));out.append(l[:len(l)-len(l.lstrip())]+('/// ' if s.startswith('@') else '// ')+s)
        out.append(l)
    target=root/'candidate'/path;target.write_text('\n'.join(out)); assert '\n'.join(l for i,l in enumerate(out) if i not in set(inserted))==src
    print(path,len(inserted),'comment lines; reversible exact PASS')
