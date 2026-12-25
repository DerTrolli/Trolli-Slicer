# test projects for the comparison with the original; run in slicetest/cmp, reads ../proj, writes proj/
import zipfile,json,re,os
os.makedirs("proj",exist_ok=True)
S="../proj/"
def cfgpatch(d,extra):
    c=json.loads(d); c.update(extra); s=c["different_settings_to_system"]; s[0]=";".join(sorted(set(filter(None,s[0].split(";")))|set(extra))); return json.dumps(c,indent=1).encode()
def variant(src,dst,extra={},only=None,ext=None,paint=None):
    i=zipfile.ZipFile(S+src+".3mf"); o=zipfile.ZipFile("proj/%s.3mf"%dst,"w",zipfile.ZIP_DEFLATED)
    ids=re.findall(r'<item objectid="(\d+)"',i.read("3D/3dmodel.model").decode()); drop=[] if only is None else [x for k,x in enumerate(ids) if k not in only]
    for n in i.namelist():
        d=i.read(n)
        if n=="Metadata/project_settings.config": d=cfgpatch(d,extra)
        elif n=="3D/3dmodel.model":
            t=d.decode()
            for x in drop:
                t=re.sub(r'\s*<item objectid="%s"[^>]*/>'%x,'',t); t=re.sub(r'\s*<object id="%s".*?</object>'%x,'',t,flags=re.S)
            d=t.encode()
        elif n=="Metadata/model_settings.config":
            t=d.decode()
            for x in drop:
                t=re.sub(r'\s*<object id="%s">.*?</object>'%x,'',t,flags=re.S)
                t=re.sub(r'\s*<model_instance>\s*<metadata key="object_id" value="%s"/>.*?</model_instance>'%x,'',t,flags=re.S)
                t=re.sub(r'\s*<assemble_item object_id="%s"[^>]*/>'%x,'',t)
            if ext:
                keep=[x for x in ids if x not in drop]
                for k,x in enumerate(keep):
                    t=re.sub(r'(<object id="%s">.*?key="extruder" value=")\d+"'%x,lambda m:m[1]+str(ext[k%len(ext)])+'"',t,count=1,flags=re.S)
            t=re.sub(r'\s*<metadata key="gradient_anchors"[^>]*/>','',t)
            d=t.encode()
        elif src=="base" and n.startswith("3D/Objects/"):
            t=re.sub(r' paint_color="[^"]*"','',d.decode()); k=[0]
            def f(m):
                p=(paint or {}).get(k[0]); k[0]+=1
                return m[0] if not p else m[0].replace("/>",' paint_color="%s"/>'%p)
            d=re.sub(r'<triangle [^>]*/>',f,t).encode()
        o.writestr(n,d)
    o.close()
def box(x0,y0,z0,x1,y1,z1):
    v=[(x,y,z) for z in(z0,z1) for y in(y0,y1) for x in(x0,x1)]
    f=[(0,2,3),(0,3,1),(4,5,7),(4,7,6),(0,1,5),(0,5,4),(2,6,7),(2,7,3),(0,4,6),(0,6,2),(1,3,7),(1,7,5)]
    return v,f
def join(*ms):
    V=[];F=[]
    for v,f in ms: k=len(V); V+=v; F+=[tuple(a+k for a in t) for t in f]
    return V,F
def tee():
    v=[(x,y,z) for z in(0,10) for y in(10,20) for x in(10,20)]+[(x,y,z) for z in(10,16) for y in(0,30) for x in(0,30)]
    f=[(0,2,3),(0,3,1),(0,1,5),(0,5,4),(2,6,7),(2,7,3),(0,4,6),(0,6,2),(1,3,7),(1,7,5)]
    q=lambda a,b,c,d:[(a,b,c),(a,c,d)]
    f+=q(8,4,5,9)+q(9,5,7,11)+q(11,7,6,10)+q(10,6,4,8)+q(12,13,15,14)+q(8,9,13,12)+q(9,11,15,13)+q(11,10,14,15)+q(10,8,12,14)
    return v,f
islands=join(box(0,0,0,46,46,1),*[box(2+8*i,2+8*j,0.8,2+8*i+(3 if (i+j)%2 else 2),2+8*j+3,12) for i in range(6) for j in range(6)])
table=join(box(0,0,0,8,20,8),box(42,0,0,50,20,8),box(0,0,7.8,50,20,12))
def scene(dst,objs,extra,src="x-plain"):
    z=zipfile.ZipFile(S+src+".3mf"); o=zipfile.ZipFile("proj/%s.3mf"%dst,"w",zipfile.ZIP_DEFLATED); res=items=ms="";n=0
    for name,x,y,ext,(v,f) in objs:
        n+=1
        res+=f'<object id="{n}" type="model"><mesh><vertices>'+"".join(f'<vertex x="{a}" y="{b}" z="{d}"/>' for a,b,d in v)+'</vertices><triangles>'+"".join(f'<triangle v1="{t[0]}" v2="{t[1]}" v3="{t[2]}"/>' for t in f)+'</triangles></mesh></object>\n'
        p=n; n+=1
        res+=f'<object id="{n}" type="model"><components><component objectid="{p}" transform="1 0 0 0 1 0 0 0 1 0 0 0"/></components></object>\n'
        items+=f'<item objectid="{n}" transform="1 0 0 0 1 0 0 0 1 {x} {y} 0" printable="1"/>\n'
        ms+=f'<object id="{n}"><metadata key="name" value="{name}"/><metadata key="extruder" value="{ext}"/><part id="{p}" subtype="normal_part"><metadata key="name" value="p"/><metadata key="matrix" value="1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1"/></part></object>\n'
    o.writestr("[Content_Types].xml",z.read("[Content_Types].xml"))
    o.writestr("_rels/.rels",'<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel-1" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
    head=re.match(r'.*?<resources>',z.read("3D/3dmodel.model").decode(),re.S).group(0)
    o.writestr("3D/3dmodel.model",head+"\n"+res+"</resources>\n<build>\n"+items+"</build>\n</model>\n")
    o.writestr("Metadata/project_settings.config",cfgpatch(z.read("Metadata/project_settings.config"),extra))
    o.writestr("Metadata/model_settings.config",'<?xml version="1.0" encoding="UTF-8"?>\n<config>\n'+ms+"</config>\n"); o.close()
variant("x-plain","b1",only=[0]); variant("x-plain","b1c",{"wall_generator":"classic"},only=[0])
variant("x-plain","b1curl",{"slowdown_for_curled_perimeters":["1"]},only=[0])
variant("x-plain","b1t",{"enable_support":"1"},only=[0]); variant("x-plain","b1r",{"enable_support":"1","raft_layers":"3"},only=[0])
variant("x-plain","x4"); variant("x-plain","x4w2",ext=[1,2,1,2]); 
variant("base","c6",ext=[1]); variant("base","c6w3",ext=[1,2,3]); variant("base","c6mix",ext=[7])
variant("base","c2paint",only=[0,1],ext=[1],paint={0:"8",1:"8",4:"8",5:"8",8:"0C",9:"0C"})
variant("base","c2skirt",{"skirt_loops":"2","skirt_type":"combined"},only=[0,1],ext=[1,2])
variant("base","c2skirtobj",{"skirt_loops":"2","skirt_type":"perobject"},only=[0,1],ext=[1,2])

scene("isl",[("a",60,60,1,islands),("b",120,60,1,islands)],{"wall_generator":"classic"})
scene("islw2",[("a",60,60,1,islands),("b",120,60,2,islands)],{"wall_generator":"classic"})
scene("brg",[("t",60,60,1,table),("u",130,60,1,table)],{"wall_generator":"classic"})
scene("tee",[("t",60,60,1,tee()),("u",110,60,1,tee())],{"enable_support":"1","wall_generator":"classic"})
scene("teei",[("t",60,60,1,tee()),("u",110,60,1,tee())],{"enable_support":"1","support_interface_filament":"2","wall_generator":"classic"})

cube=box(0,0,0,20,20,20)
scene("c2byobj",[("t",40,60,1,cube),("u",200,60,2,cube)],{"print_sequence":"by object","enable_prime_tower":"0","wall_generator":"classic"})
scene("c4far",[("t",40,40,1,cube),("u",200,40,1,cube),("v",40,180,2,cube),("w",200,180,2,cube)],{"wall_generator":"classic"})
