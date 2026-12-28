cd ~/lab/build/snapmaker-orca/slicetest
grep -iE "error|valid|clear|close" out/e-byobj/log.txt | grep -v "\[info\]" | cut -c1-250 | tail -5; grep -vE "\[(info|debug|trace)\]" out/e-support/log.txt | tail -5 | cut -c1-250
python3 -I - <<"PY"
import zipfile,json
V={"f-raft":({"raft_layers":"3"},0),"f-supp":({"enable_support":"1"},0),"f-plain":({"enable_support":"1","raft_layers":"3"},"x-plain"),"f-raftplain":({"raft_layers":"3"},"x-plain")}
for v,(e,b) in V.items():
    i=zipfile.ZipFile("proj/%s.3mf"%(b or "base")); o=zipfile.ZipFile("proj/%s.3mf"%v,"w",zipfile.ZIP_DEFLATED)
    for n in i.namelist():
        d=i.read(n)
        if n=="Metadata/project_settings.config":
            c=json.loads(d); c.update(e); s=c["different_settings_to_system"]; s[0]=";".join(sorted(set(s[0].split(";"))|set(e))); d=json.dumps(c,indent=1).encode()
            print(v,c.get("support_type"),c.get("support_style"),c.get("enable_support"),c.get("raft_layers"))
        o.writestr(n,d)
PY
cat slice3.sh; cat slice-stock.sh | head -30
for n in f-raft f-supp f-raftplain f-plain; do bash slice3.sh $n; done
bash slice-stock.sh e-support; tail -2 out/stock-e-support/log.txt | cut -c1-200
