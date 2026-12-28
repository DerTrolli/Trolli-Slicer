cd ~/lab/build/snapmaker-orca
nice -n 10 env BASE=$PWD bash snapmaker-orca-linux/trolli/tools/build/server-build.sh build > build-run36-0.4.0.log 2>&1 < /dev/null; echo build exit $?
grep -nE " error: |FAILED|undefined reference|test cases" build-run36-0.4.0.log | cut -c1-400 | head -20
grep -q " error: " build-run36-0.4.0.log && exit 1
cd slicetest; mkdir -p keep-r35; for n in base x-lying x-flat x-plain; do cp out/$n/plate_1.gcode keep-r35/$n.gcode; done
python3 -I - <<'PY'
import zipfile,json
MAT={"filament_colour":"#F5F4F2","filament_transmission_distance":"0.6"}
def variant(src,dst,extra):
    i=zipfile.ZipFile("proj/%s.3mf"%src); o=zipfile.ZipFile("proj/%s.3mf"%dst,"w",zipfile.ZIP_DEFLATED)
    for n in i.namelist():
        d=i.read(n)
        if n=="Metadata/project_settings.config":
            c=json.loads(d); print(dst,{k:len(v) for k,v in c.items() if isinstance(v,list) and len(v) in (4,9)} if 0 else "")
            c.update(extra); s=c["different_settings_to_system"]; s[0]=";".join(sorted(set(s[0].split(";"))|set(extra))); d=json.dumps(c,indent=1).encode()
        o.writestr(n,d)
for src in ("base","x-lying","x-flat","x-plain"):
    # filament 1 stands in as the core: the file has three filaments, a fourth changes nothing in the paths
    variant(src,"k-"+src,{"color_core":"1","color_core_filament":"1"})
variant("base","k-3lay",{"color_core":"1","color_core_filament":"1","color_core_layers":"3"})
PY
echo base x-lying x-flat x-plain k-base k-x-lying k-x-flat k-x-plain k-3lay | xargs -n1 -P3 bash slice3.sh
for n in base x-lying x-flat x-plain; do cmp <(grep -vE "^;|EXCLUDE" keep-r35/$n.gcode) <(grep -vE "^;|EXCLUDE" out/$n/plate_1.gcode) && echo $n unchanged with the core off; done
for n in base k-base k-3lay x-lying k-x-lying x-flat k-x-flat x-plain k-x-plain; do python3 -I thin.py out/$n/plate_1.gcode | cut -c1-80; done
grep -hiE "error|core" out/k-*/log.txt | sort | uniq -c | sort -rn | cut -c1-200 | head
