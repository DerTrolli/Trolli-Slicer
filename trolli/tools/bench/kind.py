# kind.py a.gcode b.gcode: per line type: are the drawn segments the same (as a set, whatever the order or start), and how much filament differs
import sys,re,collections
def segs(f):
    t='';tool=0;x=y=0.;z=0.;S=collections.defaultdict(collections.Counter);E=collections.Counter();ZL=collections.defaultdict(collections.Counter);lz=0.
    for l in open(f,errors='replace'):
        if l.startswith(';TYPE:'): t=l[6:].strip()
        elif l.startswith(';Z:'): lz=float(l[3:])
        elif l[0]=='T' and l[1:2].isdigit(): tool=int(l[1])
        elif l.startswith(('G1 ','G0 ','G2 ','G3 ')):
            d={m[0]:float(m[1:]) for m in re.findall(r'[XYZE]-?[\d.]+',l.split(';')[0])}
            nx,ny=d.get('X',x),d.get('Y',y)
            if d.get('E',0)>0 and (nx!=x or ny!=y):
                S[t][(lz,tool)+tuple(sorted([(x,y),(nx,ny)]))]+=1; E[t]+=d['E']
            x,y=nx,ny
    return S,E
a,ea=segs(sys.argv[1]); b,eb=segs(sys.argv[2])
for t in sorted(set(a)|set(b)):
    n=sum(a[t].values()); o=a[t]-b[t]; w=b[t]-a[t]; no,nw=sum(o.values()),sum(w.values())
    print('  %-26s %7d lines  %s  E %.2f -> %.2f%s'%(t,n,'all the same' if not no+nw else '%d only old, %d only new'%(no,nw),ea[t],eb[t],'' if not o else '  first at Z %.2f, layers %d'%(min(k[0] for k in o),len({k[0] for k in o}))))
