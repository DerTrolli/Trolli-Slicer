import sys,hashlib,collections
v,p,n=sys.argv[1:4]; runs=[]
for k in range(1,int(n)+1):
    h={};z=0;key="start"
    try: F=open(f"flame/step/{v}/{p}-m{k}/plate_1.gcode.full",errors="replace")
    except OSError: print("missing",k); continue
    for l in F:
        if l.startswith("; FEATURE:") or l.startswith(";TYPE:"): key=l.split(":",1)[1].strip()
        elif l.startswith(";Z:") or l.startswith("; Z_HEIGHT:"): z=float(l.split(":")[1])
        elif l.startswith("G1") and " E" in l: h.setdefault((z,key),hashlib.md5()).update(l.encode())
    runs.append({k:x.hexdigest() for k,x in h.items()})
keys=set().union(*runs); bad=collections.Counter(); groups=collections.Counter(hash(tuple(sorted(r.items()))) for r in runs)
odd=collections.defaultdict(list)
for q in keys:
    c=collections.Counter(r.get(q) for r in runs)
    if len(c)>1: bad[q[1]]+=1; odd[q[1]].append((q[0],sorted(c.values())))
print(v,p,"runs",len(runs),"different results",len(groups),dict(bad))
for k in odd: print("   ",k,sorted(odd[k])[:12])
# keep the first run and one of every different result, drop the rest of these copies
import shutil
seen=set()
for k in range(1,int(n)+1):
    d=f"flame/step/{v}/{p}-m{k}"
    if k-1<len(runs):
        g=hash(tuple(sorted(((q,h) for q,h in runs[k-1].items() if "upport" not in q[1] and q[1]!="Skirt"))))
        if g in seen: shutil.rmtree(d)
        else: seen.add(g); print("    kept run",k)
print("   different without supports:",len(seen))
