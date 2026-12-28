# time per step from the recorded logs, same step names for all relatives of Slic3r: phases.py <cores> [regex]
import gzip,sys,re,os,glob
c=sys.argv[1]; rx=re.compile(sys.argv[2] if len(sys.argv)>2 else "-1-")
def lines(d):
    f=d+"/own.log.gz"
    if os.path.exists(f):
        t0=float(open(d+"/start.txt").read())
        for l in gzip.open(f,"rt",errors="replace"):
            m=re.match(r"\s*([0-9]+\.[0-9]+)\s+(.*)",l)
            if m:
                t=float(m[1]); yield (t-t0 if t>1e6 else t),m[2]
    else:
        for l in gzip.open(d+"/log.gz","rt",errors="replace"):
            m=re.match(r"\s*([0-9]+\.[0-9]+)\s+(.*)",l)
            if m: yield float(m[1]),m[2]
STEPS=[("slice","slice_mesh to polygons","removing top empty"),("extra walls","Generating extra perimeters for region 0 in parallel - start","Generating extra perimeters for region 0 in parallel - end"),
("walls","Generating perimeters in parallel - start","Generating perimeters in parallel - end"),("solid detect","Detecting solid surfaces for region 0 in parallel - start","Discovering vertical shells for region 0 in parallel - start : ensure"),
("vert shells","Discovering vertical shells for region 0 in parallel - start : ensure","Discovering vertical shells for region 0 in parallel - end"),("ext surf","Processing external surfaces for region 0 in parallel - start","Processing external surfaces for region 0 in parallel - end"),
("bridge inf","Bridge over infill - Start","Bridge over infill - End"),("fill","Filling layers in parallel - start","Filling layers in parallel - end")]
P=sorted({os.path.basename(d).rsplit("-",2)[0] for d in glob.glob("peek/*-"+c) if rx.search(os.path.basename(d))})
for p in P:
    print("==",p); print("%-9s"%""+"".join("%12s"%s[0] for s in STEPS)+"%12s%12s"%("rest after","all"))
    for s in ("original","trolli","orca","bambu","prusa"):
        d="peek/%s-%s-%s"%(p,s,c)
        L=list(lines(d)); r=[]; end=0
        for n,a,b in STEPS:
            t=0; st=None
            for x,l in L:
                if a in l and st is None: st=x
                elif b in l and st is not None: t+=x-st; end=max(end,x); st=None
            r.append(t)
        try: al=float(open(d+"/res.txt").read().split()[1])
        except Exception: al=0
        print("%-9s"%s+"".join("%12.2f"%x for x in r)+"%12.2f%12.2f"%(al-end,al))
