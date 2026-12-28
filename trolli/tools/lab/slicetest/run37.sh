cd ~/lab/build/snapmaker-orca
nice -n 10 env BASE=$PWD bash snapmaker-orca-linux/trolli/tools/build/server-build.sh build > build-run37-0.4.0.log 2>&1 < /dev/null; echo build exit $?
grep -nE " error: |FAILED|undefined reference|test cases" build-run37-0.4.0.log | cut -c1-400 | head -20
grep -q " error: " build-run37-0.4.0.log && exit 1
cd slicetest
python3 -I - <<'PY'
import zipfile,json
i=zipfile.ZipFile("proj/base.3mf"); c0=json.loads(i.read("Metadata/project_settings.config"))
n3=[k for k,v in c0.items() if isinstance(v,list) and len(v)==3]; print("per filament keys",len(n3), "9:",[k for k,v in c0.items() if isinstance(v,list) and len(v) in(9,6,18)])
PY
echo base x-lying x-flat x-plain k-base k-x-lying e-byobj g-raftsup | xargs -n1 -P3 bash slice3.sh
for n in base x-lying x-flat x-plain k-base k-x-lying; do python3 -I thin.py out/$n/plate_1.gcode | cut -c1-80; python3 -I outside.py out/$n/plate_1.gcode | head -1; done
python3 -I extraway.py keep-r35/base.gcode out/base/plate_1.gcode keep-r35/x-lying.gcode out/x-lying/plate_1.gcode keep-r35/x-plain.gcode out/x-plain/plate_1.gcode
sed 's#keep-r34#keep-r35#' cmp35.py > cmp36.py; python3 -I cmp36.py
grep -ciE 'mismatch|exhausted|deadlock|falling back|z restore' out/{base,x-lying,x-flat,k-base,k-x-lying}/log.txt
cd ..; podman run --rm --network=none --cpus=6 --memory=4g -v "$PWD/slicetest":/w -w /w ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash check-all.sh out/{base,x-lying,x-flat,x-plain,k-base,k-x-lying}/plate_1.gcode
