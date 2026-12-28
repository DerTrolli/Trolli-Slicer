# tower-leave.py <gcode>...: trips over 1 mm that leave an outer wall without a retraction
import sys,re,math
W=re.compile(r" ([XYEZ])(-?\d*\.?\d+)")
for f in sys.argv[1:]:
    x=y=0.;typ="";last="";t=0;r={};trip=0.;out=[];n=0;start=0;pr=False
    for i,l in enumerate(open(f,errors="replace"),1):
        if l.startswith("; EXECUTABLE_BLOCK_END"): break
        if l.startswith(";TYPE:"): typ=l[6:].strip(); continue
        if re.match(r"T\d",l): t=int(l[1]); continue
        if not l.startswith(("G1 ","G0 ")): continue
        d={k:float(v) for k,v in W.findall(l.split(";")[0])}
        X,Y=d.get("X",x),d.get("Y",y);L=math.hypot(X-x,Y-y);e=d.get("E",0.)
        if e<0: pr=True
        r[t]=max(0.,r.get(t,0.)-e)
        if e>0 and L>0:
            if last=="Outer wall" and trip>1 and not pr: out.append((trip,start))
            last=typ;trip=0.;start=i;pr=False
        elif L>0: trip+=L
        x,y=X,Y
    print(f,"trips off an outer wall without retraction:",len(out),"longest %.1f mm at line %d"%max(out) if out else "")
