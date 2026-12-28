# speed-prime.py <gcode>: primed moves over 2 mm after tower lines, grouped by the comments/types around
import re,sys,math,collections
num=re.compile(r'([XYZEF])(-?\d*\.?\d+)')
L=open(sys.argv[1],errors="replace").read().split("\n")
x=y=z=0;primed=True;typ=last="";tool=None;C=collections.Counter();S=collections.Counter();ex={};layer=0;tc=0;per=collections.Counter();lz=0
note=""
for n,l in enumerate(L):
    if l.startswith(";TYPE:"): typ=l[6:].strip();continue
    if l.startswith(";LAYER_CHANGE"): layer+=1;tc=0;continue
    if l.startswith(";"):
        note=l[:50] if not re.match(r";(WIDTH|HEIGHT|Z:|WIPE)",l) else note; continue
    if re.match(r"T\d+\s*$",l.split(";")[0].strip()): tool=l.split(";")[0].strip();tc+=1;continue
    if not l.startswith("G1 "): continue
    c=dict(num.findall(l.split(";")[0]));nx=float(c.get("X",x));ny=float(c.get("Y",y));e=float(c.get("E",0));d=math.hypot(nx-x,ny-y);z=float(c.get("Z",z))
    if e<0: primed=False
    elif e>0: primed=True; last=typ if d>0 else last
    elif d>2 and primed and last=="Prime tower":
        k=(note,tc); C[k]+=1;S[k]+=d;ex.setdefault(k,[]).append((n+1,round(d,1)));per[layer]+=1
    x,y=nx,ny
for k,v in C.most_common(25): print(v,round(S[k]),k,ex[k][len(ex[k])//2],ex[k][1:3])
print("layers by count",sorted(collections.Counter(per.values()).items()))
b=[sum(per[i] for i in range(j,j+20)) for j in range(0,layer,20)];print("per 20 layers",b)
