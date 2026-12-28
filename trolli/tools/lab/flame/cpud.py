import collections
d=collections.defaultdict(lambda:collections.defaultdict(int)); t={}
for l in open("flame/out/g0/cpu"):
    p=l.split(None,5)
    if len(p)<6: continue
    t[p[0]]=float(p[1]); d[p[0]][(p[2],p[5].strip())]+=int(p[3])+int(p[4])
for a,b in (("a","b"),("c","d")):
    print(a,b,"%.1f s"%(t[b]-t[a]), 'total ms',10*sum(max(0,v-d[a].get(k,0)) for k,v in d[b].items()))
    for k,v in sorted(((v-d[a].get(k,0),k) for k,v in d[b].items()),reverse=True)[:9]:
        if k>0: print("   %d ms"%(k*10),v)
