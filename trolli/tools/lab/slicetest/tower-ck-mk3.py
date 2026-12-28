import zipfile,json
def copy(src,dst,extra):
    i=zipfile.ZipFile("proj/%s.3mf"%src); o=zipfile.ZipFile("proj/%s.3mf"%dst,"w",zipfile.ZIP_DEFLATED)
    for n in i.namelist():
        d=i.read(n)
        if n=="Metadata/project_settings.config":
            c=json.loads(d); c.update(extra); s=c["different_settings_to_system"]; s[0]=";".join(sorted(set(filter(None,s[0].split(";")))|set(extra))); d=json.dumps(c,indent=1).encode()
        o.writestr(n,d)
    o.close()
allon={"retract_after_outer_wall":"1","small_support_perimeter_threshold":["2"],"small_support_perimeter_speed":["50%"],"top_surface_expansion":"5","seam_embedded_headroom":"10"}
copy("tower-raft20","tower-ck-w-raft0",{"wipe_tower_no_sparse_layers":"0"})
copy("tower-raft20","tower-ck-w-raft",{"wipe_tower_no_sparse_layers":"0",**allon})
copy("speed-byobj-off","tower-ck-w-byobj",allon)
copy("h-3wall","tower-ck-w-h3",allon)
copy("x-scarf","tower-ck-w-scarf",allon)
copy("zshift-v-spiral","tower-ck-w-spiral",allon)
copy("zshift-v-spiral","tower-ck-w-spiral0",{})
