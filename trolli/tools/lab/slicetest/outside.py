# every travel that leaves an object: where from, where to, last line printed, retraction, wipe, lift
import re,sys,collections
f=sys.argv[1]; box={}; x=y=0.;ob=None;typ=''
L=open(f).readlines(); lay=0
for l in L:
    if l.startswith(';LAYER_CHANGE'): lay+=1
    if l.startswith(';TYPE:'): typ=l[6:].strip()
    elif l.startswith('EXCLUDE_OBJECT_DEFINE'):
        n=re.search(r'NAME=(\S+)',l)[1]; p=re.findall(r'\[(-?[\d.]+),\s*(-?[\d.]+)\]',l.split('POLYGON=')[1])
        X=[float(a) for a,_ in p];Y=[float(b) for _,b in p]; box[n]=(min(X)-1,max(X)+1,min(Y)-1,max(Y)+1)
def where(x,y):
    for n,(a,b,c,d) in box.items():
        if a<=x<=b and c<=y<=d: return n
    return 'tower' if y>200 else 'open'
c=collections.Counter();mm=collections.Counter();ret=collections.Counter();wipe=collections.Counter();lay=0
x=y=z=0.;r=0.;typ='';st=None;inw=False;wl=0.;path=0;mz=0;z0=0;r0=0
for i,l in enumerate(L):
    if l.startswith(';LAYER_CHANGE'): lay+=1
    elif l.startswith(';TYPE:'): typ=l[6:].strip()
    elif l.startswith(';WIPE_START'): inw=True
    elif l.startswith(';WIPE_END'): inw=False
    if not l.startswith(('G1 ','G2 ','G3 ')): continue
    a={k:float(v) for k,v in re.findall(r'\s([XYZE])(-?[\d.]+)',l.split(';')[0])}
    nx,ny=a.get('X',x),a.get('Y',y);e=a.get('E',0.);d=((nx-x)**2+(ny-y)**2)**.5
    if e<0: r-=e
    if d and e>0:
        if st and lay:
            w0,w1=where(*st[:2]),where(x,y)
            if w0!=w1:
                k=('cube' if w0 not in('tower','open') else w0)+'>'+('cube' if w1 not in('tower','open') else w1)
                key=(k,st[2]); c[key]+=1; mm[key]+=path; ret[(key,round(st[3],1))]+=1; wipe[(key,round(wl))]+=1
        st=None;path=0;wl=0.
    elif d or e<0:
        if st is None: st=[x,y,typ,0.,z]
        if d: path+=d
        if inw: wl+=d
        st[3]=max(st[3],r)
    if e>0: r=max(0,r-e)
    x,y,z=nx,ny,a.get('Z',z)
print(f, 'moves through open air:',sum(c.values()),'%.0f m'%(sum(mm.values())/1000))
for k,n in c.most_common(12): print('  ',n,'%.1f m'%(mm[k]/1000),k,'retraction',{q[1]:v for q,v in ret.items() if q[0]==k},'wipe mm',{q[1]:v for q,v in wipe.items() if q[0]==k})
