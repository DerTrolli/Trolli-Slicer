# primed.py <gcode>...: travels over 2 mm with the filament not pulled back, after tower lines: inside the tower or leaving it
import re,sys,collections,math
num=re.compile(r'([XYZEF])(-?\d*\.?\d+)')
def run(fn):
    lines=open(fn,errors="replace").read().split("\n")
    tb=[1e9,1e9,-1e9,-1e9]; t="";px=py=0
    for l in lines:
        if l.startswith(";TYPE:"): t=l[6:].strip()
        elif l.startswith("G1 "):
            c=dict(num.findall(l.split(";")[0])); nx=float(c.get("X",px)); ny=float(c.get("Y",py))
            if t=="Prime tower" and "E" in c and float(c["E"])>0 and ("X" in c or "Y" in c):
                for a,b in((px,py),(nx,ny)): tb=[min(tb[0],a),min(tb[1],b),max(tb[2],a),max(tb[3],b)]
            px,py=nx,ny
    ins=lambda a,b: tb[0]-1<=a<=tb[2]+1 and tb[1]-1<=b<=tb[3]+1
    x=y=0.0; d=collections.defaultdict(float); tool=None; typ=last=""; res=collections.defaultdict(list); ln=0
    for l in lines:
        ln+=1
        if l.startswith(";TYPE:"): typ=l[6:].strip(); continue
        m=re.match(r"T(\d+)\s*$",l.split(";")[0].strip())
        if m: tool=int(m[1]); continue
        if not l.startswith("G1 "): continue
        c=dict(num.findall(l.split(";")[0])); nx=float(c.get("X",x)); ny=float(c.get("Y",y)); e=float(c.get("E",0))
        L=math.hypot(nx-x,ny-y)
        if e<0: d[tool]+=-e
        elif e>0 and L<1e-6: d[tool]=max(0,d[tool]-e)
        elif e>0: last=typ; d[tool]=0
        elif L>2 and d[tool]<0.05 and last=="Prime tower":
            k=("inside tower" if ins(nx,ny) else "LEAVES tower") if ins(x,y) else "starts outside"
            res[k].append((round(L,1),ln))
        x,y=nx,ny
    import os
    if os.environ.get("SHOW"): print(sorted(res["inside tower"],reverse=True)[5:400:60])
    print(fn.split("/")[-2],{k:(len(v),"sum %.0f mm"%sum(a for a,_ in v),"longest",max(v)) for k,v in res.items()})
for f in sys.argv[1:]: run(f)
