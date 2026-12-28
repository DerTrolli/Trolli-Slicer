import re,sys,collections
for fn in sys.argv[1:]:
    t="";s=collections.Counter()
    for l in open(fn,errors="replace"):
        if l.startswith(";TYPE:"): t=l[6:].strip()
        elif l.startswith("G1 ") and (" X" in l or " Y" in l):
            m=re.search(r" E(-?\d*\.?\d+)",l.split(";")[0])
            if m and float(m[1])>0: s[t]+=float(m[1])
    print(fn.split("/")[-2],{k:round(v) for k,v in sorted(s.items())})
