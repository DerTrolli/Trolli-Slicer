import zipfile,re,math
P='proj/'
def edit(src,dst,model=None,conf=None):
    a=zipfile.ZipFile(P+src+'.3mf'); b=zipfile.ZipFile(P+dst+'.3mf','w',zipfile.ZIP_DEFLATED,compresslevel=4)
    for i in a.infolist():
        d=a.read(i.filename)
        if model and i.filename=='3D/3dmodel.model': d=model(d.decode()).encode()
        if conf and i.filename=='Metadata/project_settings.config': d=conf(d.decode()).encode()
        b.writestr(i.filename,d)
    b.close(); print(dst,'ok')
S=2.5
def big_u1(m): return re.sub(r'(<item objectid="2"[^>]*transform=")[^"]*"',r'\g<1>-%g 0 0 0 -%g 0 0 0 %g 135 135 %g"'%(S,S,S,24*S),m)



# detailed model: bumpy ball, about 2 million triangles
N=1000; M=1000; R=30
def pt(i,j):
    a=math.pi*i/N; b=2*math.pi*(j%M)/M; r=R+0.6*math.sin(40*a)*math.sin(40*b)+0.25*math.sin(171*a+3)*math.cos(133*b)
    return r*math.sin(a)*math.cos(b),r*math.sin(a)*math.sin(b),R+1.0-r*math.cos(a)
v=[pt(0,0)]+[pt(i,j) for i in range(1,N) for j in range(M)]+[pt(N,0)]
ix=lambda i,j: 0 if i==0 else (len(v)-1 if i==N else 1+(i-1)*M+j%M)
t=[]
for i in range(N):
    for j in range(M):
        a,b,c,d=ix(i,j),ix(i+1,j),ix(i+1,j+1),ix(i,j+1)
        if i<N-1: t.append((a,b,c))
        if i>0: t.append((a,c,d))
vs=''.join('<vertex x="%.4f" y="%.4f" z="%.4f"/>\n'%p for p in v); ts=''.join('<triangle v1="%d" v2="%d" v3="%d"/>\n'%p for p in t); print(len(t),'triangles')
def hip(m):
    a=m.index('<vertices>'); b=m.index('</triangles>'); return m[:a]+'<vertices>\n'+vs+'</vertices>\n<triangles>\n'+ts+m[b:]
edit('vy-benchy','fl-hipoly',hip)
