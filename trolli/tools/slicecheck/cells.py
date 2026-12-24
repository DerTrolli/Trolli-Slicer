# per layer, 1 mm cell and tool: wall plastic old vs new. And: moves without plastic below what is printed at that place in this layer.
import sys,re,math,collections
from multiprocessing import Pool
A=math.pi*(1.75/2)**2
def run(fn):
    x=y=z=0.;tool=0;typ='';layer=0;V=collections.defaultdict(float);S={};wipe=False;low=collections.Counter();worst=collections.defaultdict(float);ex=[];nw=0
    C=collections.defaultdict(float)
    for l in open(fn,errors='replace'):
        if l[0]==';':
            if l.startswith(';TYPE:'):typ=l[6:].strip()
            elif l.startswith(';LAYER_CHANGE'):layer+=1;S={}
            elif l.startswith(';WIPE_START'):wipe=True;nw+=1
            elif l.startswith(';WIPE_END'):wipe=False
            continue
        m=re.match(r'T(\d+)\b',l)
        if m:tool=int(m[1]);continue
        if not re.match(r'G[01]\b',l):
            m=re.match(r'G[23]\b',l)
            if not m: continue
        p={k:float(v) for k,v in re.findall(r'([XYZE])(-?\d*\.?\d+)',l.split(';')[0])}
        nx,ny,nz=p.get('X',x),p.get('Y',y),p.get('Z',z);d=math.hypot(nx-x,ny-y);e=p.get('E',0.)
        if d>1e-6 and 'tower' not in typ:
            n=max(1,int(d/0.1))
            if e>0:
                for i in range(n):
                    t=(i+.5)/n;cx,cy,cz=x+t*(nx-x),y+t*(ny-y),z+t*(nz-z)
                    if 'wall' in typ:
                        V[(layer,tool,int(cx//1),int(cy//1))]+=e*A/n
                    k=(int(cx/0.2),int(cy/0.2));S[k]=max(S.get(k,-9),cz)
            else:
                b=0
                for i in range(n):
                    t=(i+.5)/n;cx,cy,cz=x+t*(nx-x),y+t*(ny-y),z+t*(nz-z);s=S.get((int(cx/0.2),int(cy/0.2)))
                    if s is not None:b=max(b,s-cz)
                kind='wipe' if wipe or e<0 else 'travel'
                if b>0.012: low[kind]+=1; worst[kind]=max(worst[kind],b); 
                if b>0.012 and len(ex)<4: ex.append((layer,'T%d'%tool,kind,typ,round(x,2),round(y,2),round(z,3),round(b,3),round(d,2)))
        x,y,z=nx,ny,nz
    return V,dict(low),dict(worst),ex,nw
if __name__=='__main__':
    n=sys.argv[1:];F=[f'out/{v}-{k}/plate_1.gcode' for k in n for v in('old','new')]
    with Pool(4) as P:r=P.map(run,F)
    for i,k in enumerate(n):
        o,w=r[2*i],r[2*i+1];keys=set(o[0])|set(w[0]);tot=sum(o[0].values());df=sum(abs(o[0].get(q,0)-w[0].get(q,0)) for q in keys)
        # blur: a border may move inside neighbouring cells by rounding only, so also compare per layer+tool
        lt=lambda V:[c for c in [collections.Counter()] for q,v in V.items() if not c.update({q[:2]:v})] 
        a=collections.Counter();b=collections.Counter()
        for q,v in o[0].items():a[q[:2]]+=v
        for q,v in w[0].items():b[q[:2]]+=v
        print('\n##',k,'wall plastic mm3 %.0f -> %.0f; moved between cells/colours %.2f%%; per layer+colour %.2f%%'%(tot,sum(w[0].values()),50*df/tot,50*sum(abs(a[q]-b[q]) for q in set(a)|set(b))/tot))
        D=sorted(((w[0].get(q,0)-o[0].get(q,0),q) for q in keys),key=lambda t:-abs(t[0]))[:6];print('largest cells mm3 (of ~0.08 full line):',[(round(v,3),q) for v,q in D])
        for nme,q in(('old',o),('new',w)):print(nme,'wipes',q[4],'moves below printed plastic:',q[1],'deepest',{a_:round(b_,3) for a_,b_ in q[2].items()},q[3][:3])
