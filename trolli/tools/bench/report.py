#!/usr/bin/env python3
# report.py <results.db> <output of howfar.py> <out folder>
# writes benchmark.csv (one row per test, fastest run counts), tables.txt and the table "compared" in the database
import sqlite3,sys,csv,collections,re
c=sqlite3.connect(sys.argv[1]); out=sys.argv[3]
V=['0.5.0','0.5.1','0.5.2']
STEPS=['load','cut into layers','walls','infill','bridges','supports','tower and brim','seams and G-code','end']
best={}; md=collections.defaultdict(set); ram={}
for i,t,v,e,s,r,h in c.execute('select id,test,version,exit,seconds,ram_mb,md5 from runs'):
    if e!=0 or v not in V: continue
    md[t,v].add(h); ram[t,v]=min(r,ram.get((t,v),1e9))
    if (t,v) not in best or s<best[t,v][1]: best[t,v]=(i,s)
far={}
for l in open(sys.argv[2]):
    m=re.match(r'(\S+)\s+tiny\s+(\d+) \(max ([\d.]+) mm, E ([\d.]+)\)\s+moved\s+(\d+)',l)
    if m: far[m[1]]=(int(m[2]),float(m[3]),int(m[5]))
def verdict(t,a,b):
    A,B=md[t,a],md[t,b]
    if not A and not B: return 'no G-code'
    if not A or not B: return 'only '+(a if A else b)+' finishes'
    if t.startswith(('t-fuzzy','t-all-bunny')): return 'random on purpose (fuzzy skin)'
    if 'lightning' in t: return 'lightning infill (random before 0.5.2)'
    if A==B and len(A)==1: return 'identical'
    if a=='0.5.0': return 'supports or brim' + (' (random in 0.5.0)' if len(A)>1 else '')
    if len(A)>1 or len(B)>1 or t not in far: return 'CHECK'
    return 'some inner walls start elsewhere' if far[t][2] else 'last digit (up to %.3f mm)'%max(far[t][1],0.001)
rows=[]; c.execute('drop table if exists compared'); c.execute('create table compared(test text,old text,new text,result text)')
for t,g,o,tr,cfg in c.execute('select name,grp,objects,triangles,settings from tests order by grp,rowid').fetchall():
    d=dict(group=g,test=t,objects=o,triangles=tr,settings=cfg)
    for v in V:
        if (t,v) in best:
            i,s=best[t,v]; d['seconds '+v]=round(s,2); d['ram_mb '+v]=ram[t,v]
            st=dict(c.execute('select step,seconds from steps where run=?',(i,)))
            for k in STEPS: d[k+' '+v]=round(st.get(k,0),2)
    for a,b in zip(V,V[1:]): d[f'gcode {a} = {b}']=verdict(t,a,b); c.execute('insert into compared values(?,?,?,?)',(t,a,b,verdict(t,a,b)))
    rows.append(d)
c.commit(); keys=[]
for d in rows: keys+=[k for k in d if k not in keys]
with open(out+'/benchmark.csv','w',newline='') as f: w=csv.DictWriter(f,keys); w.writeheader(); w.writerows(rows)
full=[d for d in rows if all('seconds '+v in d for v in V)]
P=[]; pc=lambda a,b:'%.0f %%'%(100*(1-b/a))
def total(R,k): return [sum(d[f'{k} {v}'] for d in R) for v in V]
def groups(k,fmt):
    G=collections.OrderedDict()
    for d in full: G.setdefault(d['group'],[]).append(d)
    for g,R in list(G.items())+[('**All**',full)]:
        a=total(R,k); P.append('| %s | %d | %s | %s |'%(g,len(R),' | '.join(fmt%x for x in a),pc(a[0],a[2])))
H='| Group | Tests | '+' | '.join(V)+' | Less than 0.5.0 |\n|---|---|---|---|---|---|'
P.append(H); groups('seconds','%.0f s'); P+=['',H]; groups('ram_mb','%d MB')
P+=['','| Step | '+' | '.join(V)+' | Less than 0.5.0 |\n|---|---|---|---|---|']
for k in STEPS:
    a=total(full,k); P.append('| %s | %s | %s |'%(k,' | '.join('%.0f s'%x for x in a),pc(a[0],a[2]) if a[0] else ''))
for a,b in zip(V,V[1:]):
    P+=['',f'| G-code {a} and {b} | Tests |\n|---|---|']
    n=collections.Counter(re.sub(r' \(up to.*','',d[f'gcode {a} = {b}']) for d in rows)
    P+=['| %s | %d |'%x for x in n.most_common()]
P+=['','| Test | Objects | Triangles | '+' | '.join(V)+' | Less than 0.5.0 | G-code 0.5.0 = 0.5.1 | G-code 0.5.1 = 0.5.2 |\n|---|---|---|---|---|---|---|---|---|']
for d in rows:
    a,b=d.get('seconds 0.5.0'),d.get('seconds 0.5.2')
    P.append('| %s | %d | %s | %s | %s | %s | %s |'%(d['test'],d['objects'],format(d['triangles'],','),' | '.join('%.2f s'%d['seconds '+v] if 'seconds '+v in d else '-' for v in V),pc(a,b) if a and b else '',d['gcode 0.5.0 = 0.5.1'],d['gcode 0.5.1 = 0.5.2']))
open(out+'/tables.txt','w').write('\n'.join(P)+'\n'); print('\n'.join(P))
