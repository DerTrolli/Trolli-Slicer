# plastic in the empty grid of the tower and primed moves in total
import re,sys,math
num=re.compile(r'([XYZEF])(-?\d*\.?\d+)')
for f in sys.argv[1:]:
    x=y=0;g=False;E=0;n=s=0;primed=True;last=typ="";lay=0;k=0
    for l in open(f,errors="replace"):
        if l.startswith(";TYPE:"): typ=l[6:].strip()
        if l.startswith("; CP EMPTY GRID START"): g=True;k+=1
        if l.startswith("; CP EMPTY GRID END"): g=False
        if not l.startswith("G1 "): continue
        c=dict(num.findall(l.split(";")[0]));nx=float(c.get("X",x));ny=float(c.get("Y",y));e=float(c.get("E",0));d=math.hypot(nx-x,ny-y)
        if e<0: primed=False
        elif e>0:
            primed=True
            if d>0: last=typ
            if g: E+=e
        elif d>2 and primed and last=="Prime tower": n+=1;s+=d
        x,y=nx,ny
    print(f.split("/",1)[1],"grids",k,"grid filament mm %.0f"%E,"primed moves",n,"%.1f m"%(s/1000))
