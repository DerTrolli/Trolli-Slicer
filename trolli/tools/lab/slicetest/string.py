# string.py file: travels with the filament not pulled back, by what came before/after and whether they leave the model
import re,sys,collections
f=sys.argv[1]; x=y=z=0.;e=0.;ret=0.;typ='';lay=0;layz=0;tool=None
cub=collections.Counter();mm=collections.Counter();ex={};n=0;lift=0;acc=None
toT=collections.Counter()
trav=None
def region(x,y): return 'tower' if y>222 and 105<x<160 else 'model'
last=('',0,0)
for l in open(f):
    n+=1
    if l.startswith(';LAYER_CHANGE'): lay+=1
    elif l.startswith(';TYPE:'): typ=l[6:].strip()
    m=re.match(r'T(\d)\b',l)
    if m: tool=m[1]
    if not l.startswith(('G1 ','G2 ','G3 ')): continue
    a={k:float(v) for k,v in re.findall(r'\s([XYZE])(-?[\d.]+)',l.split(';')[0])}
    nx,ny=a.get('X',x),a.get('Y',y); de=a.get('E',0.)
    d=((nx-x)**2+(ny-y)**2)**.5
    if de<0: ret-=de
    elif de>0: ret=max(0,ret-de)
    if lay and d>0 and de<=0:
        if trav is None: trav=[x,y,typ,0.,ret,n]
        trav[3]+=d; trav[4]=max(trav[4],ret)
    if lay and d>0 and de>0:
        if trav and trav[3]>3:
            k=(region(trav[0],trav[1])+'>'+region(x,y),trav[2],'pulled back %.1f'%min(trav[4],9))
            cub[k]+=1; mm[k]+=trav[3]; ex.setdefault(k,(trav[5],round(trav[3],1)))
        trav=None
    x,y=nx,ny; z=a.get('Z',z)
for k,c in cub.most_common(28): print(c,round(mm[k]/1000,1),'m',k,ex[k])
