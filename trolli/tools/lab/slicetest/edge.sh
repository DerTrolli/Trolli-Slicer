cd ~/lab/build/snapmaker-orca/slicetest
python3 -I - <<"PY"
import zipfile,json
V={"e-notower":{"enable_prime_tower":"0"},"e-support":{"enable_support":"1","raft_layers":"3"},"e-inffirst":{"is_infill_first":"1"},"e-iron":{"ironing_type":"top"},"e-nosparse":{"wipe_tower_no_sparse_layers":"1"},"e-noinf":{"sparse_infill_density":"0%"},"e-onewall":{"wall_loops":"1","top_shell_layers":"0"},"e-byobj":{"print_sequence":"by object","enable_prime_tower":"0"}}
for v,e in V.items():
    i=zipfile.ZipFile("proj/base.3mf"); o=zipfile.ZipFile("proj/%s.3mf"%v,"w",zipfile.ZIP_DEFLATED)
    for n in i.namelist():
        d=i.read(n)
        if n=="Metadata/project_settings.config":
            c=json.loads(d); c.update(e); s=c["different_settings_to_system"]; s[0]=";".join(sorted(set(s[0].split(";"))|set(e))); d=json.dumps(c,indent=1).encode()
        o.writestr(n,d)
PY
A="e-notower e-support e-inffirst e-iron e-nosparse e-noinf e-onewall e-byobj"
rm -f out/e-*/plate_1.gcode
echo $A | xargs -n1 -P3 bash slice3.sh
for n in $A; do [ -f out/$n/plate_1.gcode ] || { echo "$n: NO FILE"; tail -3 out/$n/log.txt | cut -c1-200; continue; }; python3 -I thin.py out/$n/plate_1.gcode | cut -c1-90; python3 -I seq.py out/$n/plate_1.gcode 40 | head -2; echo "  log: $(grep -ciE 'mismatch|exhausted|deadlock|falling back|z restore' out/$n/log.txt)  labels: $(python3 -I - out/$n/plate_1.gcode <<'PY'
import re,sys
ob=None;bad=0
for l in open(sys.argv[1]):
    if l.startswith('EXCLUDE_OBJECT_START'): bad+=ob is not None; ob=l
    elif l.startswith('EXCLUDE_OBJECT_END'): bad+=ob is None; ob=None
    elif re.match(r'T\d\b',l) and ob: bad+=1
print(bad,'faults')
PY
)"; done
cd ..; podman run --rm --network=none --cpus=6 --memory=4g -v "$PWD/slicetest":/w -w /w ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash check-all.sh $(cd slicetest; ls out/e-*/plate_1.gcode)
