# zjump.py files: way of walls that rises or falls more than it advances, wall way below the layer top, per object; top height of the pocket floors
import sys,re,math,collections
num=re.compile(r'([XYZE])(-?\d*\.?\d+)')
for fn in sys.argv[1:]:
    x=y=z=0.;lz=None;typ='';jump=low=tot=0.;worst=0.;floor=collections.Counter();half=[0.,0.]
    for line in open(fn,errors='replace'):
        if line.startswith(';Z:'): lz=float(line[3:]);continue
        if line.startswith(';TYPE:'): typ=line[6:].strip();continue
        if not line.startswith('G1 '): continue
        d=dict(num.findall(line.split(';')[0]));nx,ny,nz=(float(d.get(k,v)) for k,v in zip('XYZ',(x,y,z)));e=float(d.get('E',0))
        L=math.hypot(nx-x,ny-y)
        if e>0 and L>0 and lz:
            if typ=='Outer wall':
                tot+=L; dz=abs(nz-z)
                if dz>L: jump+=L
                worst=max(worst,dz/L)
                if min(z,nz)<lz-.004:
                    low+=L
                    if math.hypot(x-60,y-60)<21: half[x>60]+=L
            if typ=='Top surface' and abs((x+nx)/2-90)<4 and abs((y+ny)/2-130)<4 and lz<9: floor[(lz,round(nz-lz,2))]+=round(L,1)
        x,y,z=nx,ny,nz
    print(f'{fn.split("/")[-2]}: outer wall {tot:.0f} mm, {low:.0f} below the layer top (dome left/right {half[0]:.0f}/{half[1]:.0f}), steeper than 45 deg {jump:.1f} mm, steepest {worst:.2f}; pocket floor {dict((k,round(v,1)) for k,v in floor.items())}')
