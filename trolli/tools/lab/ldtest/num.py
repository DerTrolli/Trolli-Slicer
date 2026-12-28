import sys,re
for n in ("gradient","vyper"):
    a,b=[[l.strip() for l in open("win53/%s.%s"%(n,x)) if not l.startswith("M73")] for x in "ab"]
    N=re.compile(r"-?\d*\.?\d+"); big=0; k=0; mx=0; other=[]
    for p,q in zip(a,b):
        if p==q: continue
        k+=1
        if N.sub("#",p)!=N.sub("#",q): other.append((p,q)); continue
        d=max(abs(float(x)-float(y)) for x,y in zip(N.findall(p),N.findall(q))); mx=max(mx,d)
    print(n,len(a),len(b),"lines without progress lines; different",k,"largest difference of a number",round(mx,5),"other kind",len(other),other[:3])
