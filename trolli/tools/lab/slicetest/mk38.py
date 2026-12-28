import zipfile,json,re
def variant(src,dst,extra,only=None,ext=None):
    i=zipfile.ZipFile("proj/%s.3mf"%src); o=zipfile.ZipFile("proj/%s.3mf"%dst,"w",zipfile.ZIP_DEFLATED)
    keep=None
    if only:
        t=i.read("3D/3dmodel.model").decode(); ids=re.findall(r'<item objectid="(\d+)"',t); keep=ids[0]
    for n in i.namelist():
        d=i.read(n)
        if n=="Metadata/project_settings.config":
            c=json.loads(d); c.update(extra); s=c["different_settings_to_system"]; s[0]=";".join(sorted(set(filter(None,s[0].split(";")))|set(extra))); d=json.dumps(c,indent=1).encode()
        elif keep and n=="3D/3dmodel.model":
            t=d.decode()
            for x in ids[1:]:
                t=re.sub(r'\s*<item objectid="%s"[^>]*/>'%x,'',t); t=re.sub(r'\s*<object id="%s".*?</object>'%x,'',t,flags=re.S)
            d=t.encode()
        elif n=="Metadata/model_settings.config" and (keep or ext):
            t=d.decode()
            if keep:
                for x in ids[1:]:
                    t=re.sub(r'\s*<object id="%s">.*?</object>'%x,'',t,flags=re.S)
                    t=re.sub(r'\s*<model_instance>\s*<metadata key="object_id" value="%s"/>.*?</model_instance>'%x,'',t,flags=re.S)
                    t=re.sub(r'\s*<assemble_item object_id="%s"[^>]*/>'%x,'',t)
            if ext: t=re.sub(r'(key="extruder" value=")\d+"',r'\g<1>%d"'%ext,t)
            d=t.encode()
        o.writestr(n,d)
def core(f,**k):
    return {"color_core":"1","color_core_filament":str(f),**{a:str(b) for a,b in k.items()}}
for s in ("base","x-flat","x-plain"): variant(s,"k-"+s,core(1))
variant("x-lying","k-x-lying",core(4))                       # a real fourth filament
variant("base","k-3lay",core(1,color_core_layers=3,color_core_walls=2,color_core_shell_layers=1))
variant("base","k-1wall",core(1,wall_loops=1))
variant("base","k-own",core(1,color_core_infill=1))
variant("f-plain","f-one",{},only=1,ext=4)
variant("f-plain","k-benchy",core(2),only=1,ext=4)           # gradient, arachne walls
variant("f-plain","k-benchyp",core(2),only=1,ext=1)          # one color
