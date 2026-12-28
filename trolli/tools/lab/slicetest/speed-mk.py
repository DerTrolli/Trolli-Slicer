import zipfile,json,re
def copy(src,dst,cfg={},ms=None):
    z=zipfile.ZipFile("proj/%s.3mf"%src); o=zipfile.ZipFile("proj/%s.3mf"%dst,"w",zipfile.ZIP_DEFLATED)
    for i in z.infolist():
        b=z.read(i.filename)
        if i.filename=="Metadata/project_settings.config":
            c=json.loads(b); c.update(cfg); s=c["different_settings_to_system"]; s[0]=";".join(sorted(set(filter(None,s[0].split(";")))|set(cfg))); b=json.dumps(c,indent=1)
        elif i.filename=="Metadata/model_settings.config" and ms: b=ms(b.decode())
        o.writestr(i.filename,b)
    o.close()
on={"gradient_fewer_tool_changes":"1"}
for n in ("base","mybenchies","x-lying","x-flat","x-plain","k-base","f-supp","f-one"): copy(n,"speed-"+n,on)
copy("base","speed-notower",{**on,"enable_prime_tower":"0"})
copy("base","speed-byobj-off",{"print_sequence":"by object","enable_prime_tower":"0"})
copy("base","speed-byobj",{**on,"print_sequence":"by object","enable_prime_tower":"0"})
