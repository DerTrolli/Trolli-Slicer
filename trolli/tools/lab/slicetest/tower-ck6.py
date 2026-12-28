# tower-ck6.py <gcode>: pushes in place that happen more than 0.05 mm above the next tower line
import sys,re
for f in sys.argv[1:]:
    z=0.;pend=[];bad=[];typ=""
    for n,l in enumerate(open(f,errors="replace"),1):
        if l.startswith(";TYPE:"): typ=l[6:].strip()
        if not l.startswith("G1 "): continue
        c=dict(re.findall(r" ([XYZE])(-?\d*\.?\d+)",l.split(";")[0])); z=float(c.get("Z",z)); e=float(c.get("E",0))
        if e>0 and "X" not in c and "Y" not in c: pend.append((z,n))
        elif e>0:
            if typ=="Prime tower": bad+=[(round(a-z,2),k) for a,k in pend if a-z>.05]
            pend=[]
    print(f.split("/")[-1],f.split("/")[-2],"pushes above the tower:",len(bad),max(bad) if bad else "")
