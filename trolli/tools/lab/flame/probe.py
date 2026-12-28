import sys,glob,collections,re
p=sys.argv[1]; R={}
fp=collections.Counter()
for f in sorted(glob.glob(f"flame/probe/{p}/*"),key=lambda x:int(x.split("/")[-1])):
    d={};n=0;seen=collections.Counter()
    for l in open(f):
        if l.startswith("PROBEFP"): fp[" ".join(l.split()[2:])]+=1; seen[l.split()[1]]+=1; continue
        w=l.split(); 
        if w[1]=="GC": d[("zz-gcode",0,w[4],int(w[2]))]=w[3]
        elif len(w)==7:
            for name,h in zip(("lslices","slices","fill","expoly"),w[3:]): d[(w[1],seen[w[1]],name,int(w[2]))]=h
    if d: R[f.split("/")[-1]]=d
print("runs",len(R),dict(fp)); keys=sorted(set().union(*R.values()))
common={q:collections.Counter(r.get(q) for r in R.values()).most_common(1)[0][0] for q in keys}
for k,r in R.items():
    bad=[q for q in keys if r.get(q)!=common[q]]
    if bad:
        c=collections.Counter((q[0],q[2]) for q in bad); print("odd run",k,dict(c)); first=min(q[0] for q in bad); print("    first:",[q[2:] for q in bad if q[0]==first][:40])
