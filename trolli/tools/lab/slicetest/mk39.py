# Hard cases for the closed body: a ceiling on a stem, a cube with a denser half, a cube where only a modifier has a body, a cube with one painted face
import zipfile,json,re
src=zipfile.ZipFile("proj/k-benchyp.3mf"); base=json.loads(src.read("Metadata/project_settings.config"))
def box(x0,y0,z0,x1,y1,z1,paint=None):
    v=[(x,y,z) for z in(z0,z1) for y in(y0,y1) for x in(x0,x1)]
    f=[(0,2,3),(0,3,1),(4,5,7),(4,7,6),(0,1,5),(0,5,4),(2,6,7),(2,7,3),(0,4,6),(0,6,2),(1,3,7),(1,7,5)]
    return v,[(t,paint if i in(4,5) else None) for i,t in enumerate(f)]
def tee():
    # one closed surface: stem 10x10x10 under a cap 30x30x6
    v=[(x,y,z) for z in(0,10) for y in(10,20) for x in(10,20)]+[(x,y,z) for z in(10,16) for y in(0,30) for x in(0,30)]
    f=[(0,2,3),(0,3,1),(0,1,5),(0,5,4),(2,6,7),(2,7,3),(0,4,6),(0,6,2),(1,3,7),(1,7,5)]
    q=lambda a,b,c,d:[(a,b,c),(a,c,d)]
    # underside of the cap around the stem, facing down
    f+=q(8,4,5,9)+q(9,5,7,11)+q(11,7,6,10)+q(10,6,4,8)
    f+=q(12,13,15,14)+q(8,9,13,12)+q(9,11,15,13)+q(11,10,14,15)+q(10,8,12,14)
    return v,[(t,None) for t in f]
def check(m):
    from collections import Counter
    c=Counter(e for t,_ in m[1] for e in((t[0],t[1]),(t[1],t[2]),(t[2],t[0])))
    assert all(n==1 and c[(b,a)]==1 for (a,b),n in c.items()),"not closed"
    vol=0
    for t,_ in m[1]:
        a,b,d=(m[0][i] for i in t); vol+=a[0]*(b[1]*d[2]-b[2]*d[1])-a[1]*(b[0]*d[2]-b[2]*d[0])+a[2]*(b[0]*d[1]-b[1]*d[0])
    return vol/6
print("volumes",check(tee()),check(box(0,0,0,20,20,20)))
# name, x, y, object settings, parts (mesh, subtype, settings)
objs=[("tee",60,60,{},[(tee(),"normal_part",{})]),
 ("denser half",110,60,{},[(box(0,0,0,20,20,20),"normal_part",{}),(box(10,-2,-2,22,22,22),"modifier_part",{"sparse_infill_density":"40%","sparse_infill_pattern":"grid"})]),
 ("only modifier",60,110,{"color_core":"0"},[(box(0,0,0,20,20,20),"normal_part",{}),(box(8,-2,-2,22,22,22),"modifier_part",{"color_core":"1"})]),
 ("painted face",110,110,{},[(box(0,0,0,20,20,20,"0C"),"normal_part",{})])]
def make(dst,extra):
    c=dict(base); c.update({k:str(v) for k,v in extra.items()}); s=c["different_settings_to_system"]; s[0]=";".join(sorted(set(filter(None,s[0].split(";")))|set(extra)))
    res="";items="";ms="";n=0
    for name,x,y,oset,parts in objs:
        comps="";pt=""
        for (v,f),sub,ps in parts:
            n+=1
            res+=f'<object id="{n}" type="model"><mesh><vertices>'+"".join(f'<vertex x="{a}" y="{b}" z="{d}"/>' for a,b,d in v)+'</vertices><triangles>'+"".join(f'<triangle v1="{t[0]}" v2="{t[1]}" v3="{t[2]}"'+(f' paint_color="{p}"' if p else "")+'/>' for t,p in f)+'</triangles></mesh></object>\n'
            comps+=f'<component objectid="{n}" transform="1 0 0 0 1 0 0 0 1 0 0 0"/>'
            pt+=f'<part id="{n}" subtype="{sub}"><metadata key="name" value="{sub}"/><metadata key="matrix" value="1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1"/>'+"".join(f'<metadata key="{k}" value="{w}"/>' for k,w in ps.items())+'</part>\n'
        n+=1
        res+=f'<object id="{n}" type="model"><components>{comps}</components></object>\n'
        items+=f'<item objectid="{n}" transform="1 0 0 0 1 0 0 0 1 {x} {y} 0" printable="1"/>\n'
        ms+=f'<object id="{n}"><metadata key="name" value="{name}"/><metadata key="extruder" value="1"/>'+"".join(f'<metadata key="{k}" value="{w}"/>' for k,w in oset.items())+pt+'</object>\n'
    o=zipfile.ZipFile("proj/%s.3mf"%dst,"w",zipfile.ZIP_DEFLATED)
    o.writestr("[Content_Types].xml",src.read("[Content_Types].xml"))
    o.writestr("_rels/.rels",'<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel-1" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
    head=re.match(r'.*?<resources>',src.read("3D/3dmodel.model").decode(),re.S).group(0)
    o.writestr("3D/3dmodel.model",head+"\n"+res+"</resources>\n<build>\n"+items+"</build>\n</model>\n")
    o.writestr("Metadata/project_settings.config",json.dumps(c,indent=1))
    o.writestr("Metadata/model_settings.config",'<?xml version="1.0" encoding="UTF-8"?>\n<config>\n'+ms+"</config>\n"); o.close()
on={"color_core":1,"color_core_filament":2,"wall_filament":1,"sparse_infill_filament":1,"solid_infill_filament":1}
make("h-off",{**on,"color_core":0,"wall_generator":"classic"})
make("h-1wall",{**on,"wall_generator":"classic","wall_loops":1})
make("h-3wall",{**on,"wall_generator":"classic","wall_loops":3})
make("h-arachne",{**on,"wall_generator":"arachne"})
make("h-solid",{**on,"wall_generator":"classic","sparse_infill_density":"100%"})
print({k:base.get(k) for k in("wipe_tower_x","wipe_tower_y","prime_tower_width","enable_prime_tower","wall_loops","sparse_infill_density","only_one_wall_top","wall_generator","layer_height")}, len(base["filament_colour"]))
