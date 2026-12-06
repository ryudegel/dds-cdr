#!/usr/bin/env python3
# Use Clang AST source locations to enumerate explicit function declarations and definitions.
# Implicit/compiler-generated special members and lambdas are not named API entries.
from pathlib import Path
import json,subprocess,re
root=Path(__file__).resolve().parent.parent
candidate=root/'candidate'
paths=sorted([*candidate.joinpath('src').glob('*.cpp'),*candidate.joinpath('include').rglob('*.h')])
files={p:p.read_bytes() for p in paths}
decoder=json.JSONDecoder(); inventory={}; unresolved=set()
kinds={'FunctionDecl','CXXMethodDecl','CXXConstructorDecl','CXXDestructorDecl','CXXConversionDecl'}
def all_nodes(n):
 yield n
 for child in n.get('inner',[]): yield from all_nodes(child)
def locate(n):
 l=n.get('loc',{});off=l.get('offset');name=n.get('name','')
 if off is None or not name:return None
 tok=(name.split('(')[0] if name.startswith('operator') else name).encode();tok=tok[:l.get('tokLen',len(tok))]
 if name.startswith('operator'):tok=b'operator'
 matches=[]
 for p,b in files.items():
  if l.get('file') and not Path(l['file']).resolve()==p:continue
  if b[off:off+len(tok)]!=tok:continue
  if 'line' in l and b[:off].count(b'\n')+1!=l['line']:continue
  if 'col' in l and off-b.rfind(b'\n',0,off)!=l['col']:continue
  matches.append(p)
 if len(matches)==1:return matches[0],off
 if len(matches)>1:
  if l.get('file'):return matches[0],off
  # AST location may omit repeated file fields. Match exact declaration source prefix.
  begin=n.get('range',{}).get('begin',{}).get('offset',off)
  q=[p for p in matches if re.search(rb'(?:\w|~|\*)\s*$',files[p][begin:off])]
  if len(q)==1:return q[0],off
 unresolved.add((name,off,tuple(str(x.relative_to(candidate)) for x in matches)))
 return None
for mode in ('normal','portable'):
 for p in candidate.joinpath('src').glob('*.cpp'):
  cmd=['clang++','-std=c++17','-fsyntax-only','-fparse-all-comments','-I'+str(candidate/'include'),'-Xclang','-ast-dump=json','-Xclang','-ast-dump-filter','-Xclang','dds::cdr']
  if mode=='portable':cmd+=['-U__SSE2__']
  text=subprocess.check_output(cmd+[str(p)],text=True);pos=0
  while pos<len(text):
   while pos<len(text) and text[pos].isspace():pos+=1
   if pos==len(text):break
   ast,pos=decoder.raw_decode(text,pos)
   for n in all_nodes(ast):
    if n.get('kind') not in kinds or n.get('isImplicit') or n.get('name') in ('operator()','__invoke'):continue
    loc=locate(n)
    if not loc:continue
    path,off=loc; key=(str(path.relative_to(candidate)),off)
    # Documentation may be inherited by a definition. Confirm local preceding comment lines
    # (allow template declarations and attributes/preprocessor around function signature).
    b=files[path];start=n.get('range',{}).get('begin',{}).get('offset',off)
    if start>off:start=off
    lno=b[:off].count(b'\n')+1
    line_index=b[:start].count(b'\n');ls=b.decode().splitlines();i=line_index-1;prev=[]
    while i>=0:
     line=ls[i].strip()
     if not line or line.startswith(('//','template','#','__attribute__','__declspec')):prev.append(line);i-=1
     else:break
    # At declaration/definition site, use AST FullComment (can also be a matching declaration).
    has_ko=any(re.search('[가-힣]',x.get('text','')) for c in n.get('inner',[]) if c.get('kind')=='FullComment' for x in all_nodes(c))
    local=bool(re.search('[가-힣]',' '.join(prev)))
    entry=inventory.setdefault(key,[lno,n.get('name'),False,False,set()]);entry[2]|=has_ko;entry[3]|=local;entry[4].add(mode)
for (p,off),(line,name,ko,local,modes) in sorted(inventory.items()):
 print(f'{p}:{line}\t{name}\tAST_KO={int(ko)}\tLOCAL_KO={int(local)}\t{",".join(sorted(modes))}')
print('explicit source locations',len(inventory),'Korean AST or preceding comment',sum(a[2] or a[3] for a in inventory.values()))
print('UNRESOLVED_LOCATIONS',len(unresolved))
for n,off,paths in sorted(unresolved): print('UNRESOLVED',n,off,paths)
for (p,off),a in inventory.items():
 if not(a[2] or a[3]):print('CHECK',p,a[:2])
