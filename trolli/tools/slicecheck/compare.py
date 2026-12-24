import sys,re,math,collections
from multiprocessing import Pool
sys.path.insert(0,sys.path[0]); from seams import parse
A=math.pi*(1.75/2)**2
def full(fn):
    x=y=z=0.;tool=0;typ='';layer=0;pz=0;LV=collections.defaultdict(float);T=collections.Counter();Ty=collections.Counter();tc=0;fil=None;time=''
    zs=collections.defaultdict(lambda:[9e9,-1]);thick=0;wipelow=0;travlow=0;wipe=False;top=0;prev=0;bigflow=[];last={}
    minz=9e9;dive=0
    for l in open(fn,errors='replace'):
        if l[0]==';':
            if l.startswith(';TYPE:'):typ=l[6:].strip()
            elif l.startswith(';LAYER_CHANGE'):layer+=1
            elif l.startswith(';Z:'):prev,top=top,float(l[3:])
            elif l.startswith(';WIPE_START'):wipe=True
            elif l.startswith(';WIPE_END'):wipe=False
            elif 'estimated printing time (normal' in l:time=l.split('=')[1].strip()
            continue
        m=re.match(r'T(\d+)\b',l)
        if m:
            tc+=int(m[1])!=tool;tool=int(m[1]);continue
        if not re.match(r'G[0123]\b',l):continue
        p={k:float(v) for k,v in re.findall(r'([XYZEFIJ])(-?\d*\.?\d+)',l.split(';')[0])}
        nx,ny,nz=p.get('X',x),p.get('Y',y),p.get('Z',z);d=math.hypot(nx-x,ny-y);e=p.get('E',0.)
        if d>1e-6 and layer>1:
            low=min(z,nz)
            if e>0:
                if low<prev+0.0395 and 'tower' not in typ: dive+=1
                if e*A/d>0.2 and typ in('Outer wall','Inner wall'):thick+=1
            elif low<prev+0.0395: travlow+=1
        if e>0 and d>1e-6: T[(tool)]+=e;Ty[typ]+=e; 
        if e>0 and d>1e-6 and 'tower' not in typ: LV[(layer,tool)]+=e*A
        x,y,z=nx,ny,nz
    return dict(tc=tc,T=T,Ty=Ty,LV=LV,dive=dive,travlow=travlow,thick=thick,time=time,layers=layer)
def ends(fn):
    P=[p for p in parse(fn) if 'stop' in p and p['len']>0.05];r={}
    for t in('Outer wall','Inner wall'):
        Q=[p for p in P if p['type']==t];o=[p for p in Q if not(math.dist(p['start'],p['stop'])<0.5 and p['len']>3)]
        r[t]=(len(Q),2*len(o),sum(p['len'] for p in Q),sum(p['len']<1 for p in o))
    return r
if __name__=='__main__':
    n=sys.argv[1:];F=[f'out/{v}-{k}/plate_1.gcode' for k in n for v in('old','new')]
    with Pool(8) as P: a=P.map_async(full,F);b=P.map_async(ends,F);a=a.get();b=b.get()
    for i,k in enumerate(n):
        o,w=a[2*i],a[2*i+1];eo,ew=b[2*i],b[2*i+1];print('\n##',k)
        for t in eo: print(t,'pieces, open ends, mm, pieces<1mm:',tuple(round(v) for v in eo[t]),'->',tuple(round(v) for v in ew[t]))
        for q in('tc','time','layers','dive','travlow','thick'):print(q,o[q],'->',w[q])
        print('E per tool',{t:(round(o['T'][t],1),round(w['T'][t],1),'%+.2f%%'%(100*(w['T'][t]/o['T'][t]-1))) for t in sorted(o['T'])})
        print('E per type',{t:(round(o['Ty'][t],1),round(w['Ty'][t],1)) for t in o['Ty']})
        D=[]
        for l in range(1,o['layers']+1):
            s=lambda q:sum(v for (a_,b_),v in q['LV'].items() if a_==l)
            so,sw=s(o),s(w); 
            if so: D.append((abs(sw/so-1)*100,l))
        D.sort(reverse=True);print('largest change of plastic in a layer %:',[(round(d,2),l) for d,l in D[:5]])
