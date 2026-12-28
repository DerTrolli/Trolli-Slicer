# byobj.py <gcode>: print by object: moves that pass over an object that is already finished, and their lowest height
import re,sys,math
num=re.compile(r'([XYZE])(-?\d*\.?\d+)')
for fn in sys.argv[1:]:
    x=y=z=0.0; rel=False; cur=None; box={}; top={}; order=[]; hits=[]; ln=0
    def seg_hits(b,x0,y0,x1,y1):
        for i in range(21):
            t=i/20; a=x0+(x1-x0)*t; c=y0+(y1-y0)*t
            if b[0]<=a<=b[2] and b[1]<=c<=b[3]: return True
        return False
    for l in open(fn,errors="replace"):
        ln+=1
        if l.startswith("EXCLUDE_OBJECT_START"): 
            cur=l.split("NAME=")[1].strip()
            if cur not in order: order.append(cur)
            continue
        if l.startswith("EXCLUDE_OBJECT_END"): cur=None; continue
        if l.startswith("G91"): rel=True; continue
        if l.startswith("G90"): rel=False; continue
        if not l.startswith("G1 "): continue
        c=dict(num.findall(l.split(";")[0])); nx=float(c.get("X",x)); ny=float(c.get("Y",y)); nz=z
        if "Z" in c: nz=z+float(c["Z"]) if rel else float(c["Z"])
        e=float(c.get("E",0)); moved=math.hypot(nx-x,ny-y)>1e-6
        if cur and e>0 and moved:
            b=box.setdefault(cur,[1e9,1e9,-1e9,-1e9])
            for a,d in((x,y),(nx,ny)): b[0]=min(b[0],a);b[1]=min(b[1],d);b[2]=max(b[2],a);b[3]=max(b[3],d)
            top[cur]=max(top.get(cur,0),z)
        elif moved:
            for o in order:
                if o!=cur and o!=order[-1] and o in box and seg_hits(box[o],x,y,nx,ny): hits.append((round(min(z,nz)-top[o],2),o,ln))
        x,y,z=nx,ny,nz
    print(fn.split("/")[-2],"objects",[(o,[round(v) for v in box[o]],top[o]) for o in order],"moves over a finished object:",len(hits),"lowest clearance",min(hits) if hits else None)
