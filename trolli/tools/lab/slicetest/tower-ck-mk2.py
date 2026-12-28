import zipfile,json
def copy(src,dst,extra):
    i=zipfile.ZipFile("proj/%s.3mf"%src); o=zipfile.ZipFile("proj/%s.3mf"%dst,"w",zipfile.ZIP_DEFLATED)
    for n in i.namelist():
        d=i.read(n)
        if n=="Metadata/project_settings.config":
            c=json.loads(d); c.update(extra); s=c["different_settings_to_system"]; s[0]=";".join(sorted(set(filter(None,s[0].split(";")))|set(extra))); d=json.dumps(c,indent=1).encode()
        o.writestr(n,d)
    o.close()
on={"gradient_fewer_tool_changes":"1"}
for n in ("h-arachne","h-3wall","x-stripes","k-own","k-benchyp","e-nosparse","e-inffirst","x-scarf"): copy(n,"tower-ck-s-"+n,on)
