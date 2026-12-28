import re,sys,collections
def rd(f,tw):
    x=y=z=0;typ="";tool="";E=collections.Counter();L=collections.Counter();tr=0;r=0;s=None;bad=[];lay=0;h=0;tower=0;zl=[];last=0;low=0
    segs=collections.Counter()
    for n,l in enumerate(open(f),1):
        if l.startswith(";TYPE:"): typ=l[6:].strip()
        if l.startswith(";LAYER_CHANGE"): lay+=1
        m=re.match(r"T(\d)\b",l)
        if m: tool=m[1]
        if not l.startswith(("G1 ","G2 ","G3 ")): continue
        a={k:float(v) for k,v in re.findall(r"\s([XYZE])(-?[\d.]+)",l.split(";")[0])}
        nx,ny=a.get("X",x),a.get("Y",y);z=a.get("Z",z);e=a.get("E",0);d=((nx-x)**2+(ny-y)**2)**.5
        if e<0:r-=e
        elif e>0:r=max(0,r-e)
        intw=lambda X,Y: tw[0]-3<X<tw[1]+3 and tw[2]-3<Y<tw[3]+3
        if d and e<=0:
            if r<.1 and d>3 and lay and intw(x,y)!=intw(nx,ny): bad.append((n,round(d,1)))
        elif d:
            E[typ]+=e
            if typ!="Prime tower": segs[(tool,round(z,2),*sorted([(round(x,2),round(y,2)),(round(nx,2),round(ny,2))]))]+=1
        x,y=nx,ny
    return E,bad,segs
for n in ("base","x-lying","x-flat"):
    f=["keep-r32/%s.gcode"%n,"out/%s/plate_1.gcode"%n]
    xs=[];ys=[];t=""
    x=y=0
    for l in open(f[0]):
        if l.startswith(";TYPE:"): t=l[6:].strip()
        if l.startswith("G1 "):
            m=re.search(r" X(-?[\d.]+)",l);k=re.search(r" Y(-?[\d.]+)",l)
            if m:x=float(m[1])
            if k:y=float(k[1])
            if t=="Prime tower" and re.search(r" E\d*\.\d",l) and (m or k): xs.append(x);ys.append(y)
    xs.sort();ys.sort();q=len(xs)//500
    tw=(xs[q],xs[-q],ys[q],ys[-q])
    A,B=[rd(p,tw) for p in f]
    print("==",n,"tower",tw,"unretracted into/out of tower",len(A[1]),len(B[1]),B[1][:3])
    for k in sorted(A[0]): print("  %-22s %9.1f %9.1f mm"%(k,A[0][k],B[0][k]))
    co=sum((A[2]&B[2]).values()); print("  same lines",co,"of",sum(A[2].values()),sum(B[2].values()))
