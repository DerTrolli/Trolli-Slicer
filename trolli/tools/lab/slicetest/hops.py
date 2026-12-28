import re,sys,collections
x=y=0.;tr=0.;r=0.;typ="";c=collections.Counter();m=collections.Counter();lay=0;cross=0
from math import hypot,atan2,pi
pdx=pdy=0;sx=sy=0;mr=0
for l in open(sys.argv[1]):
    if l.startswith(";TYPE:"): typ=l[6:].strip()
    if l.startswith(";LAYER_CHANGE"): lay+=1
    if not l.startswith("G1 "): continue
    a={k:float(v) for k,v in re.findall(r"\s([XYZE])(-?[\d.]+)",l.split(";")[0])}
    nx,ny=a.get("X",x),a.get("Y",y);de=a.get("E",0.);d=hypot(nx-x,ny-y)
    if de<0: r-=de; mr=max(mr,r)
    elif de>0: r=max(0,r-de)
    if d>0:
        if de>0:
            if tr>0.8 and mr<.1 and "nfill" in typ and lay:
                hx,hy=x-sx,y-sy; h=hypot(hx,hy); al=abs(hx*pdy-hy*pdx)<0.15*h
                b="<3" if h<3 else "<6" if h<6 else "<12" if h<12 else "12+"
                c[(b,"along line" if al else "across")]+=1; m[(b,"along line" if al else "across")]+=h
            tr=0;mr=0;pdx,pdy=(nx-x)/d,(ny-y)/d;sx,sy=nx,ny
        else: tr+=d
    x,y=nx,ny
for k in sorted(c): print(k,c[k],"%.1f m"%(m[k]/1000))
