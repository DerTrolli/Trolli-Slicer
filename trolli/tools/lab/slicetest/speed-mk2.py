import zipfile,json,re
src=zipfile.ZipFile("proj/base.3mf"); base=json.loads(src.read("Metadata/project_settings.config"))
d=base["mixed_filament_definitions"].split(";"); d[3]="1,2,1,1,50,0,g,w,m0,z0,xa0,xb0,d0,o0,u4,cm4"; base["mixed_filament_definitions"]=";".join(d)
v=[(x,y,z) for z in(0,16) for y in(0,16) for x in(0,16)]
f=[(0,2,3),(0,3,1),(4,5,7),(4,7,6),(0,1,5),(0,5,4),(2,6,7),(2,7,3),(0,4,6),(0,6,2),(1,3,7),(1,7,5)]
def make(dst,cfg,objs,shared,oset={}):
    c=dict(base); c.update(cfg); s=c["different_settings_to_system"]; s[0]=";".join(sorted(set(filter(None,s[0].split(";")))|set(cfg)))
    res="";items="";ms="";n=0;first=0
    for name,x,y,ext,anchor in objs:
        n+=1; first=first or n; part=n
        res+=f'<object id="{n}" type="model"><mesh><vertices>'+"".join(f'<vertex x="{a}" y="{b}" z="{d}"/>' for a,b,d in v)+"</vertices><triangles>"+"".join(f'<triangle v1="{t[0]}" v2="{t[1]}" v3="{t[2]}"/>' for t in f)+"</triangles></mesh></object>\n"
        n+=1
        res+=f'<object id="{n}" type="model"><components><component objectid="{part}" transform="1 0 0 0 1 0 0 0 1 0 0 0"/></components></object>\n'
        items+=f'<item objectid="{n}" transform="1 0 0 0 1 0 0 0 1 {x} {y} 0" printable="1"/>\n'
        sh=f'<metadata key="mesh_shared" value="{first}"/>' if shared and part!=first else ""
        an=f'<metadata key="gradient_anchors" value="{anchor}"/>' if anchor else ""
        ms+=f'<object id="{n}"><metadata key="name" value="{name}"/><metadata key="extruder" value="{ext}"/>'+"".join(f'<metadata key="{k}" value="{w}"/>' for k,w in oset.items())+f'<part id="{part}" subtype="normal_part"><metadata key="name" value="c"/><metadata key="matrix" value="1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1"/>{sh}{an}</part></object>\n'
    o=zipfile.ZipFile("proj/%s.3mf"%dst,"w",zipfile.ZIP_DEFLATED)
    o.writestr("[Content_Types].xml",src.read("[Content_Types].xml"))
    o.writestr("_rels/.rels",'<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel-1" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
    head=re.match(r".*?<resources>",src.read("3D/3dmodel.model").decode(),re.S).group(0)
    o.writestr("3D/3dmodel.model",head+"\n"+res+"</resources>\n<build>\n"+items+"</build>\n</model>\n")
    o.writestr("Metadata/project_settings.config",json.dumps(c,indent=1))
    o.writestr("Metadata/model_settings.config",'<?xml version="1.0" encoding="UTF-8"?>\n<config>\n'+ms+"</config>\n"); o.close()
A=("one",70,110,7,""); B=("two",110,110,7,"")
make("speed-mixcopies",{},[A,B],True)
make("speed-mixinfill",{},[A],False,{"sparse_infill_filament":"3"})
make("speed-mixinfill-same",{},[A],False)
G=("grad",150,110,27,"27:0.5,0,0.866"); H=("grad2",70,150,27,"")
on={"gradient_fewer_tool_changes":"1"}
make("speed-gradmix-off",{},[A,G,H],False); make("speed-gradmix",on,[A,G,H],False)

T=("t1",50,50,27,"27:0.5,0,0.866"); U=("t2",200,200,27,"27:0.5,0,0.866")
make("speed-byobj2-off",{"print_sequence":"by object","enable_prime_tower":"0"},[T,U],False); make("speed-byobj2",{**on,"print_sequence":"by object","enable_prime_tower":"0"},[T,U],False)
