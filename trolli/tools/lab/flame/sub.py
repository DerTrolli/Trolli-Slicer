import json,glob,sys
r=json.load(open(glob.glob(sys.argv[1])[0])); t=r["trees"][sys.argv[2]]; w=sys.argv[3]; mn=float(sys.argv[4]); dep=int(sys.argv[5])
tot=t[1]; out=[]
def find(t):
    if t[0]==w: out.append(t); return
    for c in (t[2] if len(t)>2 else []): find(c)
find(t)
def merge(a):
    m={}
    for t in a:
        x=m.setdefault(t[0],[t[0],0,[]]); x[1]+=t[1]; x[2]+= t[2] if len(t)>2 else []
    return sorted(m.values(),key=lambda x:-x[1])
def p(l,d):
    for t in merge(l):
        if t[1]<mn or d>dep: continue
        print(" "*d,round(t[1]),t[0][:100]); p(t[2],d+1)
p(out,0)
