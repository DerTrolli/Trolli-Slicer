import re,sys,collections,math
for f in sys.argv[1:]:
    t="?";e=collections.Counter();tc=0;rel=True;last=0.;tool=None;hours=None;cfg={};ret=0;layers=0
    for l in open(f,errors="replace"):
        if l[0]==";":
            if l.startswith(";TYPE:"): t=l[6:].strip()
            elif l.startswith(";LAYER_CHANGE"): layers+=1
            else:
                m=re.match(r"; (prime_volume|prime_tower_width|flush_multiplier|wipe_tower_filament|layer_height|wall_loops|sparse_infill_density|enable_prime_tower|enable_support|filament_minimal_purge_on_wipe_tower|total filament change|total filament used \[g\]|estimated printing time \(normal mode\)|wall_generator|filament_prime_volume|dithering[a-z_]*|mixed_[a-z_]*) = (.*)",l)
                if m: cfg[m[1]]=m[2].strip()[:70]
            continue
        if re.match(r"T\d",l):
            if l.split()[0]!=tool: tc+=1; tool=l.split()[0]
        if l[:2] in("G1","G2","G3"):
            m=re.search(r" E(-?\d*\.?\d+)",l)
            if m:
                v=float(m[1])
                if v>0 and re.search(r" [XY]",l): e[t]+=v
                elif v<0: ret+=1
    g=lambda mm: mm*math.pi*(1.75/2)**2/1000*1.32
    tower=sum(v for k,v in e.items() if "tower" in k.lower())
    print("==",f.split("/")[-1]); print(" changes",tc,"| tower g %.1f"%g(tower),"| model g %.1f"%g(sum(e.values())-tower),"| retractions",ret,"| layers",layers)
    print(" ",{k:round(g(v),1) for k,v in e.most_common()}); print(" ",cfg)
