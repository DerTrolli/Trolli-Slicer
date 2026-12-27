# mkmany.py: plates with 1, 10, 100 Benchies on a huge bed. s = one color, g = one gradient (all equal), m = all different, d = one color, every Benchy its own file
import zipfile,re,json,math,sys
P=sys.argv[1]+'/'; a=zipfile.ZipFile(P+'mybenchies.3mf'); R=lambda n:a.read(n).decode()
mesh=R('3D/Objects/3DBenchy.stl_1.model'); plain=re.sub(r' paint_color="[^"]*"','',mesh)
print('painted triangles',len(re.findall('paint_color',mesh)),'of',mesh.count('<triangle '),set(re.findall(r'paint_color="([^"]*)"',mesh[:3000000])))
print('object ids in mesh files',re.findall(r'<object id="(\d+)"',mesh))
top=R('3D/3dmodel.model'); conf=json.loads(R('Metadata/project_settings.config')); sett=R('Metadata/model_settings.config')
print({k:conf[k] for k in ('printable_area','wipe_tower_x','wipe_tower_y','enable_prime_tower','brim_type','skirt_loops','enable_support') if k in conf}, [k for k in conf if 'area' in k])
print(sett[sett.index('</object>',sett.rindex('<object')):][:1500])
def make(name,objs):
    n=len(objs); c=math.ceil(math.sqrt(n*40/65)) or 1; c=max(1,c); B=900
    k=dict(conf); k['printable_area']=['0x0','%dx0'%B,'%dx%d'%(B,B),'0x%d'%B]; k['wipe_tower_x']=['20']; k['wipe_tower_y']=['820']
    for q in ('bed_exclude_area','extruder_printable_area'):
        if q in k: k[q]=[]
    files={}; res='';build='';ob='';inst='';asm='';rel=''
    for i,(kind,ext,anchor,own) in enumerate(objs):
        key=(kind,own)
        if key not in files: files[key]=len(files)+1
        f=files[key]; mid=1000+f; oid=i+1
        res+='<object id="%d" p:UUID="%08x-61cb-4c03-9d28-80fed5dfa1dc" type="model"><components><component p:path="/3D/Objects/B_%d.model" objectid="%d" p:UUID="%04x0000-b206-40ff-9872-83e8017abed1" transform="1 0 0 0 1 0 0 0 1 0 0 0"/></components></object>\n'%(oid,oid,f,mid,oid)
        build+='<item objectid="%d" p:UUID="%08x-b1ec-4553-aec9-835e5b724bb4" transform="-1 0 0 0 -1 0 0 0 1 %g %g 24" printable="1"/>\n'%(oid,oid,45+65*(i%c),30+38*(i//c))
        g='<metadata key="gradient_anchors" value="4:%.9g,%.9g,%.9g"/>'%anchor if anchor else ''
        ob+='<object id="%d"><metadata key="name" value="B%d"/><metadata key="extruder" value="%d"/><part id="%d" subtype="normal_part"><metadata key="name" value="B%d"/><metadata key="matrix" value="1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1"/>%s<mesh_stat edges_fixed="0" degenerate_facets="0" facets_removed="0" facets_reversed="0" backwards_edges="0"/></part></object>\n'%(oid,oid,ext,mid,oid,g)
        inst+='<model_instance><metadata key="object_id" value="%d"/><metadata key="instance_id" value="0"/><metadata key="identify_id" value="%d"/></model_instance>\n'%(oid,2000+oid)
    t=top[:top.index('<resources>')]+'<resources>\n'+res+'</resources>\n<build p:UUID="2c7c17d8-22b5-4d84-8835-1976022ea369">\n'+build+'</build>\n</model>\n'
    s='<?xml version="1.0" encoding="UTF-8"?>\n<config>\n'+ob+'<plate><metadata key="plater_id" value="1"/><metadata key="plater_name" value=""/><metadata key="locked" value="false"/>\n'+inst+'</plate>\n</config>\n'
    with zipfile.ZipFile(P+name+'.3mf','w',zipfile.ZIP_DEFLATED,compresslevel=1) as z:
        for q in ('[Content_Types].xml','_rels/.rels'): z.writestr(q,R(q))
        z.writestr('3D/3dmodel.model',t); z.writestr('Metadata/project_settings.config',json.dumps(k,indent=1)); z.writestr('Metadata/model_settings.config',s)
        z.writestr('3D/_rels/3dmodel.model.rels','<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">\n'+''.join('<Relationship Target="/3D/Objects/B_%d.model" Id="rel-%d" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/>\n'%(f,f) for f in files.values())+'</Relationships>')
        for (kind,own),f in files.items(): z.writestr('3D/Objects/B_%d.model'%f,re.sub(r'(<object id=")\d+"',r'\g<1>%d"'%(1000+f),mesh if kind=='g' else plain,count=1))
    print(name,n,'objects',len(files),'mesh files')
def d(i,n):  # evenly spread directions
    z=1-2*(i+.5)/n; r=math.sqrt(1-z*z); w=i*2.399963; return (r*math.cos(w),r*math.sin(w),z)
for n in (1,10,100): make('q-s%d'%n,[('p',1,None,0)]*n); make('q-g%d'%n,[('g',1,(0,0,1),0)]*n)
make('q-m10',[('p',1+i,None,0) for i in range(3)]+[('g',1,(0,0,1),0),('g',1,(1,0,0),0),('g',1,(0,1,0),0)]+[('g',1,d(i,4),0) for i in range(4)])
make('q-m100',[('p',1+i,None,0) for i in range(3)]+[('g',1,d(i,97),0) for i in range(97)])
make('q-d10',[('p',1,None,i) for i in range(10)])
