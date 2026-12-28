import re,sys,collections
from math import hypot
# travels that leave a visible wall: how long, retracted or not, what comes next
for fn in sys.argv[1:]:
    x=y=0.;tr=0.;r=0.;typ="";mr=0.;z=0.;last="";sx=sy=0
    c=collections.Counter();ret=0;stops=0;total=0.;lastlen=0.
    pat=re.compile(r"([XYZEF])(-?[\d.]+)")
    tool=False
    for l in open(fn,errors="replace"):
        if l[0]=="T" and l[1:2].isdigit(): tool=True
        if l.startswith(";TYPE:"): typ=l[6:].strip(); continue
        if not (l.startswith("G1 ") or l.startswith("G0 ") or l.startswith("G2 ") or l.startswith("G3 ")): continue
        a={k:float(v) for k,v in pat.findall(l.split(";")[0])}
        nx,ny=a.get("X",x),a.get("Y",y);de=a.get("E",0.);d=hypot(nx-x,ny-y)
        if de<0:
            if r<=0.01: ret+=1
            r-=de; mr=max(mr,r)
        elif de>0: r=max(0,r-de)
        if d>0:
            if de>0:
                if tr>0 and last=="Outer wall":
                    h=hypot(nx-d*0-sx,ny-sy) if False else hypot(x-sx,y-sy)
                    b="0-0.05" if h<.05 else "0.05-0.2" if h<.2 else "0.2-0.5" if h<.5 else "0.5-1" if h<1 else ">1"
                    c[("retr" if mr>.1 else "none",b,typ,"tool" if tool else "")]+=1
                tr=0;mr=0;last=typ;sx,sy=nx,ny;tool=False;total+=d
            else: tr+=d
        x,y=nx,ny
    n=sum(v for k,v in c.items() if k[0]=="none" and k[1] not in("0-0.05",))
    print("==",fn,"retractions",ret,"leave outer without retraction (>0.05mm):",n,"-> +%.1f%%"%(100*n/max(ret,1)))
    for k,v in sorted(c.items()):
        if k[0]=="none": print("  ",k,v)
