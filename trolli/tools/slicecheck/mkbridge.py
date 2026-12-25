# mkbridge.py: makes the test projects bridge-win-*: a bar of 60x4x14 mm with windows of 5, 10 and 20 mm, gradients along x, y, z and tilted.
# Run it in the slicetest folder, it takes the settings of proj/mybenchies.3mf. Check the results with aircut.py.
import zipfile,json,re
src=zipfile.ZipFile("proj/mybenchies.3mf"); base=json.loads(src.read("Metadata/project_settings.config"))
X=[0,6,11,17,27,33,53,60]; Z=[0,3,9,14]; W=4.
def bar():
    solid=lambda i,k:0<=i<len(X)-1 and 0<=k<len(Z)-1 and not(k==1 and i in(1,3,5))
    vid={};v=[];f=[]
    def p(i,j,k):
        if(i,j,k) not in vid: vid[i,j,k]=len(v); v.append((X[i]-30.,j*W-W/2,float(Z[k])))
        return vid[i,j,k]
    def q(a,b,c,d): f.extend([(a,b,c),(a,c,d)])
    for i in range(len(X)-1):
        for k in range(len(Z)-1):
            if not solid(i,k): continue
            q(p(i,0,k),p(i+1,0,k),p(i+1,0,k+1),p(i,0,k+1)); q(p(i,1,k),p(i,1,k+1),p(i+1,1,k+1),p(i+1,1,k))
            if not solid(i-1,k): q(p(i,0,k),p(i,0,k+1),p(i,1,k+1),p(i,1,k))
            if not solid(i+1,k): q(p(i+1,0,k),p(i+1,1,k),p(i+1,1,k+1),p(i+1,0,k+1))
            if not solid(i,k-1): q(p(i,0,k),p(i,1,k),p(i+1,1,k),p(i+1,0,k))
            if not solid(i,k+1): q(p(i,0,k+1),p(i+1,0,k+1),p(i+1,1,k+1),p(i,1,k+1))
    from collections import Counter
    c=Counter(e for t in f for e in((t[0],t[1]),(t[1],t[2]),(t[2],t[0]))); assert all(n==1 and c[(b,a)]==1 for (a,b),n in c.items())
    vol=sum(v[a][0]*(v[b][1]*v[c][2]-v[b][2]*v[c][1])-v[a][1]*(v[b][0]*v[c][2]-v[b][2]*v[c][0])+v[a][2]*(v[b][0]*v[c][1]-v[b][1]*v[c][0]) for a,b,c in f)/6; print("volume",vol,"expected",60*4*14-35*6*4)
    return v,f
M=bar()
R="0.819152 0.573576 0 -0.573576 0.819152 0 0 0 1" # turned by 35 degrees
I="1 0 0 0 1 0 0 0 1"
objs=[("grad x",(1,0,0),I,60,60),("grad y",(0,1,0),I,60,75),("grad z",(0,0,1),I,60,90),("grad tilted",(.7071,0,.7071),I,60,105),("grad x turned",(1,0,0),R,60,140),("grad flat tilt",(.3,.1,.95),I,60,180)]
def make(dst,extra,mix=None):
    c=dict(base); c.update({k:v for k,v in extra.items()}); s=c["different_settings_to_system"]; s[0]=";".join(sorted(set(filter(None,s[0].split(";")))|set(extra)))
    if mix: c["mixed_filament_definitions"]=mix
    res=items=ms="";n=0; v,f=M
    for name,d,rot,x,y in objs:
        n+=1
        res+=f'<object id="{n}" type="model"><mesh><vertices>'+"".join(f'<vertex x="{a}" y="{b}" z="{e}"/>' for a,b,e in v)+'</vertices><triangles>'+"".join(f'<triangle v1="{a}" v2="{b}" v3="{e}"/>' for a,b,e in f)+'</triangles></mesh></object>\n'
        n+=1
        res+=f'<object id="{n}" type="model"><components><component objectid="{n-1}" transform="1 0 0 0 1 0 0 0 1 0 0 0"/></components></object>\n'
        items+=f'<item objectid="{n}" transform="{rot} {x} {y} 0" printable="1"/>\n'
        ms+=f'<object id="{n}"><metadata key="name" value="{name}"/><metadata key="extruder" value="4"/><part id="{n-1}" subtype="normal_part"><metadata key="name" value="{name}"/><metadata key="matrix" value="1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1"/><metadata key="gradient_anchors" value="4:{d[0]},{d[1]},{d[2]}"/></part></object>\n'
    o=zipfile.ZipFile("proj/%s.3mf"%dst,"w",zipfile.ZIP_DEFLATED)
    o.writestr("[Content_Types].xml",src.read("[Content_Types].xml"))
    o.writestr("_rels/.rels",'<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel-1" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
    head=re.match(r'.*?<resources>',src.read("3D/3dmodel.model").decode(),re.S).group(0)
    o.writestr("3D/3dmodel.model",head+"\n"+res+"</resources>\n<build>\n"+items+"</build>\n</model>\n")
    o.writestr("Metadata/project_settings.config",json.dumps(c,indent=1))
    o.writestr("Metadata/model_settings.config",'<?xml version="1.0" encoding="UTF-8"?>\n<config>\n'+ms+"</config>\n"); o.close()
once=base["mixed_filament_definitions"].replace(",q1/25.000","")
make("bridge-win-c",{"wall_generator":"classic"})
make("bridge-win-a",{"wall_generator":"arachne"})
make("bridge-win-c3",{"wall_generator":"classic","wall_loops":"3","layer_height":"0.16"},once)
make("bridge-win-core",{"wall_generator":"arachne","color_core":"1"})
make("bridge-win-thick",{"wall_generator":"classic","thick_bridges":"1"})
# the owner's four Benchies with the other wall generator
i=src; o=zipfile.ZipFile("proj/bridge-mybenchies-c.3mf","w",zipfile.ZIP_DEFLATED)
for n in i.infolist():
    b=i.read(n.filename)
    if n.filename=="Metadata/project_settings.config": c=dict(base); c["wall_generator"]="classic"; b=json.dumps(c,indent=1).encode()
    o.writestr(n.filename,b)
o.close()
print(base["wipe_tower_x"],base["wipe_tower_y"],base["filament_colour"],base["enable_prime_tower"],once)
