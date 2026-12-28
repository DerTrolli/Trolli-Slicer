cd ~/lab/build/snapmaker-orca
mkdir -p slicetest/keep-r34; for n in base x-lying x-flat x-plain e-notower g-raftsup; do cp slicetest/out/$n/plate_1.gcode slicetest/keep-r34/$n.gcode; done
nice -n 10 env BASE=$PWD bash snapmaker-orca-linux/trolli/tools/build/server-build.sh build > build-run35-0.3.9.log 2>&1 < /dev/null; echo build exit $?
grep -nE " error: |FAILED|undefined reference|test cases" build-run35-0.3.9.log | cut -c1-300 | head
cd slicetest
echo base x-lying x-flat e-notower g-raftsup e-noinf e-onewall x-plain | xargs -n1 -P3 bash slice3.sh
cmp <(grep -vE "^;|EXCLUDE" keep-r34/x-plain.gcode) <(grep -vE "^;|EXCLUDE" out/x-plain/plate_1.gcode) && echo x-plain same moves
for n in base x-lying x-flat e-notower g-raftsup; do python3 -I thin.py out/$n/plate_1.gcode | cut -c1-90; for f in keep-r34/$n.gcode out/$n/plate_1.gcode; do python3 -I outside.py $f | head -5; done; done
python3 -I seq.py out/base/plate_1.gcode 40
sed 's#("x-flat",)#("base","x-lying","x-flat")#; s#keep-r33#keep-r34#' cmp34.py > cmp35.py; python3 -I cmp35.py
for n in base x-lying x-flat e-notower g-raftsup e-noinf e-onewall; do echo "$n log $(grep -ciE 'mismatch|exhausted|deadlock|falling back|z restore' out/$n/log.txt)"; python3 -I - out/$n/plate_1.gcode <<'PY'
import re,sys
ob=None;bad=0
for l in open(sys.argv[1]):
    if l.startswith('EXCLUDE_OBJECT_START'): bad+=ob is not None; ob=l
    elif l.startswith('EXCLUDE_OBJECT_END'): bad+=ob is None; ob=None
    elif re.match(r'T\d\b',l) and ob: bad+=1
print(' label faults',bad)
PY
done
cd ..; podman run --rm --network=none --cpus=6 --memory=4g -v "$PWD/slicetest":/w -w /w ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash check-all.sh out/{base,x-lying,x-flat,e-notower,e-noinf,e-onewall}/plate_1.gcode
