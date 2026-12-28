import subprocess,re,collections
N=re.compile(r"-?\d*\.?\d+")
for n in ("gradient","vyper"):
    for x in "ab":
        open("win53/%s.%s2"%(n,x),"w").writelines(l.strip()+"\n" for l in open("win53/%s.%s"%(n,x)) if l.strip() and not l.startswith("M73"))
    out=subprocess.run(["diff","win53/%s.a2"%n,"win53/%s.b2"%n],capture_output=True,text=True).stdout
    hunks=re.split(r"(?m)^\d+(?:,\d+)?[acd]\d+(?:,\d+)?\n",out)[1:]
    small=0; other=[]; mx=0; lines=0
    for h in hunks:
        a=[l[2:] for l in h.splitlines() if l.startswith("< ")]; b=[l[2:] for l in h.splitlines() if l.startswith("> ")]
        lines+=len(a)+len(b)
        if len(a)==len(b) and all(N.sub("#",p)==N.sub("#",q) for p,q in zip(a,b)):
            d=max(abs(float(x)-float(y)) for p,q in zip(a,b) for x,y in zip(N.findall(p),N.findall(q)))
            if d<=0.0021: small+=1; mx=max(mx,d); continue
        other.append((a,b))
    ex=[0,0]
    for k,x in enumerate("ab"):
        for l in open("win53/%s.%s2"%(n,x)):
            m=re.search(r"^G[123] .*E(-?[\d.]+)",l)
            if m and float(m[1])>0: ex[k]+=float(m[1])
    print(n,"differing lines",lines,"places",len(hunks),"only last digit",small,"max",round(mx,4),"other",len(other),"pushed out Win/Linux mm",[round(e,2) for e in ex])
    for a,b in sorted(other,key=lambda t:-len(t[0])-len(t[1]))[:3]: print("   ",len(a),len(b),a[:3],b[:3])
