import json,sys
r=json.load(open(sys.argv[1])); lim=float(sys.argv[2]); dep=int(sys.argv[3])
t=r["trees"]["cpu"]
def p(k,d):
    ch=k[2] if len(k)>2 else []
    # collapse single chains
    n=k[0]
    if k[1]>=lim and d<=dep: print("  "*d+"%7.0f  %s"%(k[1],n[:110]))
    for c in ch:
        if c[1]>=lim: p(c,d+(0 if len([1 for x in ch if x[1]>=lim])==1 and c[1]>k[1]*.97 else 1))
p(t,0)
print("-- self"); 
for n,v in r["tables"]["cpu"]["self"][:32]: print("%7.0f %s"%(v,n[:130]))
