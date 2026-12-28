# partcmp.py a b: compares the extruded lines (start, end, amount) per line type, order-independent, and height by height
import re,sys,collections
def rd(f):
    x=y=z=e=0.0; t=""; c=collections.defaultdict(collections.Counter); seq=collections.defaultdict(list)
    for l in open(f):
        if l.startswith(";TYPE:"): t=l[6:].strip(); continue
        if l[:3] not in ("G1 ","G0 "): 
            m=re.match(r"T(\d+)",l); continue
        d=dict(re.findall(r"([XYZE])(-?\d*\.?\d+)",l.split(";")[0])); nx,ny,nz=float(d.get("X",x)),float(d.get("Y",y)),float(d.get("Z",z)); E=float(d.get("E",0))
        if E>0 and ("X" in d or "Y" in d): c[t][(x,y,nx,ny,nz,E)]+=1; seq[t].append((x,y,nx,ny,nz,E))
        x,y,z=nx,ny,nz
    return c,seq
(a,sa),(b,sb)=rd(sys.argv[1]),rd(sys.argv[2])
for t in sorted(set(a)|set(b)):
    o=sum((a[t]-b[t]).values()); p=sum((b[t]-a[t]).values()); zs=[k[4] for k in (a[t]-b[t])]
    print(f"  {t:28s} lines {sum(a[t].values())}/{sum(b[t].values())} only one side {o}/{p} same order {sa[t]==sb[t]}", f"z {min(zs):.2f}-{max(zs):.2f}" if zs else "")
