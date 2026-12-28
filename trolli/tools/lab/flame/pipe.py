import sys,collections
src=open('/work/flame/ana.py').read(); sys.setrecursionlimit(5000)
src=src[:src.index("res={'dir':D")]
exec(src)
def stage(s):
    f=fu.get(s,('?',)); j=';'.join(f)
    if 'process_layers' not in j: return None
    for k,n in (('CoolingBuffer','cool'),('GCodeOutputStream','out'),('process_buffer','out'),('AdaptivePA','pa'),('GCode::process_layer;','gen')):
        if k in j+';': return n
    return 'other:'+f[-1][:40]+'<'+(f[-2][:40] if len(f)>1 else '')
ev=sorted((r for r in recs if r[0] in(1,2)),key=lambda r:r[1])
byt=collections.defaultdict(lambda:collections.defaultdict(float)); st=collections.Counter()
t0=None;t1=0
for r in ev:
    s=stage(r[4])
    if s: t0=t0 or r[1]; t1=r[1]
print('window',t0/1e6,t1/1e6)
B=100000
use=collections.defaultdict(lambda:collections.Counter()); who=collections.Counter()
for r in ev:
    if not t0<=r[1]<=t1: continue
    s=stage(r[4]) or 'none:'+fu.get(r[4],('?',))[-1][:50]
    st[(s,'cpu' if r[0]==1 else 'wait')]+=r[3]/1e6
    use[int((r[1]-t0)/B)][s.split(':')[0]]+=r[3]/1e6 if r[0]==1 else 0
    if r[0]==1: who[(r[2]==maintid and 'main' or r[2],s.split(':')[0])]+=r[3]/1e6
for k,v in st.most_common(24): print(round(v),k)
print('threads',[(k,round(v)) for k,v in who.most_common(22)])
for i in list(range(3,63,10)): print(i,{k:round(v) for k,v in use[i].items()})
