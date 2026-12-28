# export.py <show folder> <out.json>: everything the page needs, from results.db, grid.db and same.json. The fastest run counts.
import sqlite3,json,sys,os,collections
B,out=sys.argv[1:3]; T=json.load(open(B+'/proj/tests.json')); db=sqlite3.connect(B+'/results.db'); g=sqlite3.connect(B+'/grid.db')
R=collections.defaultdict(list)
for t,v,p,x,s,r,m,gr,ps,ly in db.execute('select test,version,phase,exit,seconds,ram_mb,md5,filament_g,print_s,layers from runs'): R[t,v,p].append((x,s,r,m,gr,ps,ly))
def best(t,v,p='timed'):
    q=R.get((t,v,p),[]); ok=[a for a in q if a[0]==0 and a[3]]
    if ok: b=min(ok,key=lambda a:a[1]); return dict(s=round(b[1],2),r=min(a[2] for a in ok),g=b[4],p=b[5],n=len(ok),k=len({a[3] for a in ok}),w=round(max(a[1] for a in ok)/b[1]-1,3))
    return dict(s=None,e='time' if any(a[0]==-99 for a in q) else 'fail') if q else None
SAME=json.load(open(B+'/same.json')) if os.path.exists(B+'/same.json') else {}
NOT=collections.defaultdict(set)   # settings a version does not know or did not take over: no comparison
for t,v,m in db.execute("select test,version,message from runs where message like '%not taken%'"): NOT[t].add(v)
tests=[]
for t in T:
    o,n=best(t['name'],'original'),best(t['name'],'0.5.2')
    if not o and not n: continue
    if '0.5.2' in NOT[t['name']]: continue   # the setting had no effect in our test
    if 'original' in NOT[t['name']]: o=dict(s=None,e='new')
    d=dict(n=t['name'],g=t['group'],x=t.get('x'),y=t.get('series'),tri=t['triangles'],ob=t['objects'],o=o,t=n)
    for k in ('key','label','cat','default','ours'):
        if t.get(k): d[k]=t[k]
    if t['name'][:2] in('t-','c-'): d['cfg']={k:(','.join(v) if isinstance(v,list) else v) for k,v in t['cfg'].items()}
    if t['name'] in SAME: d['same']=SAME[t['name']]
    tests.append(d)
cores=[]
for t in T:
    q={c:[best(t['name'],v,'cores%d'%c if c!=8 else 'timed') for v in('original','0.5.2')] for c in(1,2,4,8,16)}
    if q[1][0] or q[1][1]: cores.append(dict(n=t['name'],c={c:[a and a.get('s') for a in v] for c,v in q.items()}))
G=collections.defaultdict(list); N=0
for l,tr,cp,k,s,c,x,sec,ram,ly,fg in g.execute('select level,triangles,copies,kind,slicer,cores,exit,seconds,ram_mb,layers,filament_g from runs'):
    G[l,cp,k,c,s].append((x,sec,ram,ly,fg)); N+=x!=-98
grid={}
for (l,cp,k,c,s),q in G.items():
    ok=[a for a in q if a[3]]
    v=[round(min(a[1] for a in ok),2),min(a[2] for a in ok),min(ok)[4],len(ok)] if ok else [None,None,None,'time' if any(a[0] in(-99,-98) for a in q) else 'fail']
    grid.setdefault('%d-%d-%s-%d'%(l,cp,k,c),{})[s]=v
runs=db.execute("select count(*) from runs").fetchone()[0]+N
json.dump(dict(tests=tests,cores=cores,grid=grid,runs=runs,files=len(T)+36),open(out,'w'),separators=(',',':')); print(len(tests),'tests',len(grid),'combinations',runs,'runs',os.path.getsize(out)//1024,'KB')
