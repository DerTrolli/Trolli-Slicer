import re,sys,datetime
L=[]
for l in open(sys.argv[1],errors="replace"):
    m=re.match(r"\[(\S+ \S+)\] \[(\S+)\] \[\w+\]\s*(.*)",l)
    if m: L.append((datetime.datetime.fromisoformat(m[1]),m[3][:110]))
lim=float(sys.argv[2]); t0=L[0][0]
for a,b in zip(L,L[1:]):
    d=(b[0]-a[0]).total_seconds()
    if d>=lim: print(f"{(a[0]-t0).total_seconds():7.2f} +{d:5.2f}  {a[1]}  ==> {b[1][:70]}")
print("total",(L[-1][0]-t0).total_seconds())
