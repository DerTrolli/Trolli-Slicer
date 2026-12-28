# look of tops and seams: walls-look.py top <gcode> | seam <gcode>
import re,sys
from math import hypot
from collections import Counter,defaultdict
mode,fn=sys.argv[1:3]
pat=re.compile(r"([XYZEFIJ])(-?[\d.]+)")
x=y=z=0.;typ="";runs=[];run=None;tool=0
for l in open(fn,errors="replace"):
    if l.startswith(";TYPE:"): typ=l[6:].strip(); continue
    m=re.match(r"T(\d)\b",l)
    if m: tool=int(m[1]); continue
    if l[:3] not in("G1 ","G0 ","G2 ","G3 "): continue
    a={k:float(v) for k,v in pat.findall(l.split(";")[0])}
    nx,ny=a.get("X",x),a.get("Y",y);z=a.get("Z",z);e=a.get("E",0.)
    if (nx,ny)!=(x,y):
        if e>0:
            if run is None or run[0]!=typ: run=[typ,z,tool,[(x,y)]]; runs.append(run)
            run[3].append((nx,ny))
        else: run=None
    x,y=nx,ny
if mode=="top":
    # length of each line type by height
    d=defaultdict(float)
    for t,zz,k,p in runs:
        if t in("Top surface","Internal solid infill","Sparse infill","Bottom surface","Inner wall","Outer wall"): d[(round(zz,2),t)]+=sum(hypot(b[0]-a[0],b[1]-a[1]) for a,b in zip(p,p[1:]))
    for t in("Top surface","Internal solid infill","Sparse infill","Bottom surface","Inner wall","Outer wall"): print(t,{k[0]:round(v) for k,v in sorted(d.items()) if k[1]==t and (k[0]<1 or 2<k[0]<4.3)})
else:
    c=Counter()
    ow=[r for r in runs if r[0]=="Outer wall"]
    xs=[a[0] for r in ow for a in r[3]];ys=[a[1] for r in ow for a in r[3]]
    joint=(min(xs)+max(xs))/2;lo,hi=min(ys),max(ys)
    for t,zz,k,p in ow:
        s=0.
        for a,b in zip(p,p[1:]):
            if abs(a[0]-joint)>.6 or abs(b[0]-joint)>.6: break
            s+=hypot(b[0]-a[0],b[1]-a[1])
        c[(k,"at joint" if abs(p[0][0]-joint)<.6 else "elsewhere",round(p[0][0]-joint,1),round(p[0][1]-lo,1),"after",round(s))]+=1
    print(fn.split("/")[-2],"size",round(hi-lo,1),sum(c.values())); [print("  ",k,v) for k,v in c.most_common(8)]
