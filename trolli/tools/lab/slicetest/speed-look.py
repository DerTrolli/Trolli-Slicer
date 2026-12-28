import zipfile,json,sys,re
for n in sys.argv[1:]:
    z=zipfile.ZipFile("proj/%s.3mf"%n); d=json.loads(z.read("Metadata/project_settings.config"))
    print("=====",n,[ (i.filename,i.file_size) for i in z.infolist() if 'png' not in i.filename])
    for k in d:
        if "mixed" in k or "dither" in k or k in ("filament_colour","wall_filament","sparse_infill_filament","solid_infill_filament","enable_prime_tower","enable_support","support_type","color_core","print_sequence","gradient_fewer_tool_changes","different_settings_to_system","wall_loops","raft_layers"): print(" ",k,repr(d[k])[:420])
    print(z.read("Metadata/model_settings.config").decode()[:900])
