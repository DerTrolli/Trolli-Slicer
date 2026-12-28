# sim.py <gcode>...: independent checks of tower heights, tool change heights, retraction balance per tool
import re,sys,collections
num=re.compile(r'([XYZEF])(-?\d*\.?\d+)')
def run(fn):
    x=y=z=0.0; rel=False; tool=None; typ=""; d=collections.defaultdict(float); used=set()
    mz=0.0; tz=[]; cur_tz=None; out=collections.Counter(); ex=collections.defaultdict(list)
    tb=[1e9,1e9,-1e9,-1e9]; lines=open(fn,errors="replace").read().split("\n")
    # tower bbox first
    t="";px=py=0
    for l in lines:
        if l.startswith(";TYPE:"): t=l[6:].strip()
        elif l.startswith("G1 "):
            c=dict(num.findall(l.split(";")[0])); 
            nx=float(c.get("X",px)); ny=float(c.get("Y",py))
            if t=="Prime tower" and "E" in c and float(c["E"])>0 and ("X" in c or "Y" in c):
                for a,b in((px,py),(nx,ny)): tb=[min(tb[0],a),min(tb[1],b),max(tb[2],a),max(tb[3],b)]
            px,py=nx,ny
    pad=12
    def near(a,b): return tb[0]-pad<=a<=tb[2]+pad and tb[1]-pad<=b<=tb[3]+pad
    changes=[]; lowtrav=[]; ln=0; started=False
    for l in lines:
        ln+=1
        if l.startswith("; EXECUTABLE_BLOCK_END"): break
        if l.startswith(";TYPE:"): typ=l[6:].strip(); started=True; continue
        if l.startswith("G91"): rel=True; continue
        if l.startswith("G90"): rel=False; continue
        if l.startswith("; Change Tool"): changes.append((round(mz-z,3),round(z,3),round(mz,3),ln)); continue
        m=re.match(r"T(\d+)\s*$",l.split(";")[0].strip())
        if m: tool=int(m[1]); continue
        if not (l.startswith("G1 ") or l.startswith("G0 ")): continue
        c=dict(num.findall(l.split(";")[0]))
        nx=float(c.get("X",x)); ny=float(c.get("Y",y)); nz=z
        if "Z" in c: nz=z+float(c["Z"]) if rel else float(c["Z"])
        e=float(c["E"]) if "E" in c else 0.0
        moved=abs(nx-x)+abs(ny-y)>1e-6
        if not started: x,y,z=nx,ny,nz; continue
        if e<0: d[tool]+=-e
        elif e>0 and not moved:
            d[tool]-=e
            if d[tool]<-0.02:
                if tool in used: out["push without pull"]+=1; ex["push without pull"].append((ln,round(-d[tool],3),round(z,2),typ))
                d[tool]=0
        elif e>0 and moved:
            if d[tool]>0.05: out["extrudes while pulled back"]+=1; ex["extrudes while pulled back"].append((ln,round(d[tool],3),round(z,2),typ)); d[tool]=0
            used.add(tool)
            if typ=="Prime tower":
                if cur_tz is None or abs(z-cur_tz)>1e-4:
                    tz.append((round(z,3),ln)); cur_tz=z
            else: mz=max(mz,z)
        elif moved and e==0:
            if z<mz-0.3 and not (near(x,y) and near(nx,ny)) and (abs(nx-x)+abs(ny-y))>2:
                lowtrav.append((round(mz-z,3),ln))
        x,y,z=nx,ny,nz
    print("==",fn.split("/")[-2])
    down=[(a,b) for (a,_),(b,l2) in zip(tz,tz[1:]) if b<a-1e-4]
    ups=[round(b-a,3) for (a,_),(b,_) in zip(tz,tz[1:]) if b>a]
    print(" tower heights: %d blocks, first %s, last %s, goes down %d times %s, steps up: %s"%(len(tz),tz[:1],tz[-1:],len(down),down[:3],sorted(collections.Counter(ups).items())[:8]))
    bel=[c for c in changes if c[0]>0.05]
    print(" tool changes %d, start below model top: %d, worst %s"%(len(changes),len(bel),max(changes) if changes else None))
    print(" travels >2mm away from tower more than 0.3 below model top: %d %s"%(len(lowtrav),sorted(lowtrav,reverse=True)[:3]))
    for k in ex: print(" %s: %d, by z/type sample %s, worst %s"%(k,out[k],ex[k][:3],max(ex[k],key=lambda t:t[1])))
    print(" final deficit per tool",{k:round(v,3) for k,v in d.items()})
for f in sys.argv[1:]: run(f)
