# longest pauses between two log lines, per run: gaps.py <project> <slicer> <cores> [n]
import gzip,sys,re
p,s,c=sys.argv[1:4]; n=int(sys.argv[4]) if len(sys.argv)>4 else 14
L=[]
for l in gzip.open(f"peek/{p}-{s}-{c}/log.gz","rt",errors="replace"):
    m=re.match(r"\s*([0-9]+\.[0-9]+)\s+(.*)",l)
    if m: L.append((float(m[1]),m[2]))
G=sorted(((L[i+1][0]-L[i][0],i) for i in range(len(L)-1)),reverse=True)[:n]
print(f"== {p} {s} {c}: {len(L)} lines, last {L[-1][0] if L else None}")
for g,i in sorted(G,key=lambda x:x[1]): print(f"{L[i][0]:7.2f} +{g:5.2f}  {L[i][1][-110:]}  ->  {L[i+1][1][-80:]}")
