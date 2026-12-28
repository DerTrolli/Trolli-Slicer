# makes the checker's project copies (tower-ck-*.3mf) in slicetest/proj
import zipfile,json
def copy(src,dst,extra):
    i=zipfile.ZipFile("proj/%s.3mf"%src); o=zipfile.ZipFile("proj/%s.3mf"%dst,"w",zipfile.ZIP_DEFLATED)
    for n in i.namelist():
        d=i.read(n)
        if n=="Metadata/project_settings.config":
            c=json.loads(d); c.update(extra); s=c["different_settings_to_system"]; s[0]=";".join(sorted(set(filter(None,s[0].split(";")))|set(extra))); d=json.dumps(c,indent=1).encode()
        o.writestr(n,d)
    o.close()
copy("tower-tall","tower-ck-zoff",{"z_offset":"0.1"})
copy("tower-tall0","tower-ck-zoff0",{"z_offset":"0.1"})
copy("tower-raft20","tower-ck-gap0",{"wipe_tower_wall_gap":"0"})
copy("tower-raft20","tower-ck-rcross",{"wipe_tower_retract_on_crossing":"1"})
copy("tower-cross","tower-ck-fw1",{"use_firmware_retraction":"1"})
copy("base","tower-ck-fw0",{"use_firmware_retraction":"1"})
