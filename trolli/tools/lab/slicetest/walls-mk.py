# test projects of the package "walls"
import zipfile,json,re,sys
def variant(src,dst,extra):
    a=zipfile.ZipFile("proj/%s.3mf"%src); o=zipfile.ZipFile("proj/%s.3mf"%dst,"w",zipfile.ZIP_DEFLATED)
    for i in a.infolist():
        d=a.read(i.filename)
        if i.filename=="Metadata/project_settings.config":
            c=json.loads(d); c.update(extra); s=c.get("different_settings_to_system")
            if s: s[0]=";".join(sorted(set(filter(None,s[0].split(";")))|set(extra)))
            d=json.dumps(c,indent=1)
        o.writestr(i,d)
    o.close()
R={"retract_after_outer_wall":"1"}; S={"small_support_perimeter_threshold":["2"],"small_support_perimeter_speed":["50%"]}
T={"top_surface_expansion":"5"}; H={"seam_embedded_headroom":"10"}
for s in("x-plain","mybenchies","x-lying","base"): variant(s,"walls-r-"+s,R)
variant("k-benchy","walls-s-k-benchy",S)
variant("x-stripes","walls-all-x-stripes",{**R,**T,**H}); variant("mybenchies","walls-all-mybenchies",{**R,**T,**H})
variant("k-own","walls-all-k-own",{**R,**T,**H})
# new models
src=zipfile.ZipFile("proj/x-plain.3mf"); base=json.loads(src.read("Metadata/project_settings.config"))
def box(x0,y0,z0,x1,y1,z1):
    v=[(x,y,z) for z in(z0,z1) for y in(y0,y1) for x in(x0,x1)]
    return v,[(0,2,3),(0,3,1),(4,5,7),(4,7,6),(0,1,5),(0,5,4),(2,6,7),(2,7,3),(0,4,6),(0,6,2),(1,3,7),(1,7,5)]
def project(dst,parts,extra):
    c=dict(base); c.update(extra); s=c["different_settings_to_system"]; s[0]=";".join(sorted(set(filter(None,s[0].split(";")))|set(extra)))
    res=comps=pt="";n=0
    for (v,f),ext in parts:
        n+=1
        res+=f'<object id="{n}" type="model"><mesh><vertices>'+"".join(f'<vertex x="{a}" y="{b}" z="{d}"/>' for a,b,d in v)+'</vertices><triangles>'+"".join(f'<triangle v1="{t[0]}" v2="{t[1]}" v3="{t[2]}"/>' for t in f)+'</triangles></mesh></object>\n'
        comps+=f'<component objectid="{n}" transform="1 0 0 0 1 0 0 0 1 0 0 0"/>'
        pt+=f'<part id="{n}" subtype="normal_part"><metadata key="name" value="p{n}"/><metadata key="matrix" value="1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1"/><metadata key="extruder" value="{ext}"/></part>\n'
    n+=1; res+=f'<object id="{n}" type="model"><components>{comps}</components></object>\n'
    o=zipfile.ZipFile("proj/%s.3mf"%dst,"w",zipfile.ZIP_DEFLATED)
    o.writestr("[Content_Types].xml",src.read("[Content_Types].xml"))
    o.writestr("_rels/.rels",'<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel-1" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
    head=re.match(r'.*?<resources>',src.read("3D/3dmodel.model").decode(),re.S).group(0)
    o.writestr("3D/3dmodel.model",head+"\n"+res+f'</resources>\n<build>\n<item objectid="{n}" transform="1 0 0 0 1 0 0 0 1 100 100 0" printable="1"/>\n</build>\n</model>\n')
    o.writestr("Metadata/project_settings.config",json.dumps(c,indent=1))
    o.writestr("Metadata/model_settings.config",f'<?xml version="1.0" encoding="UTF-8"?>\n<config>\n<object id="{n}"><metadata key="name" value="{dst}"/><metadata key="extruder" value="1"/>{pt}</object>\n</config>\n'); o.close()
# plate with a knob and three bars like letters
plate=[(box(0,0,0,60,40,3),1),(box(8,15,3,18,25,6),1)]+[(box(30+7*i,12,3,33+7*i,28,4),1) for i in range(3)]
for n,e in(("0",{}),("5",T),("5i",{**T,"top_surface_expansion_direction":"inward"}),("5m",{**T,"top_surface_expansion_margin":"1"})): project("walls-knob"+n,plate,e)
two=[(box(0,0,0,20,20,10),1),(box(20,0,0,40,20,10),2)]
for n,e in(("0",{}),("10",H),("10cw",{**H,"wall_direction":"cw"})): project("walls-two"+n,two,e)
print({k:base.get(k) for k in("wall_loops","only_one_wall_top","wall_generator","layer_height","seam_position","retraction_minimum_travel","filament_colour","wall_direction","enable_prime_tower")})
