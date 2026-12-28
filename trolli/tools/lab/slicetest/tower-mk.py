# Test projects for the prime tower (package tower). Run in slicetest/: python3 -I tower-mk.py
import zipfile,json,re,shutil
def copy(src,dst,extra):
    i=zipfile.ZipFile(src); o=zipfile.ZipFile("proj/%s.3mf"%dst,"w",zipfile.ZIP_DEFLATED)
    for n in i.namelist():
        d=i.read(n)
        if n=="Metadata/project_settings.config":
            c=json.loads(d); c.update(extra); s=c["different_settings_to_system"]; s[0]=";".join(sorted(set(filter(None,s[0].split(";")))|set(extra))); d=json.dumps(c,indent=1).encode()
        o.writestr(n,d)
    o.close()
def box(x0,y0,z0,x1,y1,z1):
    v=[(x,y,z) for z in(z0,z1) for y in(y0,y1) for x in(x0,x1)]
    return v,[(0,2,3),(0,3,1),(4,5,7),(4,7,6),(0,1,5),(0,5,4),(2,6,7),(2,7,3),(0,4,6),(0,6,2),(1,3,7),(1,7,5)]
src=zipfile.ZipFile("proj/f-one.3mf"); base=json.loads(src.read("Metadata/project_settings.config"))
def make(dst,objs,extra,profile=None):
    c=dict(base); c.update(extra); s=c["different_settings_to_system"]; s[0]=";".join(sorted(set(filter(None,s[0].split(";")))|set(extra)))
    res=items=ms="";n=0;prof=""
    for k,(name,x,y,parts) in enumerate(objs):
        comps=pt=""
        for (v,f),ext in parts:
            n+=1
            res+=f'<object id="{n}" type="model"><mesh><vertices>'+"".join(f'<vertex x="{a}" y="{b}" z="{d}"/>' for a,b,d in v)+'</vertices><triangles>'+"".join(f'<triangle v1="{t[0]}" v2="{t[1]}" v3="{t[2]}"/>' for t in f)+'</triangles></mesh></object>\n'
            comps+=f'<component objectid="{n}" transform="1 0 0 0 1 0 0 0 1 0 0 0"/>'
            pt+=f'<part id="{n}" subtype="normal_part"><metadata key="name" value="p{n}"/><metadata key="matrix" value="1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1"/><metadata key="extruder" value="{ext}"/>'+('<metadata key="gradient_anchors" value="4:0,0,1"/>' if ext==4 else "")+'</part>\n'
        n+=1
        res+=f'<object id="{n}" type="model"><components>{comps}</components></object>\n'
        items+=f'<item objectid="{n}" transform="1 0 0 0 1 0 0 0 1 {x} {y} 0" printable="1"/>\n'
        ms+=f'<object id="{n}"><metadata key="name" value="{name}"/><metadata key="extruder" value="{parts[0][1]}"/>{pt}</object>\n'
        if profile: prof+=f"object_id={k+1}|"+";".join(map(str,profile[k]))+"\n"
    o=zipfile.ZipFile("proj/%s.3mf"%dst,"w",zipfile.ZIP_DEFLATED)
    o.writestr("[Content_Types].xml",src.read("[Content_Types].xml"))
    o.writestr("_rels/.rels",'<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel-1" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
    head=re.match(r'.*?<resources>',src.read("3D/3dmodel.model").decode(),re.S).group(0)
    o.writestr("3D/3dmodel.model",head+"\n"+res+"</resources>\n<build>\n"+items+"</build>\n</model>\n")
    o.writestr("Metadata/project_settings.config",json.dumps(c,indent=1))
    o.writestr("Metadata/model_settings.config",'<?xml version="1.0" encoding="UTF-8"?>\n<config>\n'+ms+"</config>\n")
    if prof: o.writestr("Metadata/layer_heights_profile.txt",prof)
    o.close()
off={"raft_layers":"0","enable_support":"0"}
tall=[("gradient",60,60,[(box(0,0,0,15,15,5),4)]),
      ("tall",110,60,[(box(0,0,0,20,20,15),1),(box(0,0,15,20,20,17),2),(box(0,0,17,20,20,25),1)])]
make("tower-tall",tall,{**off,"wipe_tower_no_sparse_layers":"1"})
make("tower-tall0",tall,{**off,"wipe_tower_no_sparse_layers":"0"})
make("tower-tallcross",tall,{**off,"wipe_tower_no_sparse_layers":"1","wipe_tower_retract_on_crossing":"1"})
make("tower-var",[tall[1]],{**off,"wipe_tower_no_sparse_layers":"1"},[[0,.25,.25,.25,4,.2,8,.12,13,.12,16,.24,25,.24]])
make("tower-byobj",[("a",30,60,[(box(0,0,0,20,20,10),1)]),("b",180,60,[(box(0,0,0,20,20,10),2)]),("c",30,200,[(box(0,0,0,20,20,10),2)])],{**off,"enable_prime_tower":"0","print_sequence":"by object"})
copy("proj/base.3mf","tower-cat",{"filament_adhesiveness_category":["100","100","200"]})
copy("proj/base.3mf","tower-cross",{"wipe_tower_retract_on_crossing":"1"})
copy("proj/f-one.3mf","tower-onecat",{"filament_adhesiveness_category":["100","200","100"]})
shutil.copyfile("plan-tower/pt-raft20.3mf","proj/tower-raft20.3mf")
shutil.copyfile("cmp/proj/b1mixz.3mf","proj/tower-b1mixz.3mf")
