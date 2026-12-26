#!/usr/bin/python3
# ana.py <recording dir> -> <dir>/res.json : folded stacks for cpu, main-thread wait, live heap at peak, allocated bytes, number of allocations, timelines
import sys,struct,subprocess,bisect,re,os,json,collections,math
D=sys.argv[1]; EXE=os.environ.get('EXE','/work/state/build/Snapmaker_Orca-41/build_flatpak/src/snapmaker-orca'); MEAN=float(os.environ.get('MEAN','262144'))
L=open(D+'/len').read().split(); n=int(L[0]); T0=int(L[1]) if len(L)>1 else 0; f=open(D+'/data','rb'); data=f.read(n)
maps=[]
for l in open(D+'/maps'):
    p=l.split(None,5)
    if len(p)<6 or 'x' not in p[1] or not p[5].startswith('/'): continue
    a,b=[int(x,16) for x in p[0].split('-')]; maps.append((a,b,int(p[2],16),p[5].strip()))
maps.sort(); starts=[m[0] for m in maps]
recs=[]; i=0
while i+32<=n:
    k,c,t,a,b=struct.unpack_from('<IIQQQ',data,i)
    if k==0 and c==0 and t==0: break
    recs.append((k,t,a,b,struct.unpack_from('<%dQ'%c,data,i+32) if k!=8 else data[i+32:i+32+8*c])); i+=32+8*c
# symbols
def table(path):
    real=EXE if path.endswith('/snapmaker-orca') else path
    if not os.path.exists(real): return None
    segs=[]
    for l in subprocess.run(['readelf','-lW',real],capture_output=True,text=True).stdout.splitlines():
        p=l.split()
        if p and p[0]=='LOAD': segs.append((int(p[1],16),int(p[2],16),int(p[4],16)))
    s={}
    dbg='/usr/lib/debug'+path+'.debug'
    for args in ([real],['-D',real]):
        for l in subprocess.run(['nm','-n','-S','--defined-only']+args,capture_output=True,text=True).stdout.splitlines():
            p=l.split(None,3)
            if len(p)==4 and p[2] in 'tTwWiuV': s.setdefault(int(p[0],16),(p[3].split('@')[0],int(p[1],16)))
            elif len(p)==3 and p[1] in 'tTwWiuV': s.setdefault(int(p[0],16),(p[2].split('@')[0],0))
    k=sorted(s); return segs,k,[s[x] for x in k]
tabs={}; cache={}; need=set()
def sym(ip,first):
    q=ip if first else ip-1
    r=cache.get(q)
    if r is not None: return r
    j=bisect.bisect_right(starts,q)-1
    if j<0 or q>=maps[j][1]: r=('?','?')
    else:
        a,b,off,path=maps[j]
        if path not in tabs: tabs[path]=table(path)
        t=tabs[path]; lib=os.path.basename(path)
        if not t: r=('['+lib+']',lib)
        else:
            fo=q-a+off; v=fo
            for o,va,sz in t[0]:
                if o<=fo<o+sz: v=fo-o+va
            m=bisect.bisect_right(t[1],v)-1
            ok=m>=0 and t[1] and (t[2][m][1]==0 or v<t[1][m]+t[2][m][1])
            r=(t[2][m][0] if ok else '['+re.sub(r'\.so.*','',lib)+'-internal]',lib)
    cache[q]=r; return r
stk={}
for r in recs:
    if r[0]!=8 and r[4] and r[4] not in stk:
        stk[r[4]]=[sym(ip,i==0) for i,ip in enumerate(r[4])][::-1]
names=sorted({x[0] for s in stk.values() for x in s})
dem=subprocess.run(['c++filt'],input='\n'.join(names),capture_output=True,text=True).stdout.split('\n'); dm=dict(zip(names,dem))
def strip_tmpl(s):
    o=[];d=0;i=0
    while i<len(s):
        ch=s[i]
        if s.startswith('operator',i):
            m=re.match(r'operator\s*(<=>|<<=|>>=|<<|>>|<=|>=|->|\(\)|<|>)?',s[i:]); 
            if d==0:o.append(m.group(0))
            i+=len(m.group(0)); continue
        if ch=='<': d+=1
        elif ch=='>': d-=1
        elif d==0:o.append(ch)
        i+=1
    return ''.join(o)
def strip_args(s):
    # cut the parameter list, keep {lambda} names and what stands before
    s=re.sub(r'\{lambda\(.*?\)#(\d+)\}',r'{lambda#\1}',s)
    o=[];d=0;i=0
    while i<len(s):
        if s.startswith('(anonymous namespace)',i):
            i+=21; 
            if s.startswith('::',i): i+=2
            continue
        if s.startswith('operator()',i) and d==0: o.append('operator()'); i+=10; continue
        ch=s[i]
        if ch=='(': d+=1
        elif ch==')': d-=1
        elif d==0:o.append(ch)
        i+=1
    return ''.join(o).replace(' const','').replace('[clone .','[')
sh={}
def short(name):
    r=sh.get(name)
    if r is None:
        s=dm.get(name,name); m=None
        if s.startswith('['): sh[name]=s; return s
        r=strip_args(strip_tmpl(s)).strip(); r=re.sub(r'\s*\[(isra|part|constprop|cold|lto_priv)[^\]]*\]','',r)
        if ' ' in r and 'operator' not in r: r=r.split(' ')[-1]
        r=re.sub(r'^Slic3r::','',r); r=r.replace('Slic3r::','').replace('std::__cxx11::','std::')
        sh[name]=r[:140]
    return sh[name]
TBB=re.compile(r'^(tbb::|_?ZN3tbb|rml::)')
def lamowner(name):
    # the function in whose lambda a tbb task runs
    s=dm.get(name,name)
    m=re.findall(r'(Slic3r::[^<>{}]*?)\((?:[^{}]*?)\)(?: const)?::\{lambda',s)
    if m:
        x=re.sub(r'\(anonymous namespace\)::','',m[0]); return x.split('(')[0].split(' ')[-1].replace('Slic3r::','')
    return None
pref={}
def clean(fr):
    """list of (short name, lib); tbb frames joined into one '[parallel]' marker; owner = function of the outermost tbb body"""
    out=[];owner=None
    for nm,lib in fr:
        s=dm.get(nm,nm)
        if 'tbb::' in s and re.search(r'tbb::',strip_tmpl(s)[:60]) and not re.search(r'concurrent|scalable|cache_aligned',strip_tmpl(s)[:80]):
            if owner is None: owner=lamowner(nm)
            if not out or out[-1][0]!='[parallel]': out.append(('[parallel]',lib))
            continue
        x=short(nm)
        if x in('_start','__libc_start_main_impl','__libc_start_call_main','__libc_start_main','start_thread','__clone3','clone','__libc_init_first','thread_start','_Unwind_Backtrace'): continue
        if not out and x.startswith('[lib') : continue
        out.append((x,lib))
    if out and out[0][0]=='main': out[0]=('main',out[0][1])
    return out,owner
cl={s:clean(v) for s,v in stk.items()}
maintid=min((r[2] for r in recs if r[0] in(1,2)),default=0)
def body_owner(c):
    for j,(x,l) in enumerate(c):
        if x=='[parallel]' and j+1<len(c): return re.sub(r'::\{lambda.*','',c[j+1][0])
    return None
# prefixes: how the code that starts a parallel loop was reached
for s,(c,o) in cl.items():
    for j,(x,l) in enumerate(c):
        if x=='[parallel]' and j>0:
            fn=c[j-1][0]; pre=[y[0] for y in c[:j]]
            if pre[0]!='[parallel]':
                pref.setdefault(re.sub(r'::\{lambda.*','',fn),collections.Counter())[tuple(pre)]+=1
def full(st):
    c,o=cl[st]; p=[x[0] for x in c]
    if not p: return ('?',)
    if p[0]=='[parallel]':
        own=o or body_owner(c)
        if own:
            q=pref.get(own)
            if not q:
                b=own.split('::')[-1]; z=[k for k in pref if k.split('::')[-1]==b]; q=pref[z[0]] if z else None
            if q: p=list(q.most_common(1)[0][0])+p
            else: p=['[helper threads]',own]+p[1:]
        else: p=['[helper threads: waiting for work / switching]']+p[1:]
    r=[]
    for x in p:
        if r and r[-1]==x and x=='[parallel]': continue
        r.append(x)
    return tuple(r)
fu={s:full(s) for s in cl}
def fold(it):
    d=collections.Counter()
    for s,w in it: d[fu.get(s,('?',))]+=w
    return d
res={'dir':D,'exe':EXE}
cpu=fold((r[4],r[3]/1e6) for r in recs if r[0]==1); wait=fold((r[4],r[3]/1e6) for r in recs if r[0]==2)
res['cpu_ms']=sum(cpu.values()); res['dur_ms']=max((r[1] for r in recs),default=0)/1000
thr=collections.Counter()
nms={r[2]:r[4].split(b'\0')[0].decode(errors='replace').strip() for r in recs if r[0]==8}
for r in recs:
    if r[0]==1: thr[nms.get(r[2],'?') if r[2]!=maintid else 'main']+=r[3]/1e6
res['threads']=thr.most_common(25)
# main+wait = wall time of the main thread
# weight = time since the sample before (a waiting thread is woken late, so its nominal weight is too small)
def gaps():
    p=0
    for r in sorted((r for r in recs if r[0]==2 or(r[0]==1 and r[2]==maintid)),key=lambda r:r[1]):
        yield r[4],(r[1]-p)/1e3; p=r[1]
wall=fold(gaps())
# timeline of cpu use, 100 ms, per main step
BIN=float(os.environ.get('BIN','100'))
tl=collections.defaultdict(float)
for r in recs:
    if r[0]==1: tl[int(r[1]/1000/BIN)]+=r[3]/1e6/BIN
res['cores']=[round(tl[i],2) for i in range(int(res['dur_ms']/BIN)+1)]; res['bin']=BIN
STEP=[]
mt=collections.defaultdict(collections.Counter)
for r in recs:
    if r[0]in(1,2) and r[2]==maintid: mt[int(r[1]/1000/BIN)][fu.get(r[4],('?',))]+=r[3]
res['mainstack']=[ (max(mt[i].items(),key=lambda x:x[1])[0][:14] if mt[i] else ()) for i in range(len(res['cores']))]
res['rss']=[(round(r[1]/1000),round(r[2]*4096/1e6,1),round((r[3]>>16)*4096/1e6,1),r[3]&0xffff) for r in recs if r[0]==7]
# heap
ev=[r for r in recs if r[0] in(3,4,5,6)]
if ev:
    ev.sort(key=lambda r:r[1]); live={}; tot=0.0; big={}; mtot=0; hist=[]; peak=(0,0)
    w=lambda s: s/(1-math.exp(-s/MEAN)) if s>0 else 0
    def run(until=None,stop_t=None):
        live={};maps_={};tot=0.0;h=[];best=(0,0);lt=-1
        for r in ev:
            if stop_t is not None and r[1]>stop_t: break
            if r[0]==3: 
                x=w(r[3]); o=live.pop(r[2],None); tot+=x-(o[1] if o else 0); live[r[2]]=(r[4],x,r[3],r[1])
            elif r[0]==4:
                o=live.pop(r[2],None); tot-=o[1] if o else 0
            elif r[0]==5: maps_[r[2]]=(r[4],r[3]); tot+=0
            elif r[0]==6:
                maps_.pop(r[2],None)
            if tot>best[0]: best=(tot,r[1])
            if r[1]//20000!=lt: lt=r[1]//20000; h.append((round(r[1]/1000),round(tot/1e6,1),round(sum(v[1] for v in maps_.values())/1e6,1)))
        return live,maps_,h,best
    _,_,h,best=run(); res['heap_tl']=h; res['heap_peak_mb']=best[0]/1e6; res['heap_peak_t']=best[1]/1000
    live,mm,_,_=run(stop_t=best[1])
    pk=fold((v[0],v[1]/1e6) for v in live.values())
    for a,v in mm.items(): pk[('[pages taken directly: thread stacks and the TBB memory pool]',)+fu.get(v[0],('?',))]+=0
    res['mmap_peak']=[[ ';'.join(fu.get(v[0],('?',))[-12:]),v[1]/1e6] for v in sorted(mm.values(),key=lambda v:-v[1])[:40]]
    live,mm,_,_=run(); en=fold((v[0],v[1]/1e6) for v in live.values()); res['heap_end_mb']=sum(en.values())
    al=fold((r[4],w(r[3])/1e6) for r in ev if r[0]==3); cn=fold((r[4],w(r[3])/max(r[3],1)/1000) for r in ev if r[0]==3)
    res['alloc_mb']=sum(al.values()); res['alloc_k']=sum(cn.values())
else: pk=en=al=cn={}
def tree(d):
    root=['all',0.0,{}]
    for s,v in d.items():
        root[1]+=v; k=root
        for x in s:
            k=k[2].setdefault(x,[x,0.0,{}]); k[1]+=v
    lim=root[1]*0.0004
    def o(k): 
        ch=sorted((o(c) for c in k[2].values() if c[1]>=lim),key=lambda c:-c[1]); r=[k[0],round(k[1],3)]
        if ch:r.append(ch)
        return r
    return o(root)
sys.setrecursionlimit(5000)
res['trees']={k:tree(v) for k,v in dict(cpu=cpu,wall=wall,peak=pk,end=en,alloc=al,count=cn).items() if v}
def table_(d):
    s=collections.Counter();t=collections.Counter()
    for st,v in d.items():
        s[st[-1]]+=v
        for x in set(st): t[x]+=v
    return {'self':s.most_common(60),'total':t.most_common(120)}
res['tables']={k:table_(v) for k,v in dict(cpu=cpu,wall=wall,peak=pk,alloc=al,count=cn).items() if v}
mk=os.environ.get('MARKS')
if mk and T0:
    M=[(l.split()[0],float(l.split()[1])*1e6-T0) for l in open(mk) if l.strip()]; ph=[]
    for i,(nm,t) in enumerate(M[:-1]):
        t2=M[i+1][1]; c=fold((r[4],r[3]/1e6) for r in recs if r[0]==1 and t<=r[1]<t2)
        wl=fold((r[4],r[3]/1e6) for r in recs if (r[0]==2 or(r[0]==1 and r[2]==maintid)) and t<=r[1]<t2)
        o=dict(name=nm,start=t/1e6,dur=(t2-t)/1e6,cpu_ms=sum(c.values()),cpu=tree(c),table=table_(c),threads=collections.Counter())
        for r in recs:
            if r[0]==1 and t<=r[1]<t2: o['threads'][nms.get(r[2],'?') if r[2]!=maintid else 'main']+=r[3]/1e6
        o['threads']=o['threads'].most_common(12)
        if ev:
            lv,mm,_,_=run(stop_t=t2); h=fold((v[0],v[1]/1e6) for v in lv.values()); o['heap_mb']=sum(h.values()); o['heap']=tree(h); o['heap_table']=table_(h)
        q=[x for x in res['rss'] if x[0]*1000<t2]; o['rss_end']=q[-1] if q else None
        ph.append(o)
    res['phases']=ph
json.dump(res,open(D+'/res.json','w'))
print(D,'cpu %.1f s in %.1f s, heap peak %.0f MB, allocated %.0f MB in %.0f k'%(res['cpu_ms']/1000,res['dur_ms']/1000,res.get('heap_peak_mb',0),res.get('alloc_mb',0),res.get('alloc_k',0)))
