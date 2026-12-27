# grid.py <proj folder> <models folder> <stock app folder>: plates for the comparison of all slicers (polygons x copies x kind of print).
# Writes for every polygon count and number of copies: g-<level>-<copies>.stl-free plain 3MF (all slicers can read it), one STL per level, and Orca projects per kind of print.
import sys,os,math,struct,zipfile,json
HERE=os.path.dirname(os.path.abspath(__file__)); s=open(HERE+'/plates.py').read(); exec(compile(s[:s.index('# ---- A.')],'plates.py','exec'))
ms=src.replace("k['printable_area']=['0x0','%dx0'%bed,'%dx%d'%(bed,bed),'0x%d'%bed]; k['printable_height']='600'","bed=265 if not bed else bed").replace("k['wipe_tower_x']=['20']; k['wipe_tower_y']=[str(bed-80)]","pass").replace("px,py,row=20.,20.,0.","px,py,row=22.,12.,0.").replace("lo[0]+12;","lo[0]+3;").replace("row+12;","row+3;")
assert ms.count('bed=265')==1 and ms.count('+3;')>=2
_old=M; exec(compile(ms,'make2','exec')); M=_old if _old else M; ONLY=None; _make=make; U1['conf']=C
b=mesh('bunny'); lo=[min(p[i] for p in b[0]) for i in range(3)]; hi=[max(p[i] for p in b[0]) for i in range(3)]; k=45/max(hi[i]-lo[i] for i in range(3)); c=[(lo[i]+hi[i])/2 for i in range(3)]
b=([((p[0]-c[0])*k,(p[1]-c[1])*k,(p[2]-lo[2])*k) for p in b[0]],b[1])
def bumps(m):   # the same fine surface for every level, only sampled finer and finer; the bottom stays flat
    v,t=m; N=[[0.,0.,0.] for _ in v]
    for a,q,r in t:
        A,Q,R=v[a],v[q],v[r]; u=[Q[i]-A[i] for i in range(3)]; w=[R[i]-A[i] for i in range(3)]; n=(u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0])
        for e in (a,q,r):
            for i in range(3): N[e][i]+=n[i]
    o=[]; S=math.sin
    for p,n in zip(v,N):
        l=math.sqrt(sum(x*x for x in n)) or 1; x,y,z=p; d=.10*S(3.1*x+1)*S(2.9*y)*S(3.3*z)+.05*S(9.7*x)*S(9.1*y+2)*S(10.3*z)+.025*S(23*x)*S(25*y)*S(24*z); d*=min(1,z/2)
        o.append(tuple(p[i]+d*n[i]/l for i in range(3)))
    return o,t
KIND={'standard':{},'supports':{'enable_support':'1','support_type':'tree(auto)','support_style':'organic'},'strong':{'layer_height':'0.12','wall_loops':'4','sparse_infill_density':'30%','sparse_infill_pattern':'gyroid'}}
print('bunny',hi[0]-lo[0],hi[1]-lo[1],hi[2]-lo[2],'scale',k)
cur=b
for lv in range(4):
    if lv: cur=sub(cur)
    n='bunny%d'%lv; M[n]=bumps(cur); v,t=M[n]
    with open(P+n+'.stl','wb') as f: f.write(b'\0'*80+struct.pack('<I',len(t))); f.write(b''.join(struct.pack('<12fH',0,0,0,*v[a],*v[q],*v[r],0) for a,q,r in t))
    body='<object id="1" type="model"><mesh><vertices>\n'+''.join('<vertex x="%.6g" y="%.6g" z="%.6g"/>\n'%p for p in v)+'</vertices><triangles>\n'+''.join('<triangle v1="%d" v2="%d" v3="%d"/>\n'%q for q in t)+'</triangles></mesh></object>'
    for cp in (1,5,25):
        w=[max(p[i] for p in v)-min(p[i] for p in v) for i in range(2)]; m=[min(p[i] for p in v) for i in range(2)]; per=5; items=[(22+i%per*47-m[0],12+i//per*47-m[1]) for i in range(cp)]
        with zipfile.ZipFile(P+'g-%d-%d.3mf'%(lv,cp),'w',zipfile.ZIP_DEFLATED,compresslevel=1) as z:
            z.writestr('[Content_Types].xml',U1['ct']); z.writestr('_rels/.rels','<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel-1" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
            z.writestr('3D/3dmodel.model','<?xml version="1.0" encoding="UTF-8"?>\n<model unit="millimeter" xml:lang="en-US" xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02"><resources>\n'+body+'</resources>\n<build>'+''.join('<item objectid="1" transform="1 0 0 0 1 0 0 0 1 %.4f %.4f 0"/>'%q for q in items)+'</build></model>')
        for kd,cfg in KIND.items():
            nm='g-%d-%d-%s'%(lv,cp,kd); objs=[ob(n) for _ in range(cp)]; _make(nm,'Comparison',objs,cfg,bed=0); T[-1].update(level=lv,copies=cp,kind=kd,size=w)
    print(n,len(t),'triangles',[round(q,1) for q in w],flush=True)
json.dump(T,open(P+'grid.json','w'),indent=1)

import subprocess; subprocess.run([sys.executable,HERE+'/place.py',P],check=True)   # 25 copies: positions as in the plain file
