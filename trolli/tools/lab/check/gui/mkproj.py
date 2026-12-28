import zipfile,json,sys
src,dst,edits=sys.argv[1],sys.argv[2],json.loads(sys.argv[3])
i=zipfile.ZipFile(src); o=zipfile.ZipFile(dst,"w",zipfile.ZIP_DEFLATED)
for n in i.namelist():
    d=i.read(n)
    if n=="Metadata/project_settings.config":
        c=json.loads(d); c.update(edits); d=json.dumps(c,indent=1).encode()
        print({k:c.get(k) for k in ("filament_colour","filament_settings_id","wall_filament","sparse_infill_filament","wall_loops","filament_transmission_distance","post_process","sparse_infill_density")})
    if n=="Metadata/model_settings.config" and "-v" in sys.argv: print(d.decode()[:1500])
    o.writestr(n,d)
