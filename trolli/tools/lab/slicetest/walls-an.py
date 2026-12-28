# walls-an.py a.gcode b.gcode: same path? which line types changed their speed, and on which layers
import sys,re
from collections import Counter
from math import hypot
def load(fn):
    out=[];typ="";z=x=y=f=0.;pat=re.compile(r"([XYZEF])(-?[\d.]+)");run=None
    for l in open(fn,errors="replace"):
        if l.startswith(";TYPE:"): typ=l[6:].strip(); continue
        if not l.startswith(("G1 ","G0 ")): continue
        a={k:float(v) for k,v in pat.findall(l.split(";")[0])}
        f=a.get("F",f);nx,ny=a.get("X",x),a.get("Y",y);z=a.get("Z",z);e=a.get("E",0.)
        if (nx,ny)!=(x,y):
            if e>0:
                if run is None or run[0]!=typ: run=[typ,z,0.,f/60,0.]; out.append(run)
                run[2]+=hypot(nx-x,ny-y); run[4]+=e
            else: run=None
        x,y=nx,ny
    return out
a,b=load(sys.argv[1]),load(sys.argv[2])
print("lines",len(a),len(b))
if len(a)==len(b):
    geo=sum(p[0]!=q[0] or abs(p[1]-q[1])>.001 or abs(p[2]-q[2])>.01 or abs(p[4]-q[4])>.001 for p,q in zip(a,b)); print("lines with another way or amount:",geo)
    ch=[(p,q) for p,q in zip(a,b) if abs(p[3]-q[3])>.1]
    n=Counter(p[0] for p in a if p[1]>.3)
    c=Counter(p[0] for p,q in ch)
    for t,k in c.items(): print(t,k,"of",n[t],"(%.0f%%)"%(100*k/max(1,n[t])),Counter((round(p[3]),round(q[3])) for p,q in ch if p[0]==t).most_common(6),"longest %.2f"%max(p[2] for p,q in ch if p[0]==t),"lowest z",min(p[1] for p,q in ch if p[0]==t))
