# phases.py <log>...: seconds per slicing step, from the times in the log (a step lasts until the next marker of the main line)
import re,sys,collections
from datetime import datetime
M=[('Slicing volumes...','1 cut into layers'),('Generating walls...','2 walls'),('Preparing fill surfaces...','4 infill areas'),('Bridge over infill - Start','5 bridges over infill'),
   ('Bridge over infill - End','6 infill lines'),('Gradient plan built','1b after gradient plan'),('message=Checking support','7 supports, overhangs'),('message=Generating skirt','8 tower, brim, skirt'),('Exporting G-code...','9 seams + G-code'),
   ('Exporting G-code finished','10 end'),('Starting the slicing process','0b start'),('message=Generating infill','6 infill lines'),('Detecting overhangs','7 supports, overhangs'),('estimate','3 curled')]
T=re.compile(r'^\[(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d+)\]')
for f in sys.argv[1:]:
    d=collections.OrderedDict(); cur='0 load'; t0=last=None; n=collections.Counter()
    for l in open(f,errors='replace'):
        m=T.match(l)
        if not m: continue
        t=datetime.fromisoformat(m[1]).timestamp()
        if t0 is None: t0=last=t
        for k,v in M:
            if k in l: d[cur]=d.get(cur,0)+t-last; last=t; cur=v; n[v]+=1; break
        end=t
    d[cur]=d.get(cur,0)+end-last
    print(f,'total %.2f'%(end-t0)); print('  '+'  '.join('%s %.2f(%d)'%(k,v,n[k]) for k,v in sorted(d.items())))
