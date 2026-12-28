# tower-ck5.py <old.gcode> <new.gcode>: E sum per tool, pushes above the tower, and which lines differ
import sys,re,collections,difflib
def load(f):
    ls=[]
    for l in open(f,errors="replace"):
        l=l.rstrip("\n")
        if l.startswith(";") and not l.startswith(";TYPE"): continue
        ls.append(l.split(" ;")[0])
    return ls
def info(ls):
    t=0;E=collections.Counter();air=0;d=collections.Counter();prev=""
    unprimed=0
    for l in ls:
        m=re.match(r"T(\d+)\s*$",l)
        if m: t=int(m[1])
        if l.startswith("G1 "):
            m=re.search(r" E(-?\d*\.?\d+)",l); e=float(m[1]) if m else 0
            xy=" X" in l or " Y" in l
            if m:
                E[t]+=e
                if xy and e>0:
                    if d[t]>.05: unprimed+=1
                    d[t]=0
                elif e<0: d[t]-=e
                else: d[t]=max(0,d[t]-e)
                if prev and e<0 and not xy: air+=1
            prev=l if (m and e>0 and not xy) else ""
    return dict((k,round(v,2)) for k,v in E.items()),air,unprimed
a,b=load(sys.argv[1]),load(sys.argv[2])
ia,ib=info(a),info(b)
print("  E per tool old",ia[0]); print("  E per tool new",ib[0]); print("  push+pull at once",ia[1],"->",ib[1],"| lines printed while pulled back",ia[2],"->",ib[2])
ca=collections.Counter(re.sub(r"[-\d.]+","#",l) if not re.match(r"G1 E",l) else l for l in a); cb=collections.Counter(re.sub(r"[-\d.]+","#",l) if not re.match(r"G1 E",l) else l for l in b)
print("  fewer:",dict((ca-cb).most_common(6)),"more:",dict((cb-ca).most_common(6)))
pat=lambda ls:[l for l in ls if re.match(r"G1 .*[XY].* E\.?\d",l) or re.match(r"G1 .*[XY]",l)]
print("  XY moves identical:",[re.sub(r" [ZF][\d.]+","",l) for l in pat(a)]==[re.sub(r" [ZF][\d.]+","",l) for l in pat(b)])
