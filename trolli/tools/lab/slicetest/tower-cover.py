# tower-cover.py <gcode>...: how much of the prime tower's lines runs over lines of the same tower layer (mm), and what the crossings do
import sys,re,math
W=re.compile(r" ([XYZEF])(-?\d*\.?\d+)")
for f in sys.argv[1:]:
    x=y=z=0.;typ="";cells={};sid=0;over=0.;total=0.;layers=set();retr={};t=0;E={};cur=None
    primed=[];pulled=[];fan=0;bal=[]
    for l in open(f,errors="replace"):
        if l.startswith("; EXECUTABLE_BLOCK_END"): break
        if l.startswith(";TYPE:"): typ=l[6:].strip(); continue
        if re.match(r"T\d",l): t=int(l[1]); continue
        if not l.startswith(("G1 ","G0 ")): continue
        d={k:float(v) for k,v in W.findall(l.split(";")[0])}
        if "E" in d:
            E[t]=E.get(t,0.)+d["E"]; retr[t]=max(0.,retr.get(t,0.)-d["E"])
        X,Y,Z=d.get("X",x),d.get("Y",y),d.get("Z",z)
        if ("X" in d or "Y" in d):
            L=math.hypot(X-x,Y-y)
            if typ=="Prime tower" and "E" not in d and L>=1.: (primed if retr.get(t,0.)<.2 else pulled).append(L)
            if typ=="Prime tower" and d.get("E",0.)>0. and L>.05:
                k=round(Z,3)
                if k!=cur: cells={};cur=k   # a tower layer is printed in one go between two heights
                sid+=1;n=max(1,int(L/.1));total+=L;layers.add(k)
                for i in range(n+1):
                    c=(int((x+(X-x)*i/n)/.25),int((y+(Y-y)*i/n)/.25)); s=cells.get(c)
                    if s is None: cells[c]=sid
                    elif sid-s>3: over+=L/(n+1)
        x,y,z=X,Y,Z
    print("%s: tower lines %.1f m on %d heights, over other lines %.2f m | crossings >=1 mm: primed %d (%.1f m), pulled back %d | E per tool %s"%(f,total/1000,len(layers),over/1000,len(primed),sum(primed)/1000,len(pulled)," ".join("T%d %.2f"%(k,v) for k,v in sorted(E.items()))))
