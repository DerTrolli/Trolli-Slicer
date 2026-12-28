# chk9.py file.gcode: dips after tower changes, travels below printed height, first-layer order, plastic per filament
import re,sys
f=sys.argv[1]; z=None;x=y=0.;tw=None;ch=dips=0;deep=0.;px=py=0;typ='';lay=0;tool=None;order=[];ez={};E=0;layerz=0
low=0;f1=set();skirt={};nz=0;used={}
rel=True
for l in open(f):
    if l.startswith(';TYPE:'):
        typ=l[6:].strip()
        if lay<=1: order.append((tool,typ))
        continue
    if l.startswith(';LAYER_CHANGE'): lay+=1; continue
    if l.startswith('; CP TOOLCHANGE END'): tw=z;ch+=1;px,py=x,y;continue
    m=re.match(r'T(\d+)\b',l)
    if m: tool=int(m[1]); continue
    if l.startswith('G1 '):
        a={k:float(v) for k,v in re.findall(r'\s([XYZE])(-?[\d.]+)',l.split(';')[0])}
        nx=a.get('X',x);ny=a.get('Y',y)
        if tw is not None and abs(nx-px)+abs(ny-py)>6: tw=None
        if 'Z' in a:
            if tw is not None and z is not None and a['Z']<tw-0.005: dips+=1;deep=max(deep,tw-a['Z']);tw=None
            if a['Z']<0.03: nz+=1
            z=a['Z']
        if a.get('E',0)>0 and ('X' in a or 'Y' in a): used[tool]=used.get(tool,0)+a['E']
        x,y=nx,ny
o=[]
for t in order:
    if not o or o[-1]!=t: o.append(t)
print(f.split('/')[-2],'layers',lay,'tower changes',ch,'dips',dips,'deepest %.2f'%deep,'z<0.03:',nz,'| E mm',{k:round(v) for k,v in used.items()})
print('  first layer:',' > '.join(f"T{a}:{b}" for a,b in o)[:700])
