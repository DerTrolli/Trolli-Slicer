import sys,glob,os
def rd(n):
    d={"type":{},"first":{},"retafter":{},"wetfrom":{},"fancmd":{}}
    for l in open(f"stat/{n}.txt"):
        l=l.rstrip("\n")
        if "|" in l and l.split("|")[0] in d: p=l.split("|"); d[p[0]][p[1]]=p[2:]
        else: k,_,v=l.partition(" "); d[k]=v
    return d
def sec(t):
    s=0
    for w in t.split(): s+=int(w[:-1])*{"d":86400,"h":3600,"m":60,"s":1}[w[-1]]
    return s
if __name__=="__main__":
    names=sys.argv[1:] or sorted({f[11:-4] for f in glob.glob("stat/stock-*.txt")})
    K=["g","changes","travels","travel_m","open_n","open_m","open_wet_n","open_wet_mm","wet_over3","tower_ways","tower_way_m","retractions","retract_mm","retract_tc","per10mm","max_in_10mm","over15_in_10mm","same_mm_max","outer_pieces","outer_closed","seam_median","seam_within1"]
    for n in names:
        a,b=rd("stock-"+n),rd("ours-"+n); print("\n##",n,a["time"],"->",b["time"],sec(b["time"])-sec(a["time"]),"s")
        print("  "+"; ".join(f"{k} {a[k]}" if a[k]==b[k] else f"**{k} {a[k]} -> {b[k]}**" for k in K))
        for q in("type","first"):
            for t in sorted(set(a[q])|set(b[q])):
                x,y=a[q].get(t),b[q].get(t)
                if x!=y: print("  ",q,t,x,"->",y)
        if a["firstorder"]!=b["firstorder"]: print("  first A",a["firstorder"][:700]); print("  first B",b["firstorder"][:700])
        if a["wetfrom"]!=b["wetfrom"]: print("  wet",a["wetfrom"],b["wetfrom"])
        if a["retafter"]!=b["retafter"]: print("  ret",a["retafter"],b["retafter"])
