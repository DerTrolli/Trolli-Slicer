# make.py <project folder> <models folder>: writes the test plates t-*.3mf and tests.json. Only the Python standard library.
import zipfile,re,json,math,struct,sys,os
P,MD=sys.argv[1]+'/',sys.argv[2]+'/'
def base(f):
    z=zipfile.ZipFile(P+f); r=lambda n:z.read(n).decode(); return dict(conf=json.loads(r('Metadata/project_settings.config')),top=r('3D/3dmodel.model'),ct=r('[Content_Types].xml'),rl=r('_rels/.rels'))
U1,VY=base('mybenchies.3mf'),base('vy-benchy.3mf')
# ---------- models: (vertices, triangles)
def of3mf(f,which=None,own=False):
    z=zipfile.ZipFile(f if own else MD+f); out=[]
    for n in sorted(z.namelist()):
        if not n.endswith('.model'): continue
        d=z.read(n).decode()
        for m in re.finditer(r'<object [^>]*>.*?</object>',d,re.S):
            b=m[0]; v=[tuple(map(float,q)) for q in re.findall(r'<vertex x="([^"]*)" y="([^"]*)" z="([^"]*)"',b)]
            if v: out.append((v,[tuple(map(int,q)) for q in re.findall(r'<triangle v1="(\d+)" v2="(\d+)" v3="(\d+)"',b)]))
    return out if which is None else out[which]
def stl(f):
    d=open(MD+f,'rb').read(); n=struct.unpack('<I',d[80:84])[0]; ix={}; v=[]; t=[]
    for i in range(n):
        q=struct.unpack('<9f',d[84+50*i+12:84+50*i+48]); a=[]
        for k in (0,3,6):
            p=q[k:k+3]
            if p not in ix: ix[p]=len(v); v.append(p)
            a.append(ix[p])
        if len(set(a))==3: t.append(tuple(a))
    return v,t
def obj(f):
    v=[];t=[]
    for l in open(MD+f):
        w=l.split()
        if w[:1]==['v']: v.append(tuple(map(float,w[1:4])))
        elif w[:1]==['f']:
            q=[int(x.split('/')[0])-1 for x in w[1:]]; t+=[(q[0],q[i],q[i+1]) for i in range(1,len(q)-1)]
    return v,t
def box(x,y,z,o=(0,0,0)):
    v=[(o[0]+x*(i&1),o[1]+y*(i>>1&1),o[2]+z*(i>>2)) for i in range(8)]
    return v,[(0,2,1),(1,2,3),(4,5,6),(5,7,6),(0,1,4),(1,5,4),(2,6,3),(3,6,7),(0,4,2),(2,4,6),(1,3,5),(3,7,5)]
def grid(nx,ny,hole):  # height field over a grid: z(i,j)
    return None
def plate(n,cell,r,h,k=24):  # n x n through holes in a plate, every cell a square with a round hole
    V={};v=[];t=[]
    def ix(p):
        q=tuple(round(c,5) for c in p)
        if q not in V: V[q]=len(v); v.append(q)
        return V[q]
    s=cell/2
    for a in range(n):
        for b in range(n):
            cx,cy=(a+.5)*cell,(b+.5)*cell; I=[];O=[]
            for i in range(k):
                w=2*math.pi*i/k; c,e=math.cos(w),math.sin(w); m=s/max(abs(c),abs(e)); I.append((cx+r*c,cy+r*e)); O.append((cx+m*c,cy+m*e))
            for i in range(k):
                j=(i+1)%k
                for z,f in ((h,1),(0,0)):
                    A,B,C,D=[ix((*p,z)) for p in (I[i],O[i],O[j],I[j])]; t+=[(A,B,C),(A,C,D)] if f else [(A,C,B),(A,D,C)]
                A,B,C,D=ix((*I[i],0)),ix((*I[j],0)),ix((*I[j],h)),ix((*I[i],h)); t+=[(A,C,B),(A,D,C)]
                mx,my=(O[i][0]+O[j][0])/2,(O[i][1]+O[j][1])/2; L=n*cell
                if min(mx,my,L-mx,L-my)<1e-6: A,B,C,D=ix((*O[i],0)),ix((*O[j],0)),ix((*O[j],h)),ix((*O[i],h)); t+=[(A,B,C),(A,C,D)]
    return v,t
def gear(teeth,r,b,h,twist=0,steps=1,k=16):  # ring gear, round bore, helical when twisted
    N=teeth*k; v=[];t=[]
    for s in range(steps+1):
        z=h*s/steps; tw=twist*s/steps
        for i in range(N):
            w=2*math.pi*i/N; x=(i%k)/k; q=r+(2.2 if .15<x<.45 else 0 if .6<x or x==0 else 1.1); v.append((q*math.cos(w+tw),q*math.sin(w+tw),z)); v.append((b*math.cos(w),b*math.sin(w),z))
    I=lambda s,i,q:2*(s*N+i%N)+q
    for i in range(N):
        for s in range(steps):
            a,B,c,d=I(s,i,0),I(s,i+1,0),I(s+1,i+1,0),I(s+1,i,0); t+=[(a,B,c),(a,c,d)]
            a,B,c,d=I(s,i,1),I(s,i+1,1),I(s+1,i+1,1),I(s+1,i,1); t+=[(a,c,B),(a,d,c)]
        a,B,c,d=I(0,i,0),I(0,i+1,0),I(0,i+1,1),I(0,i,1); t+=[(a,c,B),(a,d,c)]
        a,B,c,d=[I(steps,i,0),I(steps,i+1,0),I(steps,i+1,1),I(steps,i,1)]; t+=[(a,B,c),(a,c,d)]
    return v,t
def tube(a,b,r,k=8):
    d=[b[i]-a[i] for i in range(3)]; L=math.sqrt(sum(c*c for c in d)); d=[c/L for c in d]; u=(0,0,1) if abs(d[2])<.9 else (1,0,0)
    e=[d[1]*u[2]-d[2]*u[1],d[2]*u[0]-d[0]*u[2],d[0]*u[1]-d[1]*u[0]]; l=math.sqrt(sum(c*c for c in e)); e=[c/l for c in e]; f=[d[1]*e[2]-d[2]*e[1],d[2]*e[0]-d[0]*e[2],d[0]*e[1]-d[1]*e[0]]
    v=[tuple(p[q]+r*(math.cos(2*math.pi*i/k)*e[q]+math.sin(2*math.pi*i/k)*f[q]) for q in range(3)) for p in (a,b) for i in range(k)]+[a,b]; t=[]
    for i in range(k): j=(i+1)%k; t+=[(i,j,k+j),(i,k+j,k+i),(2*k,j,i),(2*k+1,k+i,k+j)]
    return v,t
def join(ms):
    v=[];t=[]
    for a,b in ms: n=len(v); v+=a; t+=[tuple(i+n for i in q) for q in b]
    return v,t
def lattice(n,c,r):  # beams of cubes with diagonals, overlapping bodies
    ms=[]; p=lambda i,j,k:(i*c,j*c,k*c)
    for i in range(n+1):
        for j in range(n+1):
            for k in range(n+1):
                if i<n: ms.append(tube(p(i,j,k),p(i+1,j,k),r))
                if j<n: ms.append(tube(p(i,j,k),p(i,j+1,k),r))
                if k<n: ms.append(tube(p(i,j,k),p(i,j,k+1),r))
                if i<n and j<n and k<n: ms+=[tube(p(i,j,k),p(i+1,j+1,k+1),r),tube(p(i+1,j,k),p(i,j+1,k+1),r)]
    return join(ms)
def table(): return join([box(4,4,40,(28,28,0)),box(60,60,3,(0,0,39.5)),box(3,3,25,(5,5,42)),box(30,3,3,(5,5,66)),box(12,12,20,(40,40,42))])
M={}
def mesh(n):
    if n not in M:
        M[n]={'benchy':lambda:of3mf(P+'mybenchies.3mf',0,True),'ball':lambda:of3mf(P+'fl-hipoly.3mf',0,True),'bunny':lambda:of3mf('Stanford_Bunny.3mf',0),'ksr':lambda:of3mf('ksr_fdmtest_v4.3mf',0),'voron':lambda:of3mf('Voron_Design_Cube_v7.3mf',0),
          'string':lambda:of3mf('Orca_stringhell.3mf',0),'tol':lambda:stl('OrcaToleranceTest.stl'),'tower':lambda:stl('temperature_tower.stl'),'frog':lambda:obj('frog_legs.obj'),
          'cube0':lambda:of3mf('OrcaCube_v2.3mf',0),'cube1':lambda:of3mf('OrcaCube_v2.3mf',1),
          'plate':lambda:plate(16,6,2,12),'gear':lambda:gear(40,30,8,15),'helical':lambda:gear(32,24,6,30,.7,60),'lattice':lambda:lattice(5,10,.9),'table':table,'box':lambda:box(40,20,20),'boxb':lambda:box(40,20,20,(0,20,0)),'small':lambda:box(20,20,30)}[n]()
    return M[n]
# ---------- turning
def mul(a,b): return [[sum(a[i][k]*b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
def rot(x=0,y=0,z=0,s=1):
    x,y,z=[math.radians(q) for q in (x,y,z)]; c,S=math.cos,math.sin
    X=[[1,0,0],[0,c(x),-S(x)],[0,S(x),c(x)]];Y=[[c(y),0,S(y)],[0,1,0],[-S(y),0,c(y)]];Z=[[c(z),-S(z),0],[S(z),c(z),0],[0,0,1]]
    return [[q*s for q in r] for r in mul(Z,mul(Y,X))]
T=[]
def part(m,ext=1,sub='normal_part',cfg={},paint='',anchor=None): return dict(m=m,ext=ext,sub=sub,cfg=cfg,paint=paint,anchor=anchor)
def ob(m,ext=1,s=1,x=0,y=0,z=0,cfg={},paint='',anchor=None,parts=None,prof=None): return dict(parts=parts or [part(m,ext,paint=paint,anchor=anchor)],R=rot(x,y,z,s),cfg=cfg,prof=prof)
PC={1:'4',2:'8',3:'0C'}
def painted(kind,i,z,zz):  # attributes of a triangle; z = height 0..1
    a=''
    if kind=='stripes': a=' paint_color="%s"'%PC[1+int(z*12)%3]
    elif kind=='patches': a=' paint_color="%s"'%PC[1+(i//150)%3]
    elif kind=='split': a=' paint_color="%s"'%['4','8','0C','4 8 4 8 3'.replace(' ','')][(i//40)%4]
    elif kind=='supports': a=' paint_supports="4"' if (i//300)%3==0 else ' paint_supports="8"' if (i//300)%3==1 else ''
    elif kind=='seam': a=' paint_seam="4"' if (i//200)%5==0 else ''
    elif kind=='fuzzy': a=' paint_fuzzy_skin="4"' if (i//500)%2 else ''
    return a
def make(name,group,objs,cfg={},b=U1,bed=900,note=''):
    T.append(dict(name=name,group=group,note=note,cfg=cfg,objects=len(objs),triangles=sum(len(mesh(p['m'])[1]) for o in objs for p in o['parts'])))
    if ONLY and name not in ONLY: return
    k=dict(b['conf']); k.update({q:v for q,v in cfg.items()}); k['printable_area']=['0x0','%dx0'%bed,'%dx%d'%(bed,bed),'0x%d'%bed]; k['printable_height']='600'
    if 'wipe_tower_x' in k: k['wipe_tower_x']=['20']; k['wipe_tower_y']=[str(bed-80)]
    x=k.get('different_settings_to_system')
    if x: q=[w for w in x[0].split(';') if w]; x=list(x); x[0]=';'.join(q+[w for w in cfg if w not in q]); k['different_settings_to_system']=x
    files={};res=build=obx=inst=prof='';fx=[];px,py,row=20.,20.,0.
    for i,o in enumerate(objs):
        oid=i+1; R=o['R']; comp=pts=''; vs=[]
        for p in o['parts']:
            if p['sub']=='normal_part': vs+=mesh(p['m'])[0]
        w=[[sum(R[a][c]*v[c] for c in range(3)) for v in vs[::1 if len(vs)<200000 else 1]] for a in range(3)]; lo=[min(q) for q in w]; hi=[max(q) for q in w]
        if px+hi[0]-lo[0]>bed-20: px=20.; py+=row+12; row=0
        pos=(px-lo[0],py-lo[1],-lo[2]); px+=hi[0]-lo[0]+12; row=max(row,hi[1]-lo[1])
        for p in o['parts']:
            key=(p['m'],p['paint'])
            if key not in files: files[key]=1000+len(files)+1
            pid=files[key]; comp+='<component p:path="/3D/Objects/F_%d.model" objectid="%d" transform="1 0 0 0 1 0 0 0 1 0 0 0"/>'%(pid,pid)
            c=''.join('<metadata key="%s" value="%s"/>'%q for q in p['cfg'].items())+('<metadata key="gradient_anchors" value="4:%.9g,%.9g,%.9g"/>'%p['anchor'] if p['anchor'] else '')
            pts+='<part id="%d" subtype="%s"><metadata key="name" value="%s"/><metadata key="matrix" value="1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1"/><metadata key="extruder" value="%d"/>%s<mesh_stat edges_fixed="0" degenerate_facets="0" facets_removed="0" facets_reversed="0" backwards_edges="0"/></part>\n'%(pid,p['sub'],p['m'],p['ext'],c)
        res+='<object id="%d" p:UUID="%08x-61cb-4c03-9d28-80fed5dfa1dc" type="model"><components>%s</components></object>\n'%(oid,oid,comp)
        build+='<item objectid="%d" p:UUID="%08x-b1ec-4553-aec9-835e5b724bb4" transform="%s %.6f %.6f %.6f" printable="1"/>\n'%(oid,oid,' '.join('%.12g'%R[r][c] for c in range(3) for r in range(3)),*pos)
        obx+='<object id="%d"><metadata key="name" value="%s%d"/><metadata key="extruder" value="%d"/>%s%s</object>\n'%(oid,o['parts'][0]['m'],oid,o['parts'][0]['ext'],''.join('<metadata key="%s" value="%s"/>'%q for q in o['cfg'].items()),pts)
        inst+='<model_instance><metadata key="object_id" value="%d"/><metadata key="instance_id" value="0"/><metadata key="identify_id" value="%d"/></model_instance>\n'%(oid,2000+oid)
        if o['prof']:
            H=hi[2]-lo[2]; q=[0,.25,.25,.25]; z=.25
            while z<H: z=min(H,z+1.5); q+=[z,.19+.09*math.sin(z/3)]
            prof+='object_id=%d|%s\n'%(oid,';'.join('%f'%c for c in q))
    t=b['top']; t=t[:t.index('<resources>')]+'<resources>\n'+res+'</resources>\n<build p:UUID="2c7c17d8-22b5-4d84-8835-1976022ea369">\n'+build+'</build>\n</model>\n'
    s='<?xml version="1.0" encoding="UTF-8"?>\n<config>\n'+obx+'<plate><metadata key="plater_id" value="1"/><metadata key="plater_name" value=""/><metadata key="locked" value="false"/>\n'+inst+'</plate>\n</config>\n'
    with zipfile.ZipFile(P+name+'.3mf','w',zipfile.ZIP_DEFLATED,compresslevel=1) as z:
        z.writestr('[Content_Types].xml',b['ct']); z.writestr('_rels/.rels',b['rl']); z.writestr('3D/3dmodel.model',t); z.writestr('Metadata/project_settings.config',json.dumps(k,indent=1)); z.writestr('Metadata/model_settings.config',s)
        if prof: z.writestr('Metadata/layer_heights_profile.txt','layer_heights_profile_format_version=2\n'+prof)
        z.writestr('3D/_rels/3dmodel.model.rels','<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">\n'+''.join('<Relationship Target="/3D/Objects/F_%d.model" Id="rel-%d" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/>\n'%(f,f) for f in files.values())+'</Relationships>')
        for (m,pa),f in files.items():
            v,t=mesh(m); lo,hi=min(p[2] for p in v),max(p[2] for p in v); h=(hi-lo) or 1
            z.writestr('3D/Objects/F_%d.model'%f,'<?xml version="1.0" encoding="UTF-8"?>\n<model unit="millimeter" xml:lang="en-US" xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02" xmlns:p="http://schemas.microsoft.com/3dmanufacturing/production/2015/06" requiredextensions="p">\n<resources>\n<object id="%d" p:UUID="%08x-81cb-4c03-9d28-80fed5dfa1dc" type="model"><mesh><vertices>\n'%(f,f)+''.join('<vertex x="%.9g" y="%.9g" z="%.9g"/>\n'%p for p in v)+'</vertices><triangles>\n'+''.join('<triangle v1="%d" v2="%d" v3="%d"%s/>\n'%(*q,painted(pa,i,(v[q[0]][2]-lo)/h,h) if pa else '') for i,q in enumerate(t))+'</triangles></mesh></object>\n</resources>\n</model>\n')
ONLY=set(sys.argv[3].split()) if len(sys.argv)>3 else None
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'list.py')).read())
if not ONLY: json.dump(T,open(P+'tests.json','w'),indent=1)
print(len(T),'tests')
