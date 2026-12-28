cd ~/lab/build/snapmaker-orca
mkdir -p slicetest/keep-r33; for n in base x-lying x-flat x-plain e-notower; do cp slicetest/out/$n/plate_1.gcode slicetest/keep-r33/$n.gcode; done
nice -n 10 env BASE=$PWD bash snapmaker-orca-linux/trolli/tools/build/server-build.sh build > build-run34-0.3.9.log 2>&1 < /dev/null; echo build exit $?
grep -nE " error: |FAILED|undefined reference|test cases" build-run34-0.3.9.log | cut -c1-300 | head
cd slicetest; rm -f out/f-raft/plate_1.gcode out/e-support/plate_1.gcode
echo base x-lying x-flat f-raft e-support e-notower x-plain | xargs -n1 -P3 bash slice3.sh
for n in base x-lying x-flat x-plain e-notower; do cmp <(grep -vE "^;|EXCLUDE" keep-r33/$n.gcode) <(grep -vE "^;|EXCLUDE" out/$n/plate_1.gcode) && echo $n same moves; done
for n in base f-raft e-support e-notower; do python3 -I thin.py out/$n/plate_1.gcode | cut -c1-110; python3 -I seq.py out/$n/plate_1.gcode 40 | head -1; done
for n in base f-raft e-support e-notower; do python3 -I - out/$n/plate_1.gcode <<'PY'
import re,sys
ob=None;bad=0
for l in open(sys.argv[1]):
    if l.startswith('EXCLUDE_OBJECT_START'): bad+=ob is not None; ob=l
    elif l.startswith('EXCLUDE_OBJECT_END'): bad+=ob is None; ob=None
    elif re.match(r'T\d\b',l) and ob: bad+=1
print(sys.argv[1],'label faults',bad)
PY
done
cd ..; podman run --rm --network=none --cpus=6 --memory=4g -v "$PWD/slicetest":/w -w /w ghcr.io/flathub-infra/flatpak-github-actions:gnome-49 bash check-all.sh out/{base,f-raft,e-support,e-notower}/plate_1.gcode
ls -la out/*.flatpak | tail -n 3
