import collections,sys
def f(d):
    L=collections.defaultdict(collections.Counter);z=0;k="";x=y="0"
    for l in open(d,errors="replace"):
        if l.startswith("; FEATURE:") or l.startswith(";TYPE:"): k=l.split(":",1)[1].strip()
        elif l.startswith(";Z:") or l.startswith("; Z_HEIGHT:"): z=float(l.split(":")[1])
        elif l.startswith(("G1","G0")):
            m=dict((w[0],w[1:]) for w in l.split(";")[0].split()[1:])
            nx,ny=m.get("X",x),m.get("Y",y)
            if "E" in m and not m["E"].startswith("-") and (nx,ny)!=(x,y): L[(z,k)][tuple(sorted([(x,y),(nx,ny)]))]+=1
            x,y=nx,ny
    return L
n,a=f(sys.argv[1]),f(sys.argv[2])
bad=[q for q in n if "upport" not in q[1] and a[q]!=n[q]]
print("areas with other lines",len(bad))
for q in bad[:14]:
    u,v=n[q]-a[q],a[q]-n[q]; print(q,"lines",sum(n[q].values()),"missing",sum(u.values()),"new",sum(v.values()),list(u)[:3],list(v)[:3])
