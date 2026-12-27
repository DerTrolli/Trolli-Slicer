# layerpic.py out.ppm z a.gcode b.gcode : walls grey, sparse infill red, side by side
import sys,re
z=float(sys.argv[2]); W=700; pics=[]
def segs(f):
    t='';x=y=0.;lz=0;S=[]
    for l in open(f,errors='replace'):
        if l.startswith(';TYPE:'): t=l[6:].strip()
        elif l.startswith(';Z:'): lz=float(l[3:])
        elif l.startswith(('G1 ','G2 ','G3 ')):
            d={m[0]:float(m[1:]) for m in re.findall(r'[XYE]-?[\d.]+',l.split(';')[0])}; nx,ny=d.get('X',x),d.get('Y',y)
            if d.get('E',0)>0 and abs(lz-z)<.001 and (nx,ny)!=(x,y): S.append((t,x,y,nx,ny))
            x,y=nx,ny
    return [s for s in S if 'tower' not in s[0]]
A=[segs(f) for f in sys.argv[3:]]; xs=[q for s in A[0] for q in (s[1],s[3])]; ys=[q for s in A[0] for q in (s[2],s[4])]
x0,x1,y0,y1=min(xs),max(xs),min(ys),max(ys); k=(W-20)/max(x1-x0,y1-y0); img=[[(255,255,255)]*(W*len(A)) for _ in range(W)]
for n,S in enumerate(A):
    for t,a,b,c,d in S:
        col=(220,30,30) if t=='Sparse infill' else (150,150,150); m=int(max(abs(c-a),abs(d-b))*k)+1
        for i in range(m+1):
            px=int(10+(a+(c-a)*i/m-x0)*k); py=int(W-10-(b+(d-b)*i/m-y0)*k)
            for dx in (0,1):
                for dy in (0,1):
                    if 0<=px+dx<W and 0<=py+dy<W: img[py+dy][n*W+px+dx]=col
open(sys.argv[1],'wb').write(b'P6 %d %d 255\n'%(W*len(A),W)+bytes(v for r in img for p in r for v in p))
